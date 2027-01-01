#include "Match/BSMatchDirector.h"

#include "Match/BSArenaShiftStage.h"
#include "Core/BSLangue.h"

#include "UI/BSComfort.h"
#include "Net/BSNetSubsystem.h"
#include "Core/BSSettingsSubsystem.h"
#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Bosses/BSBossObserver.h"
#include "Combat/BSFeedbackModels.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Core/BSHearth.h"
#include "Core/BSProfileSubsystem.h"
#include "Core/BSSaveJson.h"
#include "Game/BSAutoPilot.h"
#include "Data/BSAssetPaths.h"
#include "Data/BSGameDataSubsystem.h"
#include "Data/BSGamePaths.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Enemies/BSSurvivorExit.h"
#include "Enemies/Elites/BSEliteComponent.h"
#include "Enemies/Elites/BSEliteZone.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Control/BSHeroEntranceComponent.h"
#include "Hero/Control/BSHeroLensComponent.h"
#include "Hub/BSForgeSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Loading/BSRunPreload.h"
#include "Match/BSMatchBody.h"
#include "Match/BSMatchBosses.h"
#include "Match/BSMatchGameMode.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchMarker.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Match/BSMatchPlay.h"
#include "Presentation/BSBossStage.h"
#include "Progression/BSProgressionSubsystem.h"
#include "UI/Hud/BSMerchantStage.h"
#include "UI/Hud/BSRunHudFill.h"
#include "UI/Hud/BSRunHudStats.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UI/Menus/BSMenuTransit.h"
#include "Vfx/BSVfxWorld.h"

namespace
{
	constexpr int32 MatchSlot = 1;
	constexpr double MatchMaxFrame = 0.25;
	/** Première rencontre d'un ennemi à règle : une phrase entière à lire en combattant. */
	constexpr double MeetLineS = 4.5;
	/** Repères : groupes d'annonce (identifiants des vagues, > 0), portes et repères d'événement. */
	constexpr int32 MatchGateGroup = -1;
	constexpr int32 MatchEventGroup = 0;
	constexpr int32 MatchPoiMark = -1;
	constexpr int32 MatchRiftMark = -2;
	constexpr int32 MatchStatEvery = 10;
	/** Dernier coup de la partie au ralenti : vitesse du monde et durée réelle (s). */
	constexpr float MatchEndSlow = 0.3f;
	constexpr double MatchEndSlowS = 1.5;
	/** Arrêt sur image du dernier ennemi d'une vague : vitesse du monde. */
	constexpr float MatchFinaleSlow = 0.04f;
	/** Durée retenue d'un clip de mort de boss (s), pour les chocs donnés en part du clip. */
	constexpr float MatchDeathClipS = 2.4f;
	/** Gabarit des éclats qui accompagnent l'arrivée d'un boss. */
	constexpr float MatchBossMarkScale = 3.6f;

	const FLinearColor MatchSayGold = FLinearColor(FColor(255, 201, 60));
	const FLinearColor MatchSayRift = FLinearColor(FColor(190, 140, 255));
	const FLinearColor MatchSaySteel = FLinearColor(FColor(158, 198, 206));
	const FLinearColor MatchSayCopper = FLinearColor(FColor(200, 145, 90));
	const FLinearColor MatchSayIvory = FLinearColor(FColor(236, 230, 218));

	EBSStatLayer MatchLayer(const FString& Layer)
	{
		return Layer == TEXT("mult") ? EBSStatLayer::Mult : (Layer == TEXT("flat") ? EBSStatLayer::Flat : EBSStatLayer::Add);
	}
}

ABSMatchDirector::ABSMatchDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Center")));
}

bool ABSMatchDirector::IsVictory() const
{
	return IsRunning() && Run->GetState().GetOutcome() == EBSMatchOutcome::Victory;
}

FVector ABSMatchDirector::FloorAt(const FVector2D& Point) const
{
	FVector Feet;
	return Ground.IsValid() && Ground->FindFloor(Point, Feet) ? Feet : BSWaveWorld::ToWorld(Point, GetActorLocation());
}

void ABSMatchDirector::Say(const FString& Title, const FString& Sub, const FLinearColor& Color, bool bBig, EBSAnnounce Kind, double LifeS)
{
	FBSMatchToast Toast;
	Toast.Title = Title;
	Toast.Sub = Sub;
	Toast.Color = Color;
	Toast.bBig = bBig;
	Toast.Kind = Kind;
	Toast.LifeS = LifeS;
	Toast.At = GetWorld()->GetTimeSeconds();
	Toast.Serial = ++LastToast;
	Toasts.Add(Toast);
	constexpr int32 Kept = 12;
	if (Toasts.Num() > Kept)
	{
		Toasts.RemoveAt(0);
	}
}

void ABSMatchDirector::Sound(const TCHAR* Name, const FVector& At, const FString& Who, bool bBoss) const
{
	UBSAudioSubsystem::Cue(this, Name, At, Who, bBoss, true);
}

void ABSMatchDirector::Chime(const TCHAR* EventId) const
{
	if (UBSAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBSAudioSubsystem>())
	{
		Audio->PlayEvent(EventId, FVector::ZeroVector, false);
	}
}

void ABSMatchDirector::TeamSound(const TCHAR* Name, bool bEvent, const FVector& At, bool bPlaced, float Shake) const
{
	UBSAudioSubsystem* Audio = bEvent ? GetWorld()->GetSubsystem<UBSAudioSubsystem>() : nullptr;
	if (Audio) { Audio->PlayEvent(Name, bPlaced ? At : FVector::ZeroVector, bPlaced); }
	else if (!bEvent) { UBSAudioSubsystem::Cue(this, Name, At, FString(), false, bPlaced); }
	ABSVfxWorld::BossCorpse(this, FString(Name), At, CorpseShake > 0.f ? Shake / CorpseShake : 1.f);
	ABSArenaShift::ShowCatch(this, FString(Name), At);
	OnTeamSound.Broadcast(FString(Name), bEvent, At, bPlaced, Shake);
}

void ABSMatchDirector::Refuse(const FString& Code)
{
	Say(BSMatchPlay::RefusalText(Code), FString(), MatchSayIvory, false);
	UBSAudioSubsystem::Cue(this, TEXT("ui.refuse"), FVector::ZeroVector, FString(), false, false);   // « non » d'interface (audio_cues.json)
}

void ABSMatchDirector::SoundEventStart(EBSMatchEventType Type) const
{
	const TCHAR* EventId = nullptr;
	switch (Type)
	{
	case EBSMatchEventType::Convoy: EventId = TEXT("porte_grincement"); break;
	case EBSMatchEventType::Breach: EventId = TEXT("faille_fissure"); break;
	case EBSMatchEventType::Merchant: EventId = TEXT("offer_open"); break;
	default: break;
	}
	if (!EventId)
	{
		TeamSound(TEXT("match.stage_start"), false, GetActorLocation(), true); // le gong reste à l'autel et à l'anomalie
		return;
	}
	const bool bPlaced = Type != EBSMatchEventType::Merchant;
	TeamSound(EventId, true, bPlaced ? FloorAt(Run->GetEvents().PoiPos()) : FVector::ZeroVector, bPlaced);
}

// --- Lancement ------------------------------------------------------------------------------------------------------

UStaticMesh* ABSMatchDirector::LoadMarkModel(const FString& GodotPath)
{
	const FString Path = BSAssetPaths::PropMesh(GodotPath);
	UStaticMesh* Mesh = Path.IsEmpty() ? nullptr : LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh && !Path.IsEmpty()) { UE_LOG(LogBestSlayer, Warning, TEXT("Partie : modèle %s absent (formes simples)"), *Path); }
	return Mesh;
}

bool ABSMatchDirector::TryStart()
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	UBSMatchHeroRig* Found = UBSMatchHeroRig::Of(Pawn);
	if (!Found || !Found->IsReady())
	{
		return false;
	}
	if (bResume && !Suspended.IsValid() && !ReadSuspended())
	{
		bFailed = true;
		Failure = BS_TR("la partie suspendue n'est plus là");
		return false;
	}
	TArray<FString> Errors;
	FBSMatchFiles Files;
	const bool bRead = BSFlatJsonLoader::LoadDataFile(TEXT("arena_waves.json"), Files.ArenaWaves, Errors)
		&& BSFlatJsonLoader::LoadDataFile(TEXT("arena_maps.json"), Files.ArenaMaps, Errors)
		&& BSFlatJsonLoader::LoadDataFile(TEXT("enemies.json"), Files.Enemies, Errors)
		&& BSFlatJsonLoader::LoadDataFile(TEXT("events.json"), Files.Events, Errors)
		&& BSFlatJsonLoader::LoadDataFile(TEXT("bosses.json"), Files.Bosses, Errors);
	int32 FinalWave = 0;
	if (FParse::Param(FCommandLine::Get(), TEXT("BSAutoPlay")) && FParse::Value(FCommandLine::Get(), TEXT("BSFinalWave="), FinalWave) && FinalWave > 0)
	{
		// Partie de contrôle seulement : le boss arrive tout de suite, pour filmer son combat et sa mort
		Files.ArenaWaves.SetNumber(FString(TEXT("modes.")) + Mode + TEXT(".final_wave"), static_cast<float>(FinalWave));
	}
	FBSMatchChoice Choice;
	Choice.Mode = Mode;
	Choice.Map = Map;
	Choice.Difficulty = Difficulty;
	Choice.FinalBoss = FinalBoss;
	Choice.Team = bTeamPlay ? EBSTeamMode::Coop : EBSTeamMode::Solo;
	Choice.Seed = static_cast<uint64>(static_cast<uint32>(Seed));
	Choice.EnemyTypes = BSWaveWorld::SpawnableTypes();
	// Rattachés avant Begin : la partie peut déjà parler à son hôte
	Rig = Found;
	Progress = GetWorld()->GetSubsystem<UBSProgressionSubsystem>();
	BaseMaxHealth = Found->GetMaxHealth();
	Run = MakeUnique<FBSMatchRun>();
	if (!bRead || !Run->Begin(Files, Choice, *this, Errors))
	{
		for (const FString& Error : Errors)
		{
			UE_LOG(LogBestSlayer, Error, TEXT("Partie : %s"), *Error);
		}
		Failure = BS_TR("données de la partie illisibles"); // le détail, écrit pour nous, reste au journal
		bFailed = true;
		Run.Reset();
		return false;
	}
	BossJson = Files.Bosses;
	// Modèles des événements chargés ici, pas dans l'image où ils apparaissent ; absent : le repère garde ses formes
	// (convoi : events.json ; autel, marchand et coffre : Data/match_models.json, propre à Unreal)
	EventModels.Reset();
	ChestModel = nullptr;
	GateModel = nullptr;
	FBSFlatJson ModelJson;
	TArray<FString> ModelErrors;
	BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/match_models.json")), ModelJson, ModelErrors); // sans lui : formes simples
	const FBSMatchModels Models = FBSMatchModels::Read(ModelJson);
	for (const FBSEventDef& Def : Run->GetEvents().GetConfig().Events)
	{
		if (UStaticMesh* Mesh = LoadMarkModel(Models.ForEvent(Def))) { EventModels.Add(Def.Id, Mesh); }
	}
	ChestModel = LoadMarkModel(Models.BreachChest);
	GateModel = LoadMarkModel(Models.Gate);
	TArray<FString> ArtErrors;
	BSFlatJsonLoader::LoadFile(BSGamePaths::Asset(TEXT("ui/cards/card_art.json")), CardArt, ArtErrors); // sans lui : emblème par défaut
	WatchHabits(*Found);
	FBSFlatJson Feel;
	if (BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Feel, Errors))
	{
		Finale.Read(Feel);
		const auto Beat = [&Feel](const TCHAR* Moment, FBossBeat& Out)
		{
			const FString Key = FString(TEXT("boss_show.")) + Moment;
			Out.StopMs = Feel.NumberOr(Key + TEXT(".hitstop_ms"), Out.StopMs);
			Out.Shake = Feel.NumberOr(Key + TEXT(".shake"), Out.Shake);
		};
		Beat(TEXT("intro"), RevealBeat);
		Beat(TEXT("phase"), PhaseBeat);
		Beat(TEXT("death"), DeathBeat);
		CorpseShake = Feel.NumberOr(TEXT("boss_death.shake"), CorpseShake);
		ChimeDelayS = Feel.NumberOr(TEXT("boss_death.reward_delay_s"), ChimeDelayS);
		OfferDelayS = Feel.NumberOr(TEXT("boss_death.offer_delay_s"), OfferDelayS);
	}
	Ground = MakeUnique<FBSWaveWorldGround>(GetWorld(), GetActorLocation(), Run->GetFlow().GetTables());
	bool bGivenBack = !bResume;
	if (UBSProgressionSubsystem* P = Progress.Get())
	{
		if (const UBSProfileSubsystem* Profile = !bTeamPlay && !ABSAutoPilot::Requested() ? UBSProfileSubsystem::Get() : nullptr)
		{
			// Seul, le Foyer du joueur décide de ce qui peut sortir ; à plusieurs, tout sort pour tous
			P->LockedCards = Profile->HearthLocked("carte");
			P->LockedMutators = Profile->HearthLocked("mutateur");
		}
		if (P->BeginRun(Seed, Run->GetChoice().Mode) && P->RegisterHero(MatchSlot, Pawn, Found->HeroId.ToString()))
		{
			if (const UBSProfileSubsystem* Promises = !ABSAutoPilot::Requested() && P->GetRun() ? UBSProfileSubsystem::Get() : nullptr)
			{
				P->GetRun()->Promise(MatchSlot, BSSaveJson::FromUtf8(BSHearth::Promised(Promises->GetStore().Get()))); // seul comme à plusieurs
			}
			ItemHandle = P->OnItemTaken.AddWeakLambda(this, [this](int32 Slot, const FBSItemDef& Item)
			{
				if (Slot == MatchSlot)
				{
					TakeItem(Item);
				}
			});
			FBSFlatJson LootItems, Forge, Stats;
			TArray<FString> LootErrors;
			bLoot = BSFlatJsonLoader::LoadDataFile(TEXT("loot_items.json"), LootItems, LootErrors) && BSFlatJsonLoader::LoadDataFile(TEXT("forge.json"), Forge, LootErrors)
				&& BSFlatJsonLoader::LoadDataFile(TEXT("stats.json"), Stats, LootErrors) && Loot.Load(LootItems, Forge, Stats, LootErrors);
			if (bLoot) { Loot.Begin(*P->GetRun(), Found->HeroId.ToString()); }
			for (const FString& Error : LootErrors) { UE_LOG(LogBestSlayer, Error, TEXT("Partie, objets : %s"), *Error); }
			bGivenBack = ResumeProgress();
			if (bGivenBack) { StartMutators(); }
		}
		else
		{
			UE_LOG(LogBestSlayer, Error, TEXT("Partie : progression non lancée, ni XP ni butin"));
		}
	}
	if (!bGivenBack)
	{
		CancelResume();
		return false;
	}
	Facts = FBSMatchFeedRun();
	Facts.HeroId = Found->HeroId.ToString();
	Facts.BossName = BSMatchPlay::BossLabel(Run->GetFinalBoss());
	Facts.MapId = Map;
	Facts.Taken = 0;
	SyncStats();
	Found->TakeDamageDealt();
	Found->TakeHealthLost();
	const FString KeptTraps = Suspended.IsValid() ? BSSaveJson::FromUtf8(Suspended->Traps) : FString();
	ResumeMatch();
	// On ne suspend jamais pendant un boss : ceux d'avant la reprise sont tous tombés
	if (bResume) { FallenBosses = Run->GetUsedMidBosses(); }
	// L'arène se transforme après chaque boss de mi-parcours ; reprise : les pièges d'avant sont déjà en place
	Shift = ABSArenaShift::Ensure(*GetWorld(), GetActorLocation(), true, Map);
	// Aux places et dans l'ordre gardés ; une partie suspendue avant cette liste les repose d'après sa graine
	if (Shift.IsValid() && !KeptTraps.IsEmpty()) { Shift->Recall(KeptTraps); }
	for (const FString& Fallen : FallenBosses) { LayTrap(Fallen, true); }
	bArrivalDue = true;
	UE_LOG(LogBestSlayer, Log, TEXT("Partie lancée : héros %s, mode %s, boss final %s, graine %d"), *Found->HeroId.ToString(),
		*Run->GetChoice().Mode, *Run->GetFinalBoss(), Seed);
	return true;
}

void ABSMatchDirector::WatchHabits(UBSMatchHeroRig& Hero)
{
	UBSBossObserver* Observer = UBSBossObserver::Of(this);
	if (!Observer)
	{
		return;
	}
	Observer->Begin(BossJson);
	Observer->RegisterHero(MatchSlot, Hero.GetOwner());
	DodgeHandle = Hero.OnDodge.AddWeakLambda(this, [this](const FVector2D& Move)
	{
		UBSBossObserver* Memory = UBSBossObserver::Of(this);
		if (Memory && !bFinished) { Memory->RecordDodge(MatchSlot, Move); }
	});
	HabitHandle = Observer->OnHabitAnnounced.AddWeakLambda(this, [this](int32 Slot, const FString& BossName, const FString& Line)
	{
		if (Slot != MatchSlot || bFinished)
		{
			return;
		}
		Say(BossName, Line, MatchSayCopper, true, EBSAnnounce::Line);
		if (Toasts.Num() > 0) { Toasts.Last().bPersonal = true; }
		// « Il a compris » : la voix du boss accompagne sa réplique
		if (const ABSBossBase* B = Boss.Get()) { Sound(TEXT("boss.vocal"), B->GetActorLocation(), B->BossId.ToString(), true); }
	});
}

void ABSMatchDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Carte quittée avant le premier pas de la partie reprise, voile compris : elle est toujours sur le disque
	if (UBSProfileSubsystem* Profile = bResume && !bResumeTaken ? UBSProfileSubsystem::Get() : nullptr) { Profile->ForgetPrepared(); }
	if (SpawnHandle.IsValid() && GetWorld()) { GetWorld()->RemoveOnActorSpawnedHandler(SpawnHandle); }
	if (UBSBossObserver* Observer = UBSBossObserver::Of(this)) { Observer->OnHabitAnnounced.Remove(HabitHandle); }
	if (UBSMatchHeroRig* R = Rig.Get()) { R->OnDodge.Remove(DodgeHandle); }
	if (UBSProgressionSubsystem* P = Progress.Get())
	{
		P->OnItemTaken.Remove(ItemHandle);
		P->EndRun();
	}
	Super::EndPlay(EndPlayReason);
}

// --- Pas de partie --------------------------------------------------------------------------------------------------

void ABSMatchDirector::ReadHero(FBSMatchWorldInput& World)
{
	UBSMatchHeroRig* R = Rig.Get();
	FBSMatchHero Hero;
	Hero.Slot = MatchSlot;
	Hero.bConnected = R != nullptr;
	Hero.bAlive = R && !R->IsDead();
	if (R)
	{
		Hero.Pos = BSWaveWorld::ToArena(R->GetOwner()->GetActorLocation(), GetActorLocation());
	}
	World.Heroes.Add(Hero);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const FRotator View(0.f, Player ? Player->GetControlRotation().Yaw : 0.f, 0.f);
	World.Facings.Add(BSWaveWorld::ToArena(View.Vector(), FVector::ZeroVector));
	if (!R)
	{
		return;
	}
	const int32 Dealt = R->TakeDamageDealt();
	if (Dealt > 0) { Run->NoteDamageDealt(MatchSlot, Dealt); }
	const int32 Lost = R->TakeHealthLost();
	if (Lost > 0)
	{
		Run->NoteHeroHurt(MatchSlot, Lost, !R->WasStruck());
		Facts.Taken += Lost;
	}
	if (!Hero.bAlive && !bHeroDown)
	{
		bHeroDown = true;
		if (FBSRunProgression* P = Progress.IsValid() ? Progress->GetRun() : nullptr) { P->SetAlive(MatchSlot, false); }
		Run->NoteHeroDied(MatchSlot, Hero.Pos);
	}
}

void ABSMatchDirector::NoteAllyDown(int32 Slot, const FVector2D& Pos)
{
	if (IsRunning() && Slot != MatchSlot) { Run->NoteHeroDied(Slot, Pos); }
}

void ABSMatchDirector::NoteAllyHurt(int32 Slot, int32 Damage, bool bSoft)
{
	if (IsRunning() && Slot != MatchSlot) { Run->NoteHeroHurt(Slot, Damage, bSoft); }
}

void ABSMatchDirector::NoteAllySeated(int32 Slot, float MaxHealth)
{
	if (Slot != MatchSlot && MaxHealth > 0.f) { AllyBaseHealth.Add(Slot, MaxHealth); }
}

UBSMatchHeroRig* ABSMatchDirector::RigOf(int32 Slot) const
{
	if (Slot == MatchSlot) { return Rig.Get(); }
	return RigOfAlly ? RigOfAlly(Slot) : nullptr;
}

TArray<int32> ABSMatchDirector::TeamSlots() const
{
	TArray<int32> Out;
	Out.Add(MatchSlot);
	FBSMatchWorldInput Allies;
	if (ReadAllies) { ReadAllies(Allies); }
	for (const FBSMatchHero& Ally : Allies.Heroes) { Out.Add(Ally.Slot); }
	return Out;
}

int32 ABSMatchDirector::CreditOf(const AActor* Killer) const
{
	return BSMatchPlay::CreditSlot(SlotOfAlly && Killer ? SlotOfAlly(Killer) : 0, MatchSlot);
}

int32 ABSMatchDirector::TeamSize() const
{
	FBSMatchWorldInput Allies;
	if (ReadAllies) { ReadAllies(Allies); }
	int32 Present = 1;
	for (const FBSMatchHero& Ally : Allies.Heroes) { Present += Ally.bConnected ? 1 : 0; }
	return Present;
}

void ABSMatchDirector::ReadEnemies(FBSMatchWorldInput& World)
{
	// Recompté à chaque pas : un groupe sorti au pas d'avant doit déjà retenir la vague
	const int32 Wave = Run->GetFlow().GetWave();
	World.AliveTotal = 0;
	for (const TWeakObjectPtr<ABSBossBase>& B : Bosses) { World.AliveTotal += B.IsValid() && !B->IsDead() ? 1 : 0; }
	World.AliveInWave = 0;
	for (int32 i = Enemies.Num() - 1; i >= 0; --i)
	{
		const ABSEnemyBase* Enemy = Enemies[i].Get();
		if (!Enemy || Enemy->IsDead())
		{
			Enemies.RemoveAt(i);
			continue;
		}
		++World.AliveTotal;
		const UBSWaveSpawnInfo* Info = UBSWaveSpawnInfo::Of(Enemy);
		if (Info && Info->HoldsWave == Wave)
		{
			++World.AliveInWave;
		}
	}
}

void ABSMatchDirector::FFinale::Read(const FBSFlatJson& Feel)
{
	bOn = Feel.BoolOr(TEXT("last_kill.enabled"), true);
	WindowS = Feel.NumberOr(TEXT("last_kill.window_s"), WindowS);
	StopMs = Feel.NumberOr(TEXT("last_kill.hitstop_ms"), StopMs);
	Trauma = Feel.NumberOr(TEXT("last_kill.trauma"), Trauma);
	AllyShare = Feel.NumberOr(TEXT("last_kill.ally_share"), AllyShare);
	KickM = Feel.NumberOr(TEXT("shake.kick.finisher_m"), KickM);
	BurstS = Feel.NumberOr(TEXT("last_kill.ground_s"), BurstS);
}

void ABSMatchDirector::PlayFinale()
{
	// Fin de vague : seul le coup qui la vide se ponctue, pas une vague qui s'achève d'elle-même
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Finale.bOn || LastKillAt < 0.0 || Now - LastKillAt > static_cast<double>(Finale.WindowS))
	{
		return;
	}
	LastKillAt = -1.0;
	// Vidée par un allié : une part de la secousse, ni arrêt sur image ni coup de caméra (`feedback_service.gd > wave_finale`)
	const bool bMine = LastKillSlot == MatchSlot;
	const float Trauma = Finale.Trauma * (bMine ? 1.f : Finale.AllyShare);
	if (bMine) { Freeze(Finale.StopMs); }
	if (UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>())
	{
		Stage->AddShake(Trauma);
		if (bMine) { Stage->AddKick(Finale.KickM, LastKillFeet); }
	}
	if (UBSMatchHeroRig* R = Rig.Get()) { R->RumbleBy(Trauma); }
	ABSMatchMarker::Drop(*GetWorld(), EBSMatchMark::Finale, LastKillFeet, 0.f, Finale.BurstS);
	if (UBSAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBSAudioSubsystem>()) { Audio->PlayEvent(TEXT("wall_slam"), LastKillFeet, true); }
	OnWaveFinale.Broadcast(LastKillSlot, LastKillFeet); // chaque poste en tire sa part
}

void ABSMatchDirector::Freeze(float StopMs)
{
	const double Until = GetWorld()->GetRealTimeSeconds() + static_cast<double>(StopMs) / 1000.0;
	if (StopMs > 0.f && FBSHitstopModel::bAllowed && !bFinished && Until > SlowUntil)
	{
		UGameplayStatics::SetGlobalTimeDilation(this, MatchFinaleSlow);
		SlowUntil = Until;
	}
}

void ABSMatchDirector::SlowFor(float Share, float RealS)
{
	const UBSNetSubsystem* Net = UBSNetSubsystem::Of(this);
	const double Until = GetWorld()->GetRealTimeSeconds() + static_cast<double>(RealS);
	if (RealS > 0.f && Until > SlowUntil && FBSHitstopModel::bAllowed && !bFinished && !(Net && Net->IsOnline()))
	{
		UGameplayStatics::SetGlobalTimeDilation(this, Pace * FMath::Clamp(Share, MatchFinaleSlow, 1.f));
		SlowUntil = Until; // KeepPace rend l'allure
	}
}

void ABSMatchDirector::PunchBossReveal(bool bStaged)
{
	Freeze(RevealBeat.StopMs);
	UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>();
	if (!bStaged && Stage) { Stage->AddShake(RevealBeat.Shake); }
	if (UBSMatchHeroRig* R = Rig.Get()) { R->RumbleBy(RevealBeat.Shake); }
}

void ABSMatchDirector::SkipBossFall()
{
	if (bFinished && IsBossFalling())
	{
		CorpseHits.Reset();
		ChimeAt = -1.f;
		DeathAge = -1.f;
		PublishState();
	}
}

void ABSMatchDirector::TickBossDeath(float Dt)
{
	if (DeathAge < 0.f)
	{
		return;
	}
	DeathAge += Dt;
	FVector HitAt = CorpseAt;
	float HitShare = 1.f;
	while (CorpseHits.Num() > 0 && UBSBossStage::CorpseLanded(FallingBoss.Get(), CorpseHitsDone, DeathAge, CorpseHits[0].At, HitAt, HitShare))
	{
		++CorpseHitsDone;
		FCorpseHit Hit = CorpseHits[0];
		Hit.Power *= HitShare;
		CorpseHits.RemoveAt(0);
		TeamSound(TEXT("boss_corpse_fall"), true, HitAt, true, CorpseShake * Hit.Power);
		if (UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>()) { Stage->AddShake(CorpseShake * Hit.Power); }
		if (UBSMatchHeroRig* R = Rig.Get()) { R->RumbleBy(CorpseShake * Hit.Power); }
		if (CorpseHits.Num() == 0)
		{
			// Le corps est à terre : grondement, puis le carillon de la victoire un instant après
			TeamSound(TEXT("boss_corpse_rumble"), true, HitAt, true);
			if (!bQuietDeath) { ChimeAt = DeathAge + ChimeDelayS; }
		}
	}
	if (ChimeAt >= 0.f && DeathAge >= ChimeAt)
	{
		ChimeAt = -1.f;
		TeamSound(TEXT("boss_victory"), true, FVector::ZeroVector, false);
	}
	if (HeldOffers.Num() > 0 && (bFinished || (DeathAge >= OfferDelayS && !IsShifting())))
	{
		UBSProgressionSubsystem* P = Progress.Get();
		if (P) { P->bHoldLevelOffers = false; }
		const TArray<FBSMatchHeldOffer> Due = MoveTemp(HeldOffers);
		HeldOffers.Reset();
		for (const FBSMatchHeldOffer& Held : Due)
		{
			if (P && !bFinished) { P->OpenReward(Held.Slot, Held.MinRarity); }
		}
		if (P && !bFinished) { P->OpenPending(); } // niveaux gagnés avec le butin du boss
	}
	if (CorpseHits.Num() == 0 && ChimeAt < 0.f && HeldOffers.Num() == 0) { DeathAge = -1.f; }
}

bool ABSMatchDirector::LayTrap(const FString& FallenId, bool bFormed)
{
	ABSArenaShift* Stage = Shift.Get();
	if (!Stage || !Ground.IsValid())
	{
		return false;
	}
	// Rien ne pousse sur un événement en cours ni sous le portail de la Faille
	TArray<FVector2D> Busy;
	if (!bFormed && Run->GetEvents().HasPoi()) { Busy.Add(Run->GetEvents().PoiPos()); }
	if (!bFormed && Run->GetRift().IsPortalOpen()) { Busy.Add(Run->GetRift().PortalPos()); }
	return Stage->Arise(FallenId, Run->GetChoice().Seed, [this](const FVector2D& Point) { return Ground->IsFree(Point); }, Busy, bFormed);
}

bool ABSMatchDirector::IsShifting() const
{
	return (ShiftDue.Num() > 0 && !bBossUp) || (Shift.IsValid() && Shift->GetRules().IsForming());
}

void ABSMatchDirector::TickShift()
{
	ABSArenaShift* Stage = Shift.Get();
	if (!Stage)
	{
		return;
	}
	// Double Boss : le jumeau encore debout finit d'abord son combat ; le même boss deux fois ne laisse qu'un piège
	if (ShiftDue.Num() > 0 && !bBossUp && !Stage->GetRules().IsForming() && (DeathAge < 0.f || DeathAge >= Stage->GetRules().DelayS))
	{
		const FString Fallen = ShiftDue[0];
		ShiftDue.RemoveAt(0);
		const FBSTrapTuning* Trap = Stage->GetRules().TuningOf(Fallen);
		if (LayTrap(Fallen, false) && Trap)
		{
			Say(Trap->Title, Trap->Line, MatchSayCopper, true, EBSAnnounce::Event);
			OnAllySay.Broadcast(0, Trap->Title, Trap->Line, MatchSayCopper, FString());
		}
	}
	const EBSMatchStage Now = Run->GetState().GetStage();
	Stage->SetAwake(!bFinished && !bEntrance && !IsShifting() && (Now == EBSMatchStage::Wave || Now == EBSMatchStage::Boss));
}

void ABSMatchDirector::KeepPace()
{
	const UBSNetSubsystem* Net = UBSNetSubsystem::Of(this);
	const float Wanted = BSComfort::Pace(UBSSettingsSubsystem::Current().GameSpeed, IsRunning() && Run->GetState().IsSolo() && !(Net && Net->IsOnline()));
	if (IsRunning()) { Run->NotePace(Wanted); }
	const bool bOver = SlowUntil >= 0.0 && GetWorld()->GetRealTimeSeconds() >= SlowUntil;
	if (!bOver && (SlowUntil >= 0.0 || FMath::IsNearlyEqual(Wanted, Pace))) { return; }
	SlowUntil = -1.0;
	Pace = Wanted;
	UGameplayStatics::SetGlobalTimeDilation(this, Pace);
}

void ABSMatchDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	KeepPace();
	if (!IsRunning() && (bHold || bFailed || !TryStart()))
	{
		if (!bHold && !bFailed && (WaitS += DeltaSeconds) > 8.f)
		{
			bFailed = true;
			Failure = BS_TR("le héros n'est pas prêt");
			UE_LOG(LogBestSlayer, Error, TEXT("Partie : héros jamais prêt, voir les erreurs de lecture de son kit"));
		}
		if (bFailed && bResume) { LeaveFailedResume(); }
		return;
	}
	if (UBSMenuTransit::IsHiding(GetWorld()) || UBSRunPreload::IsHolding(this))
	{
		return; // écran de chargement : la première vague et l'annonce des mutateurs attendent d'être vues
	}
	if (bResume && !bResumeTaken)
	{
		// Vue par le joueur : elle quitte le disque. Une coupure la comptera comme un abandon, sans la rejouer sans fin
		UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get();
		if (Profile && !Profile->StartPrepared())
		{
			CancelResume();
			return;
		}
		bResumeTaken = true;
	}
	if (bArrivalDue)
	{
		// Au lever du voile : dessous, tous les volumes sont à zéro
		bArrivalDue = false;
		if (UBSHeroEntranceComponent* Show = Rig.IsValid() ? Rig->GetOwner()->FindComponentByClass<UBSHeroEntranceComponent>() : nullptr) { Show->BeginEntrance(); }
		if (const UBSMatchHeroRig* R = Rig.Get()) { Sound(TEXT("hero.arrival"), R->GetOwner()->GetActorLocation(), R->HeroId.ToString()); }
	}
	const bool bWasFalling = IsBossFalling();
	TickBossDeath(DeltaSeconds);
	if (bFinished && bWasFalling && !IsBossFalling()) { PublishState(); } // la victoire s'annonce une fois le boss à terre
	if (bFinished)
	{
		return;
	}
	FBSMatchWorldInput World;
	ReadHero(World);
	if (ReadAllies) { ReadAllies(World); }
	World.Hazards = BSWaveWorld::CollectHazards(GetWorld(), GetActorLocation());
	FString MetTitle, MetSub;
	if (Rig.IsValid() && !bHeroDown && Meet.Step(Rig->GetOwner()->GetActorLocation(), MetTitle, MetSub))
	{
		// Première rencontre : chacun la lit sur son écran, selon son propre profil
		Say(MetTitle, MetSub, MatchSaySteel, true, EBSAnnounce::Event, MeetLineS);
		Toasts.Last().bPersonal = true;
	}
	World.Ground = Ground.Get();
	const UBSProgressionSubsystem* P = Progress.Get();
	World.XpTier = P && P->IsRunning() ? P->GetData().Xp.ValueTier(static_cast<float>(Run->ProgressMinutes())) : 1.0;

	Accumulator += FMath::Min(static_cast<double>(DeltaSeconds), MatchMaxFrame);
	while (Accumulator >= FBSMatchRun::StepSeconds && !bFinished)
	{
		Accumulator -= FBSMatchRun::StepSeconds;
		ReadEnemies(World);
		TArray<FBSWaveTracked> Tracked;
		for (const TWeakObjectPtr<ABSEnemyBase>& Enemy : Enemies)
		{
			if (Enemy->IsLeaving()) { continue; } // il s'en va pour de bon : on ne le ramène pas
			FBSWaveTracked T;
			T.Id = static_cast<int32>(Enemy->GetUniqueID());
			T.At = BSWaveWorld::ToArena(Enemy->GetActorLocation(), GetActorLocation());
			Tracked.Add(T);
		}
		for (const FBSWaveTracked& Back : Run->RecoverEscaped(FBSMatchRun::StepSeconds, Tracked))
		{
			for (const TWeakObjectPtr<ABSEnemyBase>& Enemy : Enemies)
			{
				if (static_cast<int32>(Enemy->GetUniqueID()) == Back.Id)
				{
					BSWaveWorld::Bring(Enemy.Get(), Back.At, GetActorLocation(), *Ground);
					break;
				}
			}
		}
		Run->Tick(World);
		if (FBSRunProgression* Economy = Progress.IsValid() ? Progress->GetRun() : nullptr) { Economy->ShareLootBy(Run->GetFlow().GetWaveHeroes()); }
		if (UBSBossObserver* Observer = UBSBossObserver::Of(this)) { Observer->Advance(FBSMatchRun::StepSeconds); }
		PlayMatchEvents();
		PlayWaveEvents();
		TickEntrance();
		TickShift();
		FollowTeam(FBSMatchRun::StepSeconds);
		PlayNotices();
		PublishState();
		if (++Steps % MatchStatEvery == 0)
		{
			SyncStats();
		}
		// Le héros revenu à l'instant compte comme vivant dès le pas suivant
		if (Rig.IsValid() && World.Heroes.Num() > 0)
		{
			World.Heroes[0].bAlive = !Rig->IsDead();
			World.Heroes[0].Pos = BSWaveWorld::ToArena(Rig->GetOwner()->GetActorLocation(), GetActorLocation());
			if (ReadAllies)
			{
				World.Heroes.SetNum(1);
				World.Facings.SetNum(1);
				ReadAllies(World);
			}
		}
	}
	// Rage du boss final : ses dégâts montent avec le temps de la partie
	if (ABSBossBase* B = Boss.Get(); B && IsRunning())
	{
		const float Rage = Run->GetState().EnrageMult();
		for (const TWeakObjectPtr<ABSBossBase>& Up : Bosses)
		{
			if (Up.IsValid()) { Up->DamageScale = BossOrderDamage * Rage; }
		}
		if (Rage > 1.f && !bEnraged && !B->IsDead())
		{
			bEnraged = true;
			Say(BS_N("Le boss enrage"), BS_N("Ses coups font de plus en plus mal : finis-le vite"), MatchSayCopper, true, EBSAnnounce::Phase);
			TeamSound(TEXT("match.stage_start"), false, B->GetActorLocation(), true);
		}
	}
	Fade.Follow(*GetWorld(), Run->GetState().Clock());
	TickMutators(DeltaSeconds);
	TickResume(DeltaSeconds);
	WatchBoss();
	FollowBoss();
	RefreshMarks();
}

void ABSMatchDirector::PublishState()
{
	UBSMatchFeed* Feed = UBSMatchFeed::Of(this);
	if (!Feed)
	{
		return;
	}
	if (const UBSMatchHeroRig* R = Rig.Get())
	{
		Feed->SetHero(R->IsDead() ? 0.f : R->GetHealth() / FMath::Max(R->GetMaxHealth(), 1.f), R->IsDead());
	}
	const FBSWaveFlow& Flow = Run->GetFlow();
	Feed->SetCounts(Enemies.Num(), Flow.GetFinalWave(), static_cast<float>(Flow.GetCountdown()));
	EBSMatchPhase Moment = EBSMatchPhase::Prep;
	switch (Run->GetState().GetStage())
	{
	case EBSMatchStage::Prep: break;
	case EBSMatchStage::Wave: Moment = EBSMatchPhase::Wave; break;
	case EBSMatchStage::Break: Moment = EBSMatchPhase::Break; break;
	case EBSMatchStage::Boss: Moment = EBSMatchPhase::Boss; break;
	case EBSMatchStage::Over: Moment = IsBossFalling() ? EBSMatchPhase::Boss : (IsVictory() ? EBSMatchPhase::Victory : EBSMatchPhase::Defeat); break;
	}
	// Faits publiés avant le moment : l'écran de fin les lit dès l'annonce de la défaite
	float XpShare = 0.f;
	int32 Gold = 0;
	if (GetProgress(Facts.Level, Gold, XpShare)) { Facts.Gold = Gold; }
	if (const UBSMatchHeroRig* R = Rig.Get())
	{
		Facts.Health = R->GetHealth();
		Facts.MaxHealth = R->GetMaxHealth();
	}
	Facts.Cause = Moment == EBSMatchPhase::Defeat ? BSMatchPlay::ReasonText(Run->GetState().GetReason()) : FString();
	Facts.BossLeft = Moment == EBSMatchPhase::Defeat ? GetBossLeft(Facts.BossId) : 0;
	Feed->SetRun(Facts);
	PublishBuild();
	Feed->SetPhase(Moment, Flow.GetWave());
}

void ABSMatchDirector::PublishBuild()
{
	const FBSRunProgression* P = Progress.IsValid() ? Progress->GetRun() : nullptr;
	const FBSPlayerProgress* Player = P ? P->Player(MatchSlot) : nullptr;
	UBSMenuSubsystem* Menus = GetWorld()->GetSubsystem<UBSMenuSubsystem>();
	if (!Menus || !Player)
	{
		return;
	}
	// Une fusion, un pacte ou une carte changée laisse parfois le même nombre d'objets : on compare la liste elle-même
	const uint32 Sign = BSRunHudFill::SignOf(Player->Picked);
	if (Player->Level == ShownLevel && Sign == ShownSign)
	{
		return;
	}
	ShownLevel = Player->Level;
	ShownSign = Sign;
	Menus->SetBuild(ShownLevel, BSRunHudFill::Cards(Player->Picked, CardArt));
}

void ABSMatchDirector::WatchBoss()
{
	if (!bBossUp || bFinished)
	{
		return;
	}
	const float Far = (Run->GetState().GetConfig().BossArenaEdge + 15.f) * 100.f * 1.5f;
	for (int32 i = Bosses.Num() - 1; i >= 0 && !bFinished; --i)
	{
		ABSBossBase* B = Bosses[i].Get();
		if (!B)
		{
			Bosses.RemoveAt(i);
			BossSeen.RemoveAt(i);
			bBossUp = Bosses.Num() > 0;
			if (!Boss.IsValid() && Bosses.Num() > 0) { Boss = Bosses[0]; }
			UE_LOG(LogBestSlayer, Error, TEXT("Partie : un boss a disparu sans être vaincu"));
			Run->NoteBossMissing();
			continue;
		}
		const FVector Gap = B->GetActorLocation() - GetActorLocation();
		if (!B->IsDead() && (Gap.Z < -800.f || Gap.Size2D() > Far))
		{
			const FVector Feet = FloorAt(FVector2D::ZeroVector);
			B->SetActorLocation(Feet + FVector(0.f, 0.f, B->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
}

bool ABSMatchDirector::GetProgress(int32& OutLevel, int32& OutGold, float& OutXpShare) const
{
	const FBSRunProgression* P = Progress.IsValid() ? Progress->GetRun() : nullptr;
	const FBSPlayerProgress* Player = P ? P->Player(MatchSlot) : nullptr;
	if (!Player)
	{
		return false;
	}
	OutLevel = Player->Level;
	OutGold = Player->Wallet.Amount(TEXT("gold"));
	OutXpShare = FMath::Clamp(static_cast<float>(Player->Xp) / static_cast<float>(FMath::Max(P->XpNeeded(MatchSlot), 1)), 0.f, 1.f);
	return true;
}

void ABSMatchDirector::SyncStats()
{
	UBSMatchHeroRig* R = Rig.Get();
	const UBSProgressionSubsystem* P = Progress.Get();
	const FBSHeroStats* Stats = P ? P->StatsOf(MatchSlot) : nullptr;
	if (R && Stats)
	{
		R->SyncStats(*Stats);
	}
}

void ABSMatchDirector::ReturnHero(const FVector2D& Point, float HealthRatio, float InvulnerabilityS)
{
	UBSMatchHeroRig* R = Rig.Get();
	const ACharacter* Hero = R ? Cast<ACharacter>(R->GetOwner()) : nullptr;
	if (!Hero)
	{
		return;
	}
	const FVector Feet = FloorAt(Point);
	R->Respawn(Feet + FVector(0.f, 0.f, Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f), InvulnerabilityS, HealthRatio);
	bHeroDown = false;
	if (FBSRunProgression* P = Progress.IsValid() ? Progress->GetRun() : nullptr) { P->SetAlive(MatchSlot, true); }
	// Retour mis en scène : trait de lumière, éclats autour du héros tant qu'il est protégé, regard vers le combat
	const FVector Watch = Boss.IsValid() && !Boss->IsDead() ? Boss->GetActorLocation() : GetActorLocation();
	const FVector Look = Watch - Feet;
	AController* Holder = Hero->GetController();
	if (Holder && Look.Size2D() > 100.0)
	{
		Holder->SetControlRotation(FRotator(R->GetStartPitchDeg(), Look.Rotation().Yaw, 0.f));
	}
	if (ABSMatchMarker* Mark = ABSMatchMarker::Drop(*GetWorld(), EBSMatchMark::Return, Feet, 0.f, FMath::Max(InvulnerabilityS, 1.f)))
	{
		Mark->AttachToActor(R->GetOwner(), FAttachmentTransformRules::KeepWorldTransform);
		// Le héros a sa propre séquence de retour : le trait commun la cacherait
		const UBSHeroEntranceComponent* Show = Hero->FindComponentByClass<UBSHeroEntranceComponent>();
		if (Show && Show->GetShow().IsPlaying()) { Mark->HideBeam(); }
	}
	Sound(TEXT("hero.arrival"), Feet, R->HeroId.ToString());
	if (UBSMatchFeed* Feed = UBSMatchFeed::Of(this)) { Feed->NotifyHeroReturn(); }
}

void ABSMatchDirector::PlayMatchEvents()
{
	for (const FBSMatchEvent& E : Run->TakeMatchEvents())
	{
		if (E.Kind == EBSMatchEventKind::HeroRevived) { TeamSound(TEXT("coop_revive"), true, FloorAt(E.Pos), true); }
		if (E.Kind == EBSMatchEventKind::HeroDown || E.Kind == EBSMatchEventKind::HeroRespawn || E.Kind == EBSMatchEventKind::HeroRevived)
		{
			if (E.Slot != MatchSlot)
			{
				OnAllyEvent.Broadcast(E);
				continue;
			}
		}
		switch (E.Kind)
		{
		case EBSMatchEventKind::HeroRespawn:
		{
			TArray<FVector2D> Foes;
			for (const TWeakObjectPtr<ABSEnemyBase>& Enemy : Enemies)
			{
				if (Enemy.IsValid()) { Foes.Add(BSWaveWorld::ToArena(Enemy->GetActorLocation(), GetActorLocation())); }
			}
			for (const TWeakObjectPtr<ABSBossBase>& Up : Bosses)
			{
				if (Up.IsValid()) { Foes.Add(BSWaveWorld::ToArena(Up->GetActorLocation(), GetActorLocation())); }
			}
			const TArray<FVector2D> Hazards = BSWaveWorld::CollectHazards(GetWorld(), GetActorLocation());
			ReturnHero(Run->SafePoint(E.Slot, Foes, Hazards, Ground.Get()), E.HealthRatio, Run->GetState().GetConfig().RespawnInvulnerability);
			break;
		}
		case EBSMatchEventKind::HeroRevived:
			if (const UBSMatchHeroRig* R = Rig.Get())
			{
				// Relève par un allié, pas une réapparition : pose et plan différents
				if (UBSHeroEntranceComponent* Show = R->GetOwner()->FindComponentByClass<UBSHeroEntranceComponent>()) { Show->MarkRevived(); }
			}
			ReturnHero(E.Pos, E.HealthRatio, Run->GetState().GetConfig().Revive.Invuln);
			break;
		case EBSMatchEventKind::StreakChanged:
			// La série est celle de l'équipe : son bonus aussi
			for (const int32 Slot : TeamSlots())
			{
				if (UBSMatchHeroRig* R = RigOf(Slot))
				{
					R->RemoveModifiers(TEXT("streak"));
					if (E.Value > 0.f) { R->AddModifier(TEXT("damage_mult"), EBSStatLayer::Add, E.Value, TEXT("streak")); }
				}
			}
			break;
		case EBSMatchEventKind::Ended:
			Finish();
			break;
		default:
			break;
		}
	}
}

void ABSMatchDirector::PlayWaveEvents()
{
	for (const FBSWaveEvent& E : Run->TakeWaveEvents())
	{
		PlayWaveEvent(E);
	}
	for (const FBSMatchBossOrder& Order : Run->TakeBossOrders())
	{
		if (bFinished) { continue; }
		SpawnBoss(Order);
		if (Order.bTwin) { Say(BS_N("Ils sont deux"), BS_N("Un second boss entre dans l'arène"), MatchSayCopper, true, EBSAnnounce::Phase); }
	}
}

void ABSMatchDirector::PlayWaveEvent(const FBSWaveEvent& E)
{
	const FVector Center = GetActorLocation();
	switch (E.Type)
	{
	case EBSWaveEventType::WaveStarted:
		// Le gong de vague part de UBSMatchFeed (PublishState)
		if (const FBSWaveSpecial* Special = E.Special.IsEmpty() || E.bRift ? nullptr : Run->GetFlow().GetTables().FindSpecial(E.Special))
		{
			Say(Special->Label, Special->Sub, MatchSaySteel, true);
		}
		break;
	case EBSWaveEventType::WaveEnded:
		PlayFinale();
		break;
	case EBSWaveEventType::GatesAnnounced:
	case EBSWaveEventType::PortalsWarn:
	case EBSWaveEventType::GatesOpened:
	case EBSWaveEventType::PortalsOpened:
	{
		const bool bOpen = E.Type == EBSWaveEventType::GatesOpened || E.Type == EBSWaveEventType::PortalsOpened;
		for (int32 i = 0; i < E.GateIds.Num() && i < E.Points.Num(); ++i)
		{
			const FMarkEntry* Found = Marks.FindByPredicate([&E, i](const FMarkEntry& M) { return M.Group == MatchGateGroup && M.Id == E.GateIds[i]; });
			ABSMatchMarker* Gate = Found ? Found->Mark.Get() : nullptr;
			if (!Gate)
			{
				const FVector Feet = FloorAt(E.Points[i]);
				Gate = ABSMatchMarker::Drop(*GetWorld(), EBSMatchMark::Gate, Feet, (Center - Feet).Rotation().Yaw, 0.f, false, 1.f, GateModel);
				FMarkEntry Entry;
				Entry.Group = MatchGateGroup;
				Entry.Id = E.GateIds[i];
				Entry.Mark = Gate;
				Marks.Add(Entry);
			}
			if (Gate) { Gate->SetOpen(bOpen, E.bRift); }
			// La herse qui s'ouvre n'a pas le son de l'annonce ; deux au plus, elles s'ouvrent ensemble
			if (bOpen && i < 2) { TeamSound(TEXT("gate_open"), true, FloorAt(E.Points[i]), true); }
			else if (E.bWithSound && !bOpen && i < 2) { TeamSound(TEXT("match.gate_announce"), false, FloorAt(E.Points[i]), true); }
		}
		break;
	}
	case EBSWaveEventType::GatesClosed:
		DropMarks(MatchGateGroup, 0.8f);
		break;
	case EBSWaveEventType::PortalsClosed:
		for (int32 i = Marks.Num() - 1; i >= 0; --i)
		{
			if (Marks[i].Group == MatchGateGroup && (E.GateIds.Num() == 0 || E.GateIds.Contains(Marks[i].Id)))
			{
				if (ABSMatchMarker* Gate = Marks[i].Mark.Get()) { Gate->Leave(0.8f); }
				Marks.RemoveAt(i);
			}
		}
		break;
	case EBSWaveEventType::GroupAnnounced:
		for (const FBSWaveOrder& Order : E.Orders)
		{
			FMarkEntry Entry;
			Entry.Group = E.GroupId;
			Entry.Mark = ABSMatchMarker::Drop(*GetWorld(), EBSMatchMark::Spawn, FloorAt(Order.At), static_cast<float>(Order.AISeed % 360), static_cast<float>(E.MarkerSeconds), Run->GetFlow().IsRiftWave(),
				Order.Entry.bElite ? static_cast<float>(Run->GetFlow().GetTables().MarkerEliteScale) : 1.f);
			if (Entry.Mark.IsValid()) { Entry.Mark->Announce(Order.Entry.TypeId); }
			Marks.Add(Entry);
		}
		if (E.bWithSound && E.Points.Num() > 0) { TeamSound(TEXT("match.group_spawn"), false, FloorAt(E.Points[0]), true); }
		break;
	case EBSWaveEventType::GroupsCancelled:
		for (const int32 Id : E.GroupIds) { DropMarks(Id, 0.4f); }
		break;
	case EBSWaveEventType::GroupArrived:
	{
		DropMarks(E.GroupId, 0.3f);
		const TArray<FVector2D> Heroes = BSWaveWorld::LivingHeroes(GetWorld(), Center);
		for (FBSWaveOrder Order : E.Orders)
		{
			Order.HealthScale *= static_cast<double>(Mutation.HealthMult);
			if (ABSEnemyBase* Enemy = BSWaveWorld::SpawnOrder(GetWorld(), Order, Center, *Ground, Heroes, this))
			{
				Enemy->OnDied.AddUniqueDynamic(this, &ABSMatchDirector::HandleEnemyDied);
				Enemy->OnLeft.AddUniqueDynamic(this, &ABSMatchDirector::HandleEnemyLeft);
				Enemies.Add(Enemy);
				if (bEntrance) { Enemy->StandGuard(true); } // la garde du boss attend la fin de son entrée
				Meet.Watch(Enemy);
			}
		}
		break;
	}
	default:
		break;
	}
}

void ABSMatchDirector::PlayNotices()
{
	for (const FBSEventNotice& N : Run->TakeNotices())
	{
		if (N.What == TEXT("started")) { LastEvent = Run->GetEvents().Active().Type; }
		const FString Gold = N.Gold > 0 ? BS_PACK("+%d or", N.Gold) : FString();
		// Achat, coffre, pacte, convoi : seul le joueur concerné le voit et l'entend
		const bool bOther = N.Slot > 0 && N.Slot != MatchSlot && BSMatchPlay::IsPersonalNotice(N.What);
		const auto Tell = [this, &N, bOther](const FString& Title, const FString& Sub, const FLinearColor& Color, const TCHAR* Cue)
		{
			if (bOther) { OnAllySay.Broadcast(N.Slot, Title, Sub, Color, FString(Cue)); return; }
			Say(Title, Sub, Color, false);
			Chime(Cue);
		};
		// Petite nouvelle de la partie : toute l'équipe la lit
		const auto Share = [this](const FString& Title, const FString& Sub, const FLinearColor& Color, const TCHAR* Cue)
		{
			Say(Title, Sub, Color, false);
			OnAllySay.Broadcast(0, Title, Sub, Color, FString(Cue));
		};
		if (N.What == TEXT("started"))
		{
			Say(N.Label, N.Sub, MatchSaySteel, true);
			SoundEventStart(LastEvent);
		}
		else if (N.What == TEXT("rift_open"))
		{
			Say(N.Label, N.Sub, MatchSayRift, true);
			TeamSound(TEXT("rift_open"), false, FloorAt(Run->GetRift().PortalPos()), true);
		}
		else if (N.What == TEXT("rift_wave"))
		{
			Say(N.Label, N.Sub, MatchSayRift, true);
			TeamSound(TEXT("faille_dechirure"), true, FVector::ZeroVector, false);
		}
		else if (N.What == TEXT("rift_accepted"))
		{
			bPortalTaken = true;
			Share(BS_N("Faille acceptée"), BS_N("La vague suivante sera plus dure"), MatchSayRift, TEXT("rift_enter"));
			Sound(TEXT("rift_enter"), FloorAt(Run->GetRift().PortalPos()));
		}
		else if (N.What == TEXT("rift_reward"))
		{
			Share(BS_N("Faille refermée"), Gold.IsEmpty() ? FString(BS_N("Récompense gagnée")) : Gold, MatchSayGold, TEXT("rift_close"));
			Chime(TEXT("rift_close"));
		}
		else if (N.What == TEXT("ended"))
		{
			const FString Words = BSMatchPlay::EventEndText(LastEvent, N.Why);
			if (!Words.IsEmpty()) { Share(N.Label, Words, MatchSayIvory, N.Why == TEXT("closed") ? TEXT("rift_close") : TEXT("")); }
			if (N.Why == TEXT("closed")) { Chime(TEXT("rift_close")); }
		}
		else if (N.What == TEXT("pact")) { Tell(BS_N("Pacte conclu"), FString(), MatchSaySteel, TEXT("transformation")); }
		else if (N.What == TEXT("opened"))
		{
			Share(BS_N("Les coffres sont ouverts"), BS_N("Prends-les avant la fin du temps"), MatchSayGold, TEXT("rift_open"));
			Sound(TEXT("rift_open"), FloorAt(Run->GetEvents().PoiPos()));
		}
		else if (N.What == TEXT("bought")) { Tell(N.Sub, BS_PACK("−%d or", N.Gold), MatchSayGold, TEXT("item_gain")); }
		else if (N.What == TEXT("looted")) { Tell(BS_N("Convoi pillé"), Gold, MatchSayGold, TEXT("item_gain")); }
		else if (N.What == TEXT("escorted")) { Tell(BS_N("Convoi arrivé"), Gold, MatchSayGold, TEXT("item_gain_high")); }
		else if (N.What == TEXT("chest")) { Tell(BS_N("Coffre"), Gold, MatchSayGold, TEXT("item_gain")); }
	}
}

// --- Boss -----------------------------------------------------------------------------------------------------------

void ABSMatchDirector::SpawnBoss(const FBSMatchBossOrder& Order)
{
	UClass* Class = BSMatchBosses::ClassFor(Order.Id);
	if (!Class || !Class->IsChildOf(ABSBossBase::StaticClass()))
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Partie : boss « %s » pas encore porté"), *Order.Id);
		Run->NoteBossMissing();
		return;
	}
	const bool bDoor = Order.Id == TEXT("contremaitre") && BossDoor != nullptr && !Order.bTwin;
	const FVector2D Point = bDoor ? BSWaveWorld::ToArena(BossDoor->GetActorLocation(), GetActorLocation()) : Order.At;
	FVector Feet = bDoor ? BossDoor->GetActorLocation() : FloorAt(Point);
	if (bDoor)
	{
		FVector Floor;
		if (Ground->FindFloor(Point, Floor)) { Feet = Floor; }
	}
	const ABSBossBase* Default = CastChecked<ABSBossBase>(Class->GetDefaultObject());
	const FVector Look = (Rig.IsValid() ? Rig->GetOwner()->GetActorLocation() : GetActorLocation()) - Feet;
	const FTransform Xf(FRotator(0.f, Look.Rotation().Yaw, 0.f), Feet + FVector(0.f, 0.f, Default->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() + 2.f));
	ABSBossBase* Spawned = GetWorld()->SpawnActorDeferred<ABSBossBase>(Class, Xf, this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Spawned)
	{
		Run->NoteBossMissing();
		return;
	}
	Spawned->AISeed = Order.AISeed;
	BossOrderDamage = Order.DamageMult;
	Spawned->DamageScale = Order.DamageMult * Run->GetState().EnrageMult();
	Spawned->ArenaCenter = GetActorLocation();
	Spawned->ArenaHalfSizeM = Run->GetState().GetConfig().BossArenaEdge;
	const UGameInstance* Game = GetGameInstance();
	const UBSGameDataSubsystem* Data = Game ? Game->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
	if (bDoor && Data)
	{
		Spawned->IntroTimeOverride = Data->GetData().Slice.BossIntroTime; // entrée par la porte de forge, comme la partie courte
	}
	if (BossJson.Has(Order.Id + TEXT(".") + BSBossArrival::ShortKey() + TEXT(".intro_time")))
	{
		// Déjà vu par toute l'équipe : l'entrée courte. Un seul qui le découvre, et tous voient l'entrée entière
		UBSProfileSubsystem* Known = UBSProfileSubsystem::Get();
		Spawned->bShortArrival = Known && Known->GetStore().IsGuideSeen(TCHAR_TO_UTF8(*UBSBossStage::SeenFlag(Order.Id))) && (!AlliesKnowBoss || AlliesKnowBoss(Order.Id));
	}
	if (Order.bTwin) { Spawned->Tags.Add(UBSBossStage::TwinTag); } // il sort de terre : la porte et la caméra restent au premier
	Spawned->bFinalBoss = Order.bFinal;
	Spawned->bRareStagger = true;
	Spawned->PatienceMult = Order.PatienceMult;
	Spawned->StaggerCap = Order.StaggerCap;
	Spawned->RiposteCooldownMult = Order.RiposteCooldownMult;
	Spawned->RecoverMult = Order.RecoverMult;
	Spawned->HitCapShare = Order.HitCapShare;
	Spawned->bChains = Order.bChains;
	Spawned->TeamSize = TeamSize();
	Spawned->bAllowPhaseTimer = false; // éteint aussi en partie complète : choix de Juan David (unreal/DECISIONS.md, D-01)
	if (UBSMatchBody* Stand = Spawned->FindComponentByClass<UBSMatchBody>())
	{
		// PV du créneau : ils remplacent ceux du boss, donc la part de l'équipe se compte ici aussi
		Stand->WantedHealth = Order.Health * (Data ? BSBossRules::CoopHealthMult(Spawned->TeamSize, Data->GetData().BossCommon.CoopHealthPerHero) : 1.f);
		Stand->HealthMult = Order.HealthMult;
	}
	Spawned->OnBossDied.AddUniqueDynamic(this, &ABSMatchDirector::HandleBossDied);
	Spawned->OnBossPhaseChanged.AddUniqueDynamic(this, &ABSMatchDirector::HandleBossPhase);
	Spawned->OnRequestAdds.AddUniqueDynamic(this, &ABSMatchDirector::HandleBossAdds);
	if (UBSMatchHeroRig* R = Rig.Get()) { Spawned->OnShake.AddUniqueDynamic(R, &UBSMatchHeroRig::HandleBossShake); }
	if (!Order.bTwin || !Boss.IsValid() || Boss->IsDead()) { Boss = Spawned; }
	Bosses.Add(Spawned);
	BossSeen.Add(FBossSeen());
	bBossUp = true;
	BossId = Order.Id;
	BossXpScale = Order.XpScale;
	Spawned->FinishSpawning(Xf);
	if (!Order.bTwin)
	{
		BossTeam.LeaveDelayS = BossJson.NumberOr(TEXT("coop.leave_delay_s"), -1.f);
		BossTeam.Begin(Spawned->TeamSize);
		ClearForBoss(*Spawned, Feet);
	}
	if (!Order.bTwin) { Run->CallGuard(BSWaveWorld::ToArena(Feet, GetActorLocation()), false); }
	OnBossSpawned.Broadcast(Spawned);
	const FString Arrival = BossJson.TextOr(Order.Id + TEXT(".arrival.style"), FString());
	if (Arrival.IsEmpty() || !UBSBossStage::IsStagingOn())
	{
		// UBSBossStage met en scène la porte, le saut, la Faille et la sortie de terre ; sans mise en scène, le boss perce l'arène dans une gerbe d'éclats
		if (ABSMatchMarker* Mark = ABSMatchMarker::Drop(*GetWorld(), EBSMatchMark::Spawn, Feet, Look.Rotation().Yaw + 35.f, 0.f, false, MatchBossMarkScale)) { Mark->Leave(1.4f); }
	}
	if (UBSMatchFeed* Feed = UBSMatchFeed::Of(this)) { Feed->NotifyBoss(Spawned); } // cri d'arrivée compris
	// À plusieurs : ce que l'équipe peut faire ensemble contre lui, dit à tous
	const FString Hint = Spawned->TeamSize > 1 && !Order.bTwin ? BossJson.TextOr(Order.Id + TEXT(".coop_hint.text"), FString()) : FString();
	if (!Hint.IsEmpty())
	{
		const FString HintTitle = BossJson.TextOr(Order.Id + TEXT(".coop_hint.title"), BS_N("À plusieurs"));
		Say(HintTitle, Hint, MatchSayGold, false);
		OnAllySay.Broadcast(0, HintTitle, Hint, MatchSayGold, FString());
	}
}

void ABSMatchDirector::ClearForBoss(const ABSBossBase& Arriving, const FVector& Feet)
{
	const FBSExitTuning Tuning = FBSExitTuning::Load(BossJson, Arriving.BossId.ToString(), Arriving.bShortArrival);
	if (!Tuning.IsOn() || Arriving.GetBossState() != EBSBossState::Intro)
	{
		return;
	}
	bEntrance = true;
	if (UBSProgressionSubsystem* P = Progress.Get()) { P->bHoldLevelOffers = true; } // aucune carte ne coupe l'entrée du boss
	double Near = TNumericLimits<double>::Max(), Far = 0.0;
	for (const TWeakObjectPtr<ABSEnemyBase>& Enemy : Enemies)
	{
		if (!Enemy.IsValid() || Enemy->IsDead()) { continue; }
		const double Gap = FVector::Dist2D(Enemy->GetActorLocation(), Feet);
		Near = FMath::Min(Near, Gap);
		Far = FMath::Max(Far, Gap);
	}
	const FVector Heart = Tuning.HeartOver(Feet);
	FVector Crowd = FVector::ZeroVector;
	int32 Leavers = 0;
	const FBSMatchConfig& Limits = Run->GetState().GetConfig();
	const FBSExitArena Arena{GetActorLocation(), (Limits.ArenaRadius > 0.f ? Limits.ArenaRadius : Limits.ArenaHalfSize) * 100.f, Limits.ArenaRadius > 0.f};
	for (const TWeakObjectPtr<ABSEnemyBase>& Enemy : Enemies)
	{
		if (!Enemy.IsValid() || Enemy->IsDead()) { continue; }
		const FVector At = Enemy->GetActorLocation() - FVector(0.0, 0.0, Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		const float Rank = Far - Near > 1.0 ? static_cast<float>((FVector::Dist2D(At, Feet) - Near) / (Far - Near)) : 0.f;
		if (!Enemy->IsLeaving()) { Crowd += At; ++Leavers; }
		Enemy->BeginExit(FBSSurvivorExit::Plan(Tuning, At, Heart, Rank, Arena));
	}
	if (Leavers > 0)
	{
		// Un seul son pour toute la vague, quand le premier s'en va ; les invités l'entendent par la réplique du boss
		UBSAudioSubsystem::CueAfter(this, Tuning.StartS, BSExitCue::Of(Tuning.Style), Crowd / static_cast<double>(Leavers), Arriving.BossId.ToString(), true);
	}
	for (TActorIterator<ABSEnemyProjectile> It(GetWorld()); It; ++It)
	{
		It->Destroy();
	}
	BSWaveWorld::ClearHazards(GetWorld());
}

void ABSMatchDirector::TickEntrance()
{
	if (!bEntrance || Bosses.ContainsByPredicate([](const TWeakObjectPtr<ABSBossBase>& B) { return B.IsValid() && B->GetBossState() == EBSBossState::Intro; }))
	{
		return;
	}
	bEntrance = false;
	for (const TWeakObjectPtr<ABSEnemyBase>& Enemy : Enemies)
	{
		if (Enemy.IsValid()) { Enemy->StandGuard(false); }
	}
	UBSProgressionSubsystem* P = Progress.Get();
	if (P && HeldOffers.Num() == 0 && !bFinished)
	{
		P->bHoldLevelOffers = false;
		P->OpenPending();
	}
}

void ABSMatchDirector::FollowTeam(float Dt)
{
	if (!bTeamPlay || !bBossUp || !BossTeam.Step(TeamSize(), Dt))
	{
		return;
	}
	bool bLess = false;
	for (const TWeakObjectPtr<ABSBossBase>& Up : Bosses)
	{
		if (!Up.IsValid()) { continue; }
		bLess = BossTeam.Size < Up->TeamSize;
		Up->ScaleForTeam(BossTeam.Size);
	}
	const FString Title = bLess ? BS_N("Un joueur est parti") : BS_N("L'équipe se complète");
	const FString Sub = BS_N("Le boss s'adapte à l'équipe : sa barre ne bouge pas");
	Say(Title, Sub, MatchSaySteel, false);
	OnAllySay.Broadcast(0, Title, Sub, MatchSaySteel, FString());
}

void ABSMatchDirector::HandleBossDied()
{
	if (IsRunning() && !bFinished)
	{
		const int32 At = Bosses.IndexOfByPredicate([](const TWeakObjectPtr<ABSBossBase>& B) { return B.IsValid() && B->IsDead(); });
		if (At == INDEX_NONE)
		{
			return;
		}
		// Le vaincu devient le boss courant : butin, dépouille et dernier plan sont pour lui
		Boss = Bosses[At];
		FallenBosses.AddUnique(Boss->BossId.ToString());
		if (Shift.IsValid() && !Boss->bFinalBoss) { ShiftDue.AddUnique(Boss->BossId.ToString()); }
		Bosses.RemoveAt(At);
		BossSeen.RemoveAt(At);
		bBossUp = Bosses.Num() > 0;
		bQuietDeath = bBossUp;
		CorpseHits.Reset();
		CorpseHitsDone = 0;
		FallingBoss = Boss;
		ChimeAt = -1.f;
		DeathAge = 0.f;
		CorpseAt = Boss->GetActorLocation() - FVector(0.f, 0.f, Boss->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		const FString Impacts = BossId + TEXT(".model.death_impacts");
		for (int32 i = 0; i < BossJson.ArrayNum(Impacts); ++i)
		{
			const FString Key = FBSFlatJson::Key(Impacts, i);
			CorpseHits.Add({BossJson.NumberOr(Key + TEXT(".at_s"), MatchDeathClipS * BossJson.NumberOr(Key + TEXT(".t"), 0.85f)), BossJson.NumberOr(Key + TEXT(".power"), 1.f)});
		}
		if (CorpseHits.Num() == 0) { CorpseHits.Add({MatchDeathClipS * 0.85f, 1.f}); }
		// Le coup de grâce se voit avant tout le reste ; Finish pose ensuite son propre ralenti si la partie s'arrête là
		Freeze(DeathBeat.StopMs);
		if (UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>()) { Stage->AddShake(DeathBeat.Shake); }
		if (UBSMatchHeroRig* R = Rig.Get()) { R->RumbleBy(DeathBeat.Shake); }
		const int32 Winner = CreditOf(Boss->GetVanquisher());
		HealOnKill(Winner);
		if (bQuietDeath)
		{
			Run->NoteBossKilled(Winner);
			if (UBSProgressionSubsystem* Purse = Progress.Get()) { Purse->DropForTwin(CorpseAt, BossJson.IntOr(BossId + TEXT(".xp"), 0) * BossXpScale, Run->GetFlow().GetWave()); }
			if (Corpse.IsValid()) { Corpse->Destroy(); }
			Corpse = Boss;
			if (Bosses.Num() > 0) { Boss = Bosses[0]; }
			Say(BS_N("Il en reste un"), BS_N("L'autre se bat toujours"), MatchSayCopper, true, EBSAnnounce::Phase);
			return;
		}
		UBSProgressionSubsystem* P = Progress.Get();
		if (P) { P->bHoldLevelOffers = true; } // aucune carte ne coupe la chute du boss
		bHoldOffers = true;
		Run->NoteBossKilled(Winner);
		bHoldOffers = false;
		if (P && HeldOffers.Num() == 0) { P->bHoldLevelOffers = false; }
		// La dépouille d'un boss de mi-parcours se défait (BSBossRemains) ; celle du boss final reste
		if (Boss.IsValid() && !Boss->bFinalBoss)
		{
			if (Corpse.IsValid()) { Corpse->Destroy(); }
			Corpse = Boss;
		}
	}
}

void ABSMatchDirector::HandleBossPhase(int32 Phase)
{
	if (IsRunning())
	{
		Run->NoteBossPhase();
		// Double Boss : la garde sort près de celui qui change de phase, pas de celui que le joueur vient de frapper
		for (int32 I = 0; I < Bosses.Num() && I < BossSeen.Num(); ++I)
		{
			const ABSBossBase* Up = Bosses[I].Get();
			if (!Up || Up->IsDead() || Up->GetBossPhase() == BossSeen[I].Phase) { continue; }
			BossSeen[I].Phase = Up->GetBossPhase();
			Run->CallGuard(BSWaveWorld::ToArena(Up->GetActorLocation(), GetActorLocation()), true);
		}
		Freeze(PhaseBeat.StopMs);
		if (UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>()) { Stage->AddShake(PhaseBeat.Shake); }
		if (UBSMatchHeroRig* R = Rig.Get()) { R->RumbleBy(PhaseBeat.Shake); }
	}
}

void ABSMatchDirector::HandleBossAdds(ABSBossBase* Caller, FName Type, const TArray<FVector>& Points)
{
	for (const FVector& Point : Points)
	{
		if (IsRunning()) { Run->AddBossAdd(Type.ToString(), BSWaveWorld::ToArena(Point, GetActorLocation())); }
	}
}

void ABSMatchDirector::HandleEnemyDied(ABSEnemyBase* Enemy, bool bKilledByHero)
{
	if (!Enemy || !IsRunning() || bFinished)
	{
		return;
	}
	const FVector Feet = Enemy->GetActorLocation() - FVector(0.f, 0.f, Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	if (bKilledByHero)
	{
		const int32 Winner = CreditOf(Enemy->GetKiller());
		Run->NoteEnemyKilled(Winner);
		LastKillAt = GetWorld()->GetTimeSeconds();
		LastKillFeet = Feet;
		LastKillSlot = Winner;
		HealOnKill(Winner);
	}
	else if (Enemy->GetHealth() <= 0.f)
	{
		Run->NoteEnemyKilled(0); // tué par un Pétard sans héros derrière : l'équipe le compte, personne n'en a le mérite
	}
	const UBSWaveSpawnInfo* Info = UBSWaveSpawnInfo::Of(Enemy);
	UBSProgressionSubsystem* P = Progress.Get();
	if (!Info || !P || Enemy->GetHealth() > 0.f)
	{
		return; // retiré sans avoir été vaincu : pas de butin
	}
	const FBSEliteTables* Elites = !Enemy->IsLeaving() && !Info->bElite && Run->LastWord() ? UBSEliteDataSubsystem::Find(this) : nullptr;
	if (Elites) { ABSEliteZone::SpawnZone(GetWorld(), BSEliteRules::AtWave(Elites->Affixes.Burst, Enemy->DamageScale), Enemy->GetActorLocation(), Enemy); }
	if (!Info->bElite && !Enemy->IsLeaving()) { Run->Relay(Enemy->EnemyId.ToString(), BSWaveWorld::ToArena(Feet, GetActorLocation())); }
	FBSKillLoot Kill;
	Kill.Xp = XpOf(*Enemy, *Info);
	Kill.bElite = Info->bElite;
	Kill.Affix = Info->Affix;
	Kill.Share = static_cast<double>(Info->Share);
	P->DropForKill(Feet, Kill, Info->Wave);
}

int32 ABSMatchDirector::XpOf(const ABSEnemyBase& Enemy, const UBSWaveSpawnInfo& Info)
{
	const UGameInstance* Game = GetGameInstance();
	const UBSGameDataSubsystem* Data = Game ? Game->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
	const FBSEnemyData* Type = Data ? Data->FindEnemy(Enemy.EnemyId) : nullptr;
	const auto Xp = BSMatchPlay::KillXp(Type ? Type->GetNumber(TEXT("xp"), 1.f) : 1.f, Info.XpMult, Info.XpScale);
	return Run->GetTwist().KillXp(Xp, XpCarry, static_cast<double>(Info.Share));
}

void ABSMatchDirector::HandleEnemyLeft(ABSEnemyBase* Enemy)
{
	const UBSWaveSpawnInfo* Info = Enemy ? UBSWaveSpawnInfo::Of(Enemy) : nullptr;
	UBSProgressionSubsystem* P = Progress.Get();
	if (Info && P && IsRunning() && !bFinished) { P->DropXp(FloorAt(BSWaveWorld::ToArena(Enemy->GetExit().From, GetActorLocation())), XpOf(*Enemy, *Info)); }
}

// --- Fin de partie --------------------------------------------------------------------------------------------------

void ABSMatchDirector::Finish()
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	// Combat figé : ennemis, tirs et boss debout s'arrêtent ; un boss vaincu finit de s'effondrer
	for (const TWeakObjectPtr<ABSEnemyBase>& Enemy : Enemies)
	{
		if (Enemy.IsValid()) { Enemy->CustomTimeDilation = 0.f; }
	}
	for (TActorIterator<ABSEnemyProjectile> It(GetWorld()); It; ++It)
	{
		It->Destroy();
	}
	for (const TWeakObjectPtr<ABSBossBase>& Up : Bosses)
	{
		if (Up.IsValid() && !Up->IsDead()) { Up->CustomTimeDilation = 0.f; }
	}
	BSWaveWorld::ClearHazards(GetWorld());
	if (Shift.IsValid()) { Shift->SetAwake(false); } // les pièges se figent avec le combat
	if (UBSMatchHeroRig* R = Rig.Get())
	{
		// Une arrivée ou une relève en cours rend le corps et l'image avant le plan de fin ; un héros à terre y reste
		if (UBSHeroEntranceComponent* Show = R->GetOwner()->FindComponentByClass<UBSHeroEntranceComponent>(); Show && !R->IsDead()) { Show->StopSequence(); }
		if (UBSHeroLensComponent* Lens = R->GetOwner()->FindComponentByClass<UBSHeroLensComponent>()) { Lens->CancelShot(); }
		R->SetInputLocked(true);
		// Tourné vers le boss qui tombe ; en victoire, les menus du jeu posent ensuite leur propre plan devant le héros
		R->StartEndShot(Boss.Get());
	}
	UGameplayStatics::SetGlobalTimeDilation(this, MatchEndSlow);
	SlowUntil = GetWorld()->GetRealTimeSeconds() + MatchEndSlowS;
	if (UBSProgressionSubsystem* P = Progress.Get()) { P->EndRun(); }
	for (const FMarkEntry& M : Marks)
	{
		if (ABSMatchMarker* Mark = M.Mark.Get()) { Mark->Leave(0.5f); }
	}
	Marks.Reset();
	Toasts.Reset();
	UE_LOG(LogBestSlayer, Log, TEXT("Partie finie : %s %s, vague %d, %s, %d éliminations"), IsVictory() ? TEXT("victoire") : TEXT("défaite"),
		*Run->GetState().GetReason(), Run->GetFlow().GetWave(), *BSMatchPlay::ClockText(Run->GetState().Clock()), Run->GetState().GetKills());
}

// --- Repères et interactions ----------------------------------------------------------------------------------------

void ABSMatchDirector::DropMarks(int32 Group, float FadeS)
{
	for (int32 i = Marks.Num() - 1; i >= 0; --i)
	{
		if (Marks[i].Group == Group)
		{
			if (ABSMatchMarker* Mark = Marks[i].Mark.Get()) { Mark->Leave(FadeS); }
			Marks.RemoveAt(i);
		}
	}
}

ABSMatchMarker* ABSMatchDirector::KeepMark(int32 Id, EBSMatchMark Kind, bool bWanted, const FVector2D& Point, const FVector2D& Toward,
	UStaticMesh* Model)
{
	const int32 At = Marks.IndexOfByPredicate([Id](const FMarkEntry& M) { return M.Group == MatchEventGroup && M.Id == Id; });
	if (!bWanted)
	{
		if (At != INDEX_NONE)
		{
			if (ABSMatchMarker* Mark = Marks[At].Mark.Get()) { Mark->Leave(0.5f); }
			Marks.RemoveAt(At);
		}
		return nullptr;
	}
	const FVector Feet = FloorAt(Point);
	if (At == INDEX_NONE)
	{
		FMarkEntry Entry;
		Entry.Group = MatchEventGroup;
		Entry.Id = Id;
		Entry.Mark = ABSMatchMarker::Drop(*GetWorld(), Kind, Feet, (BSWaveWorld::ToWorld(Toward, GetActorLocation()) - Feet).Rotation().Yaw,
			0.f, false, 1.f, Model);
		Marks.Add(Entry);
		return Entry.Mark.Get();
	}
	ABSMatchMarker* Kept = Marks[At].Mark.Get();
	if (Kept) { Kept->SetActorLocation(Feet); } // le convoi avance
	return Kept;
}

void ABSMatchDirector::RefreshMarks()
{
	if (bFinished)
	{
		return;
	}
	const FBSEventDirector& Events = Run->GetEvents();
	const FBSRiftDirector& Rift = Run->GetRift();
	EBSMatchMark Shape = EBSMatchMark::Altar;
	switch (Events.Active().Type)
	{
	case EBSMatchEventType::Merchant: Shape = EBSMatchMark::Merchant; break;
	case EBSMatchEventType::Convoy: Shape = EBSMatchMark::Convoy; break;
	case EBSMatchEventType::Breach: Shape = EBSMatchMark::Breach; break;
	default: break;
	}
	const FVector2D Middle = FVector2D::ZeroVector;
	ABSMatchMarker* Place = KeepMark(MatchPoiMark, Shape, Events.HasPoi(), Events.PoiPos(),
		Shape == EBSMatchMark::Convoy ? Events.ConvoyTarget() : Middle, EventModels.FindRef(Events.Active().Id));
	if (Place && Events.IsBreachOpen()) { Place->SetOpen(true, true); }
	KeepMark(MatchRiftMark, EBSMatchMark::Rift, Rift.IsPortalOpen(), Rift.PortalPos(), Middle);
	if (Rift.IsPortalOpen())
	{
		if (!bPortalUp) { bPortalTaken = false; }
		bPortalUp = true;
		PortalFeet = FloorAt(Rift.PortalPos());
	}
	else if (bPortalUp)
	{
		bPortalUp = false;
		if (!bPortalTaken)
		{
			Say(BS_N("La Faille s'est refermée"), FString(), MatchSayRift, false);
			OnAllySay.Broadcast(0, BS_N("La Faille s'est refermée"), FString(), MatchSayRift, FString());
			TeamSound(TEXT("rift_close"), true, PortalFeet, true);
		}
	}
	for (const FBSBreachChest& Chest : Events.Chests())
	{
		KeepMark(Chest.Id, EBSMatchMark::Chest, true, Chest.Pos, Middle, ChestModel);
	}
	for (int32 i = Marks.Num() - 1; i >= 0; --i)
	{
		const int32 Id = Marks[i].Id;
		if (Marks[i].Group == MatchEventGroup && Id > 0 && !Events.Chests().ContainsByPredicate([Id](const FBSBreachChest& C) { return C.Id == Id; }))
		{
			if (ABSMatchMarker* Mark = Marks[i].Mark.Get()) { Mark->Leave(0.35f); }
			Marks.RemoveAt(i);
		}
	}
}

FLinearColor ABSMatchDirector::GuideColor(EBSMatchEventType Type)
{
	return Type == EBSMatchEventType::Breach ? MatchSayRift : (Type == EBSMatchEventType::Altar ? MatchSaySteel : MatchSayGold);
}

TArray<FBSMatchGuide> ABSMatchDirector::GetGuides() const
{
	TArray<FBSMatchGuide> Out;
	if (!IsRunning() || bFinished || bHeroDown || !Rig.IsValid())
	{
		return Out;
	}
	const auto Point = [this, &Out](const FVector2D& At, const FLinearColor& Color, const FString& Title = FString())
	{
		FBSMatchGuide Guide;
		Guide.At = GuideSpot(At);
		Guide.Color = Color;
		Guide.Title = Title;
		Out.Add(Guide);
	};
	for (const FMarkEntry& M : Marks)
	{
		const ABSMatchMarker* Gate = M.Group == MatchGateGroup ? M.Mark.Get() : nullptr;
		if (!Gate) { continue; }
		bool bRift = false;
		FBSMatchGuide Guide;
		Guide.At = Gate->GetActorLocation() + FVector(0.0, 0.0, 200.0); // milieu de l'arche
		Guide.bGate = true;
		Guide.bAnnounced = !Gate->IsOpen(bRift);
		Guide.Color = bRift ? MatchSayRift : MatchSaySteel;
		Out.Add(Guide);
	}
	const FBSEventDirector& Events = Run->GetEvents();
	if (Events.IsBreachOpen() && Events.Chests().Num() > 0)
	{
		// Un seul coffre à la fois, le plus proche
		const FVector2D Hero = BSWaveWorld::ToArena(Rig->GetOwner()->GetActorLocation(), GetActorLocation());
		FVector2D Near = Events.Chests()[0].Pos;
		for (const FBSBreachChest& Chest : Events.Chests())
		{
			if ((Chest.Pos - Hero).SizeSquared() < (Near - Hero).SizeSquared()) { Near = Chest.Pos; }
		}
		Point(Near, MatchSayGold);
	}
	else if (Events.HasPoi())
	{
		Point(Events.PoiPos(), GuideColor(Events.Active().Type), Events.Active().Label);
	}
	if (Run->GetRift().IsPortalOpen()) { Point(Run->GetRift().PortalPos(), MatchSayRift, Run->GetRift().GetConfig().Label); }
	return Out;
}

FString ABSMatchDirector::GetEventLine(bool& bOutUrgent) const
{
	bOutUrgent = false;
	if (!IsRunning() || bFinished || !Run->GetEvents().IsActive())
	{
		return FString();
	}
	const float Left = Run->GetEvents().TimeLeft();
	bOutUrgent = Left <= BSMatchPlay::EventUrgentS;
	return BSMatchPlay::EventLine(Run->GetEvents().Active().Label, Left);
}

bool ABSMatchDirector::GetEscort(float& OutShare, bool& bOutNear) const
{
	OutShare = IsRunning() && !bFinished ? Run->GetEvents().EscortShare() : -1.f;
	bOutNear = OutShare >= 0.f && Run->GetEvents().IsEscorted();
	return OutShare >= 0.f;
}

bool ABSMatchDirector::CanAct(int32 Slot) const
{
	if (!IsRunning() || bFinished) { return false; }
	if (Slot == MatchSlot) { return !bHeroDown; }
	const UBSMatchHeroRig* R = RigOf(Slot);
	return R && !R->IsDead();
}

FString ABSMatchDirector::PromptOf(int32 Slot, bool& bOutActs) const
{
	const FString Words = CanAct(Slot) ? Run->Prompt(Slot) : FString();
	bOutActs = !Words.IsEmpty() && Run->PromptActs(Slot);
	return Words;
}

const FBSMerchantStall* ABSMatchDirector::StallOf(int32 Slot) const
{
	const UBSMatchHeroRig* R = RigOf(Slot);
	if (!R || !CanAct(Slot))
	{
		return nullptr;
	}
	const FBSEventDirector& Events = Run->GetEvents();
	const FVector2D Hero = BSWaveWorld::ToArena(R->GetOwner()->GetActorLocation(), GetActorLocation());
	return Events.HasPoi() && (Hero - Events.PoiPos()).Size() <= FBSMatchRun::PoiRadius ? Events.StallOf(Slot) : nullptr;
}

FString ABSMatchDirector::InteractAs(int32 Slot)
{
	return CanAct(Slot) ? Run->Interact(Slot) : FString(TEXT("not_in_match"));
}

FString ABSMatchDirector::BuyAs(int32 Slot, int32 Index)
{
	return StallOf(Slot) ? Run->BuyFromMerchant(Slot, Index) : FString(TEXT("out_of_reach"));
}

FString ABSMatchDirector::GetPrompt() const
{
	bool bActs = false;
	return PromptOf(MatchSlot, bActs);
}

const FBSMerchantStall* ABSMatchDirector::GetStall() const
{
	return StallOf(MatchSlot);
}

void ABSMatchDirector::PressInteract()
{
	// Touche encore tenue après avoir fermé l'étal : elle ne le rouvre pas
	if (const UBSMenuSubsystem* Menus = GetWorld()->GetSubsystem<UBSMenuSubsystem>(); Menus && Menus->IsHeldSinceClose(TEXT("interact"))) { return; }
	if (BSMerchantStage::Open(*this)) { return; }
	// Rien à faire ici même : la touche appelle le Forgeron
	if (UBSForgeSubsystem* Forge = GetWorld()->GetSubsystem<UBSForgeSubsystem>(); Forge && !IsInteractTaken() && Forge->TryOpen())
	{
		return;
	}
	if (GetPrompt().IsEmpty())
	{
		return;
	}
	const FString Refusal = InteractAs(MatchSlot);
	if (!Refusal.IsEmpty()) { Refuse(Refusal); }
}

void ABSMatchDirector::NoteForgeClosed()
{
	if (!bTeamPlay && IsRunning()) { Run->NoteForgeClosed(); }
}

void ABSMatchDirector::PressBuy(int32 Index)
{
	if (!GetStall())
	{
		return;
	}
	const FString Refusal = BuyAs(MatchSlot, Index);
	if (!Refusal.IsEmpty()) { Refuse(Refusal); }
}

// --- Économie et héros vus par la partie ----------------------------------------------------------------------------

void ABSMatchDirector::Grant(int32 Slot, const TArray<FBSResourceAmount>& Gains)
{
	if (FBSRunProgression* P = Progress.IsValid() ? Progress->GetRun() : nullptr) { P->Grant(Slot, Gains); }
}

FString ABSMatchDirector::SpendRefusal(int32 Slot, const TArray<FBSResourceAmount>& Costs) const
{
	const FBSRunProgression* P = Progress.IsValid() ? Progress->GetRun() : nullptr;
	const FBSPlayerProgress* Player = P ? P->Player(Slot) : nullptr;
	return Player ? Player->Wallet.Refusal(Costs) : FString(BS_N("Indisponible"));
}

bool ABSMatchDirector::Spend(int32 Slot, const TArray<FBSResourceAmount>& Costs)
{
	FBSRunProgression* P = Progress.IsValid() ? Progress->GetRun() : nullptr;
	return P && P->Spend(Slot, Costs);
}

bool ABSMatchDirector::MaxHealthOf(int32 Slot, float& OutCurrent, float& OutBase) const
{
	const UBSMatchHeroRig* R = RigOf(Slot);
	const float Base = Slot == MatchSlot ? BaseMaxHealth : AllyBaseHealth.FindRef(Slot);
	if (!R || !R->IsReady() || Base <= 0.f)
	{
		return false;
	}
	OutCurrent = R->GetMaxHealth();
	OutBase = Base;
	return true;
}

bool ABSMatchDirector::AddModifier(int32 Slot, const FString& Stat, const FString& Layer, float Value, const FString& Source)
{
	UBSMatchHeroRig* R = RigOf(Slot);
	return R && R->AddModifier(Stat, MatchLayer(Layer), Value, Source);
}

void ABSMatchDirector::RemoveModifiers(int32 Slot, const FString& Source)
{
	if (UBSMatchHeroRig* R = RigOf(Slot)) { R->RemoveModifiers(Source); }
}

void ABSMatchDirector::OpenRewardOffer(int32 Slot, const FString& MinRarity)
{
	// Faille : « rare » ou mieux ; Autel, Convoi et boss : « épique » ou mieux (unreal/DECISIONS.md, D-02). Godot ignore
	// min_rarity (wave_manager.gd > _grant_reward_offer) et ouvre toujours de l'épique
	if (bHoldOffers)
	{
		HeldOffers.Add({Slot, MinRarity});
		return;
	}
	if (UBSProgressionSubsystem* P = Progress.Get()) { P->OpenReward(Slot, MinRarity); }
}

TArray<FBSItemDef> ABSMatchDirector::DrawMerchantItems(int32 Slot, const FString& MinRarity, int32 Count, FBSGameRng& Rng)
{
	const FBSRunProgression* P = Progress.IsValid() ? Progress->GetRun() : nullptr;
	return P ? P->RollStock(Slot, Rng, Count, MinRarity) : TArray<FBSItemDef>();
}

bool ABSMatchDirector::GiveItem(int32 Slot, const FBSItemDef& Item)
{
	FBSRunProgression* P = Progress.IsValid() ? Progress->GetRun() : nullptr;
	return P && P->GiveItem(Slot, Item);
}

TArray<FBSResourceAmount> ABSMatchDirector::RollChest(int32 Wave, int32 Slot)
{
	FBSRunProgression* P = Progress.IsValid() ? Progress->GetRun() : nullptr;
	return P ? P->RollDrops(Slot, TEXT("chest"), Wave) : TArray<FBSResourceAmount>();
}

void ABSMatchDirector::RewardWave(int32 Wave)
{
	if (UBSProgressionSubsystem* P = Progress.Get()) { P->FinishWave(Wave, true); }
}

void ABSMatchDirector::RewardMidBoss(int32 Wave)
{
	UBSProgressionSubsystem* P = Progress.Get();
	if (P && Boss.IsValid())
	{
		const FVector Feet = Boss->GetActorLocation() - FVector(0.f, 0.f, Boss->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		P->DropForBoss(Feet, BossJson.IntOr(BossId + TEXT(".xp"), 0) * BossXpScale, Wave);
	}
}

void ABSMatchDirector::CollectLoot()
{
	if (UBSProgressionSubsystem* P = Progress.Get()) { P->FinishWave(IsRunning() ? Run->GetFlow().GetWave() : 0, false); }
}
