#include "Tutorial/BSPracticeStage.h"

#include "UI/BSComfort.h"
#include "Core/BSSettingsSubsystem.h"
#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Bosses/BSCrapaudEgg.h"
#include "Bosses/BSRecycleurProps.h"
#include "Combat/BSFeedbackModels.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Data/BSGamePaths.h"
#include "Enemies/BSBestiaryLines.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Kismet/GameplayStatics.h"
#include "Match/BSMatchBosses.h"
#include "Match/BSMatchFx.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchHud.h"
#include "Match/BSMatchMarker.h"
#include "Match/BSHudWords.h"
#include "Match/BSMatchPlay.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Presentation/BSBossStage.h"
#include "Presentation/BSCombatFx.h"
#include "Presentation/BSRecyclerScraps.h"
#include "Progression/BSProgressionSubsystem.h"
#include "Tutorial/BSTrainingController.h"
#include "Tutorial/BSTrainingHeroes.h"
#include "UI/Hud/BSRunHudStats.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UI/Menus/BSMenuTravel.h"
#include "Vfx/BSVfxWorld.h"
#include "Waves/BSMatchFeed.h"
#include "Core/BSLangue.h"

namespace BSPracticeStageDetail
{
	/** Emplacement du joueur dans la progression. */
	constexpr int32 HeroSlot = 1;
	/** Distance d'apparition d'un boss sans porte, et d'une relance (m). */
	constexpr float BossFarM = 13.f;
	constexpr float ReturnFarM = 9.f;
	/** Graine des morceaux du Grand Recycleur : deux séances donnent les mêmes places. */
	constexpr uint64 ScrapSeed = 1;
	/** Dépouille : elle s'enfonce, puis disparaît (s) ; mêmes temps qu'un boss de mi-parcours. */
	constexpr float SinkFromS = 4.4f;
	constexpr float SinkToS = 6.f;
	/** Stats de progression reportées tous les quarts de seconde. */
	constexpr float StatEveryS = 0.25f;
	/** Gabarit des éclats d'un boss qui perce le sol. */
	constexpr float BossMarkScale = 3.6f;
	/** Image presque figée pendant un gel ; mêmes valeurs que la partie. */
	constexpr float SlowRate = 0.04f;
	constexpr float DeathClipS = 2.4f;
	/** Renfort : annonce au sol (s) et distance gardée avec le héros (m). */
	constexpr float AddWarnS = 0.9f;
	constexpr float AddClearM = 5.f;
	constexpr float AddApartM = 1.6f;
	/** Distance minimale entre une relance et le boss (m). */
	constexpr float ReturnClearM = 9.f;
	constexpr int32 MaxThreats = 4;

	static FBSMenuColor Tint(const FColor& C) { return FBSMenuColor{C.R / 255.f, C.G / 255.f, C.B / 255.f, 1.f}; }

	/** Retire tous les acteurs d'une classe. */
	template <typename TActor>
	static void Sweep(UWorld* World)
	{
		for (TActorIterator<TActor> It(World); It; ++It)
		{
			It->Destroy();
		}
	}
}

ABSPracticeStage::ABSPracticeStage()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Center")));
}

void ABSPracticeStage::SetArena(const FBSArenaStage& InArena, AActor* InDoor)
{
	Arena = InArena;
	Door = InDoor;
}

bool ABSPracticeStage::Begin(ABSTrainingController& InPlayer)
{
	if (!Super::Begin(InPlayer))
	{
		return false;
	}
	TArray<FString> Errors;
	BSFlatJsonLoader::LoadDataFile(TEXT("bosses.json"), BossJson, Errors);
	FBSFlatJson Feel;
	if (BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Feel, Errors))
	{
		const auto Beat = [&Feel](const TCHAR* Moment, FBeat& Out)
		{
			const FString Key = FString(TEXT("boss_show.")) + Moment;
			Out.StopMs = Feel.NumberOr(Key + TEXT(".hitstop_ms"), Out.StopMs);
			Out.Shake = Feel.NumberOr(Key + TEXT(".shake"), Out.Shake);
		};
		Beat(TEXT("intro"), RevealBeat);
		Beat(TEXT("phase"), PhaseBeat);
		Beat(TEXT("death"), DeathBeat);
		FallShake = Feel.NumberOr(TEXT("boss_death.shake"), FallShake);
		ChimeDelayS = Feel.NumberOr(TEXT("boss_death.reward_delay_s"), ChimeDelayS);
	}
	for (const FString& Error : Errors)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Entraînement : %s"), *Error);
	}
	FBSWaveSelection Choice;
	Choice.Map = Arena.MapId;
	if (BSWaveWorld::LoadTables(Choice, Tables))
	{
		Ground = MakeUnique<FBSWaveWorldGround>(GetWorld(), GetActorLocation(), Tables);
		HalfSizeM = static_cast<float>(Tables.ArenaHalfSize);
	}
	FBSFlatJson Maps;
	FBSFlatJson Waves;
	TArray<FString> EdgeErrors;
	BSFlatJsonLoader::LoadDataFile(TEXT("arena_maps.json"), Maps, EdgeErrors);
	BSFlatJsonLoader::LoadDataFile(TEXT("arena_waves.json"), Waves, EdgeErrors);
	for (const FString& Error : EdgeErrors)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Entraînement : %s"), *Error);
	}
	BossEdgeM = BSPractice::BossEdge(Maps, Waves, Arena.MapId, HalfSizeM);
	BSPractice::KeepOnGround(Arena.PlayHalfM, HalfSizeM, BossEdgeM);
	Overlay = MakeShared<FBSPracticeOverlay>(InPlayer.GetCatalog());
	ReadHero(*Overlay);
	WriteSounds(*Overlay);
	FBSTrainingShowTuning& Show = Overlay->Danger.Show;
	const auto Num = [&Feel](const TCHAR* Key, float& Value) { Value = Feel.NumberOr(FString(TEXT("boss_show.")) + Key, Value); };
	Num(TEXT("card_seconds"), Show.CardS);
	Num(TEXT("letterbox_px"), Show.BandPx);
	Num(TEXT("letterbox_in_s"), Show.BandS);
	Num(TEXT("name_font_px"), Show.NamePx);
	Num(TEXT("epithet_font_px"), Show.EpithetPx);
	Num(TEXT("intro.flash_alpha"), Show.IntroFlash);
	Num(TEXT("phase.flash_alpha"), Show.PhaseFlash);
	Num(TEXT("death.flash_alpha"), Show.DeathFlash);
	BSFlatJsonLoader::LoadFile(BSGamePaths::Asset(TEXT("ui/cards/card_art.json")), CardArt, Errors); // sans elle : emblème commun
	OnSettings();
	InPlayer.SetOverlay(Overlay);
	return true;
}

void ABSPracticeStage::OnSettings()
{
	if (Overlay.IsValid())
	{
		const FBSTrainingDanger Stock;
		Overlay->Danger.Melee = Adapted(Stock.Melee);
		Overlay->Danger.Shot = Adapted(Stock.Shot);
	}
}

/** Dès que le kit du héros est prêt : progression ouverte, réglages posés. */
bool ABSPracticeStage::TryStart()
{
	UBSMatchHeroRig* Rig = HeroRig();
	if (Rig == nullptr || !Rig->IsReady())
	{
		return false;
	}
	bStarted = true;
	PlaceScraps();
	UBSProgressionSubsystem* P = GetWorld()->GetSubsystem<UBSProgressionSubsystem>();
	// Graine fixe : deux essais donnent les mêmes cartes
	if (P != nullptr && P->BeginRun(1, TEXT("tranche")) && P->RegisterHero(BSPracticeStageDetail::HeroSlot, Hero(), Rig->HeroId.ToString()))
	{
		Progress = P;
		ItemHandle = P->OnItemTaken.AddWeakLambda(this, [this](int32 Slot, const FBSItemDef& Item)
		{
			UBSMatchHeroRig* R = HeroRig();
			if (R != nullptr && Slot == BSPracticeStageDetail::HeroSlot)
			{
				SyncStats();
				R->TakeItem(Item);
			}
		});
		SyncStats();
	}
	else
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Entraînement : progression non lancée, « +1 niveau » sera sans effet"));
	}
	ApplyCheats();
	HurtHandle = Rig->OnHurt.AddWeakLambda(this, [this](const FVector& From)
	{
		const FVector To = From - HeroFeet();
		if (Player.IsValid() && To.Size2D() > 1.0)
		{
			Overlay->Danger.NoteHurt(static_cast<float>(FRotator::NormalizeAxis(To.Rotation().Yaw - Player->GetControlRotation().Yaw)));
		}
		else
		{
			Overlay->Danger.NoteHurtAround();
		}
	});
	Publish();
	PlayCue(TEXT("hero.arrival"));
	return true;
}

void ABSPracticeStage::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	EndSlow(); // le ralenti ne survit pas au changement de carte
	if (UBSProgressionSubsystem* P = Progress.Get())
	{
		P->OnItemTaken.Remove(ItemHandle);
		P->EndRun();
	}
	Super::EndPlay(EndPlayReason);
}

// --- Terrain -------------------------------------------------------------------------------------------------------

FVector ABSPracticeStage::FloorAt(const FVector2D& Point) const
{
	FVector Feet;
	return Ground.IsValid() && Ground->FindFloor(Point, Feet) ? Feet : BSWaveWorld::ToWorld(Point, GetActorLocation());
}

FVector ABSPracticeStage::FreePoint(float DistM, const TArray<FVector2D>& Avoid, float AvoidM, bool bAway, float BossBodyM) const
{
	const FVector2D Me = BSWaveWorld::ToArena(HeroFeet(), GetActorLocation());
	const float ViewDeg = Player.IsValid() ? static_cast<float>(Player->GetControlRotation().Yaw) : 0.f;
	FVector2D Ahead = BSWaveWorld::ToArena(HeroFeet() + FRotator(0.f, ViewDeg, 0.f).Vector() * 100.0, GetActorLocation()) - Me;
	const float Edge = BSPractice::SpawnEdge(BossBodyM > 0.f ? BossEdgeM : HalfSizeM, HalfSizeM);
	if (bAway && Avoid.Num() > 0 && FVector2D::Distance(Me, Avoid[0]) > 0.1) { Ahead = (Me - Avoid[0]).GetSafeNormal(); }
	const auto Clear = [&Avoid, AvoidM](const FVector2D& At)
	{
		for (const FVector2D& Point : Avoid)
		{
			if (FVector2D::Distance(At, Point) < AvoidM) { return false; }
		}
		return true;
	};
	const auto Fits = [this, BossBodyM](const FVector2D& At)
	{
		if (!Ground.IsValid()) { return true; }
		if (!Ground->IsFree(At)) { return false; }
		// IsFree ne contrôle que le gabarit d'un ennemi : le tour d'un boss se vérifie en huit points
		for (int32 Side = 0; BossBodyM > 0.f && Side < 8; ++Side)
		{
			const float Round = FMath::DegreesToRadians(static_cast<float>(Side) * 45.f);
			if (!Ground->IsFree(At + FVector2D(FMath::Cos(Round), FMath::Sin(Round)) * static_cast<double>(BossBodyM))) { return false; }
		}
		return true;
	};
	for (int32 Try = 0; Try < 24; ++Try)
	{
		// Devant, puis de plus en plus de côté ; un second tour plus près si l'arène est encombrée
		const float Turn = FMath::DegreesToRadians(static_cast<float>((Try % 12 + 1) / 2) * 30.f * (Try % 2 == 0 ? 1.f : -1.f));
		const float Far = Try < 12 ? DistM : DistM * 0.65f;
		const FVector2D Way(Ahead.X * FMath::Cos(Turn) - Ahead.Y * FMath::Sin(Turn), Ahead.X * FMath::Sin(Turn) + Ahead.Y * FMath::Cos(Turn));
		const FVector2D At = Me + Way * Far;
		if (FMath::Abs(At.X) < Edge && FMath::Abs(At.Y) < Edge && Clear(At) && Fits(At))
		{
			return FloorAt(At);
		}
	}
	// Encombré de partout : le centre, ou le quart de l'arène opposé à ce qu'on évite
	const FVector2D Far = Clear(FVector2D::ZeroVector) ? FVector2D::ZeroVector : Avoid[0].GetSafeNormal() * -static_cast<double>(FMath::Max(AvoidM, Edge * 0.5f));
	return FloorAt(Far.IsNearlyZero() && !Clear(Far) ? FVector2D(static_cast<double>(Edge) * 0.5, 0.0) : Far);
}

void ABSPracticeStage::PlaceScraps(bool bMoveHero)
{
	UWorld* World = GetWorld();
	if (ABSRecyclerScraps::Find(*World) != nullptr)
	{
		return;
	}
	ACharacter* Me = Hero();
	const auto IsHeroFree = [this]() { return Ground.IsValid() && Ground->IsFree(BSWaveWorld::ToArena(HeroFeet(), GetActorLocation())); };
	const bool bWasFree = bMoveHero && Me != nullptr && IsHeroFree();
	ABSRecyclerScraps::Ensure(*World, BSPracticeStageDetail::ScrapSeed, GetActorLocation(), HalfSizeM);
	if (bWasFree && !IsHeroFree())
	{
		// Une épave est tombée sur lui : il est reposé à côté, jamais pris dedans
		const FVector Beside = FreePoint(BSPracticeStageDetail::AddClearM);
		Me->SetActorLocation(Beside + FVector(0.0, 0.0, Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0), false, nullptr, ETeleportType::TeleportPhysics);
	}
}

// --- Boss ----------------------------------------------------------------------------------------------------------

void ABSPracticeStage::ClearFoes()
{
	using namespace BSPracticeStageDetail;
	UWorld* World = GetWorld();
	Sweep<ABSBossBase>(World);
	Sweep<ABSEnemyBase>(World);
	Sweep<ABSEnemyProjectile>(World);
	Sweep<ABSCrapaudEgg>(World);
	Sweep<ABSRecycleurCube>(World);
	Sweep<ABSRecycleurSaw>(World);
	// Les épaves restent : un Grand Recycleur renvoyé rend les siennes, comme à sa mort (UBSBossStage)
	BSWaveWorld::ClearHazards(World);
	Boss.Reset();
	Corpse.Reset();
	Adds.Reset();
	Falls.Reset();
	DeathAge = ChimeAt = RevealAt = -1.f;
	if (Overlay.IsValid()) { Overlay->Danger.Clear(); }
	EndSlow();
	Publish();
}

void ABSPracticeStage::Dismiss()
{
	const ABSBossBase* Body = Boss.IsValid() ? Boss.Get() : Corpse.Get();
	if (Body != nullptr)
	{
		const FVector Feet = Body->GetActorLocation() - FVector(0.0, 0.0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		if (ABSMatchMarker* Mark = ABSMatchMarker::Drop(*GetWorld(), EBSMatchMark::Spawn, Feet, static_cast<float>(Body->GetActorRotation().Yaw) + 35.f, 0.f, false, BSPracticeStageDetail::BossMarkScale)) { Mark->Leave(0.7f); }
		// Une dépouille déjà en train de se dissoudre part sans choc : seul un boss debout ébranle le sol
		if (Boss.IsValid()) { PlayAt(TEXT("wall_slam"), Feet); }
		if (UBSBossStage* Shaker = GetWorld()->GetSubsystem<UBSBossStage>(); Shaker != nullptr && Boss.IsValid()) { Shaker->AddShake(0.35f); }
	}
	ClearFoes();
}

void ABSPracticeStage::Publish() const
{
	UBSMatchFeed* Feed = UBSMatchFeed::Of(this);
	const UBSMatchHeroRig* Rig = HeroRig();
	if (Feed == nullptr || Rig == nullptr || !bStarted)
	{
		return;
	}
	// La vague 1 donne à la musique sa tenue de combat ; aucune fin de partie n'est jamais publiée : rien à enregistrer
	Feed->SetPhase(Boss.IsValid() ? EBSMatchPhase::Boss : EBSMatchPhase::Prep, 1);
	Feed->SetHero(Rig->GetHealth() / FMath::Max(Rig->GetMaxHealth(), 1.f), Rig->IsDead());
}

void ABSPracticeStage::Hold(const FBeat& Beat, bool bShake)
{
	const double Until = GetWorld()->GetRealTimeSeconds() + static_cast<double>(Beat.StopMs) / 1000.0;
	if (Beat.StopMs > 0.f && FBSHitstopModel::bAllowed && Until > SlowUntil)
	{
		UGameplayStatics::SetGlobalTimeDilation(this, BSPracticeStageDetail::SlowRate);
		SlowUntil = Until;
	}
	UBSBossStage* Shaker = GetWorld()->GetSubsystem<UBSBossStage>();
	if (bShake && Shaker != nullptr) { Shaker->AddShake(Beat.Shake); }
	if (UBSMatchHeroRig* Rig = HeroRig()) { Rig->RumbleBy(Beat.Shake); }
}

void ABSPracticeStage::SlowFor(float Share, float RealS)
{
	const double Until = GetWorld()->GetRealTimeSeconds() + static_cast<double>(RealS);
	if (RealS > 0.f && FBSHitstopModel::bAllowed && Until > SlowUntil)
	{
		UGameplayStatics::SetGlobalTimeDilation(this, Pace * FMath::Clamp(Share, BSPracticeStageDetail::SlowRate, 1.f));
		SlowUntil = Until;
	}
}

void ABSPracticeStage::EndSlow()
{
	if (SlowUntil >= 0.0)
	{
		SlowUntil = -1.0;
		UGameplayStatics::SetGlobalTimeDilation(this, Pace);
	}
}

void ABSPracticeStage::Summon(const FString& InBossId)
{
	using namespace BSPracticeStageDetail;
	UClass* Class = BSMatchBosses::ClassFor(InBossId);
	if (Class == nullptr || !Class->IsChildOf(ABSBossBase::StaticClass()))
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Entraînement : boss « %s » inconnu"), *InBossId);
		return;
	}
	Dismiss();
	if (const ABSRecyclerScraps* Held = ABSRecyclerScraps::Find(*GetWorld()); Held != nullptr && (!Held->IsSolid() || Held->IsActorTickEnabled()))
	{
		// Un Recycleur les tient encore, ou elles volent (leur tick ne tourne qu'en vol) : elles reprennent leurs places d'un
		// coup, au lieu de retomber sur le boss appelé
		Sweep<ABSRecyclerScraps>(GetWorld());
	}
	// Le Grand Recycleur reprend aussitôt ses morceaux : le héros n'a pas à être décalé
	PlaceScraps(InBossId != TEXT("grand_recycleur")); // avant de chercher la place du boss : il n'apparaît pas dans une épave
	// La porte défoncée par le Contremaître précédent se referme : son entrée se rejoue en entier
	if (UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>()) { Stage->RepairDoor(); }
	const ABSBossBase* Default = CastChecked<ABSBossBase>(Class->GetDefaultObject());
	const float BodyM = Default->GetCapsuleComponent()->GetUnscaledCapsuleRadius() * 0.01f;
	const bool bDoor = InBossId == TEXT("contremaitre") && Door.IsValid();
	const FVector Feet = bDoor ? FloorAt(BSWaveWorld::ToArena(Door->GetActorLocation(), GetActorLocation())) : FreePoint(BossFarM, {BSWaveWorld::ToArena(HeroFeet(), GetActorLocation())}, 6.f, false, BodyM);
	const FVector Look = (HeroFeet() - Feet).GetSafeNormal2D();
	const float YawDeg = static_cast<float>(Look.Rotation().Yaw);
	const FTransform Xf(FRotator(0.f, YawDeg, 0.f), Feet + FVector(0.0, 0.0, Default->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() + 2.0));
	ABSBossBase* Spawned = GetWorld()->SpawnActorDeferred<ABSBossBase>(Class, Xf, this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (Spawned == nullptr)
	{
		return;
	}
	// Une graine par appel : les enchaînements changent d'un essai à l'autre, dans le même ordre à chaque lancement
	Spawned->AISeed = NextSeed++;
	Spawned->ArenaCenter = GetActorLocation();
	Spawned->ArenaHalfSizeM = BossEdgeM;
	Spawned->bFinalBoss = false;
	Spawned->bRareStagger = true;
	Spawned->bAllowPhaseTimer = false;
	const UGameInstance* Game = GetGameInstance();
	const UBSGameDataSubsystem* Data = Game != nullptr ? Game->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
	if (bDoor && Data != nullptr)
	{
		Spawned->IntroTimeOverride = Data->GetData().Slice.BossIntroTime;
	}
	Spawned->OnBossDied.AddUniqueDynamic(this, &ABSPracticeStage::HandleBossDied);
	Spawned->OnBossPhaseChanged.AddUniqueDynamic(this, &ABSPracticeStage::HandleBossPhase);
	Spawned->OnRequestAdds.AddUniqueDynamic(this, &ABSPracticeStage::HandleAdds);
	if (UBSMatchHeroRig* Rig = HeroRig()) { Spawned->OnShake.AddUniqueDynamic(Rig, &UBSMatchHeroRig::HandleBossShake); }
	Boss = Spawned;
	BossId = InBossId;
	Spawned->FinishSpawning(Xf);
	const FString Arrival = BossJson.TextOr(InBossId + TEXT(".arrival.style"), FString());
	if (Arrival.IsEmpty() || !UBSBossStage::IsStagingOn())
	{
		// Sans mise en scène propre, le boss perce le sol dans une gerbe d'éclats
		if (ABSMatchMarker* Mark = ABSMatchMarker::Drop(*GetWorld(), EBSMatchMark::Spawn, Feet, YawDeg + 35.f, 0.f, false, BossMarkScale)) { Mark->Leave(1.4f); }
	}
	if (UBSMatchFeed* Feed = UBSMatchFeed::Of(this)) { Feed->NotifyBoss(Spawned); }
	ShowAge = 0.f;
	bStaged = UBSBossStage::RevealOf(Spawned, -1.f) >= 0.f;
	RevealAt = 0.f; // l'instant exact se lit une fois la mise en scène prête (WatchArrival)
	Publish();
	Meter.Reset(Dealt); // les dégâts par seconde se lisent sur ce boss, pas sur le précédent
	if (Panel.IsValid()) { Panel->SetNotice(Player->GetCatalog().Texts.Format(TEXT("practice.sheet.summoned"), {BSMatchPlay::BossLabel(InBossId)})); }
}

void ABSPracticeStage::HandleBossDied()
{
	const ABSBossBase* Body = Boss.Get();
	if (Body == nullptr)
	{
		return;
	}
	FallAt = Body->GetActorLocation() - FVector(0.0, 0.0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	Falls.Reset();
	FallsDone = 0;
	const FString Impacts = BossId + TEXT(".model.death_impacts");
	for (int32 I = 0; I < BossJson.ArrayNum(Impacts); ++I)
	{
		const FString Key = FBSFlatJson::Key(Impacts, I);
		const float Share = BossJson.NumberOr(Key + TEXT(".t"), 0.85f);
		Falls.Add({BossJson.NumberOr(Key + TEXT(".at_s"), BSPracticeStageDetail::DeathClipS * Share), BossJson.NumberOr(Key + TEXT(".power"), 1.f)});
	}
	if (Falls.Num() == 0) { Falls.Add({BSPracticeStageDetail::DeathClipS * 0.85f, 1.f}); }
	DeathAge = 0.f;
	ChimeAt = RevealAt = -1.f;
	Corpse = Boss;
	CorpseAge = 0.f;
	Boss.Reset();
	Adds.Reset();
	Hold(DeathBeat);
	Overlay->Danger.NoteDeath();
	Publish();
	if (Panel.IsValid()) { Panel->SetNotice(BSHudWords::Beaten(BSMatchPlay::BossLabel(BossId))); }
}

void ABSPracticeStage::HandleBossPhase(int32 Phase)
{
	Hold(PhaseBeat);
	Overlay->Danger.NotePhase();
	if (Panel.IsValid()) { Panel->SetNotice(BSHudWords::Phase(BSMatchPlay::BossLabel(BossId), Phase)); }
}

void ABSPracticeStage::SummonFoe(const FString& TypeId)
{
	int32 Present = Adds.Num();
	for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It) { Present += It->IsDead() ? 0 : 1; }
	if (!BSPractice::FoeAllowed(Present))
	{
		if (Panel.IsValid()) { Panel->SetNotice(BSHudWords::FieldFull(BSPractice::MaxFoes)); }
		return;
	}
	const FVector2D Me = BSWaveWorld::ToArena(HeroFeet(), GetActorLocation());
	HandleAdds(nullptr, FName(*TypeId), {FreePoint(BSPracticeStageDetail::ReturnFarM, {Me}, 6.f)});
	FString Title, Rule;
	if (Panel.IsValid() && BSBestiaryLines::Line(TypeId, Title, Rule)) { Panel->SetNotice(BSLangue::Tr(Rule)); }
}

void ABSPracticeStage::HandleAdds(ABSBossBase* Caller, FName Type, const TArray<FVector>& Points)
{
	using namespace BSPracticeStageDetail;
	const FVector2D Me = BSWaveWorld::ToArena(HeroFeet(), GetActorLocation());
	for (const FVector& Point : Points)
	{
		FVector2D At = BSPractice::AddPoint(BSWaveWorld::ToArena(Point, GetActorLocation()), Me, AddClearM, BossEdgeM - 2.f);
		TArray<FVector2D> Taken;
		for (const FAdd& Before : Adds) { Taken.Add(Before.Order.At); }
		const bool bTaken = Taken.ContainsByPredicate([&At](const FVector2D& Other) { return FVector2D::Distance(At, Other) < AddApartM; });
		if (bTaken || (Ground.IsValid() && !Ground->IsFree(At))) { At = BSWaveWorld::ToArena(FreePoint(ReturnFarM, Taken, AddApartM), GetActorLocation()); }
		FAdd Add;
		Add.Order.Entry.TypeId = Type.ToString();
		Add.Order.At = At;
		Add.Order.Wave = 1;
		Add.Order.bBossAdd = true;
		Add.Order.AISeed = NextSeed++;
		Add.Left = AddWarnS;
		const FVector Feet = FloorAt(At);
		if (Adds.Num() == 0) { PlayCueAt(TEXT("match.group_spawn"), Feet); }
		if (ABSMatchMarker* Mark = ABSMatchMarker::Drop(*GetWorld(), EBSMatchMark::Spawn, Feet, static_cast<float>(Add.Order.AISeed * 67 % 360), AddWarnS))
		{
			Mark->Announce(Add.Order.Entry.TypeId);
		}
		Adds.Add(Add);
	}
}

void ABSPracticeStage::WatchAdds(float Dt)
{
	for (int32 I = Adds.Num() - 1; I >= 0; --I)
	{
		Adds[I].Left -= Dt;
		if (Adds[I].Left <= 0.f)
		{
			const FBSWaveOrder Order = Adds[I].Order;
			Adds.RemoveAt(I);
			if (Ground.IsValid())
			{
				BSWaveWorld::SpawnOrder(GetWorld(), Order, GetActorLocation(), *Ground, BSWaveWorld::LivingHeroes(GetWorld(), GetActorLocation()), this);
			}
		}
	}
}

void ABSPracticeStage::WatchArrival(float Dt)
{
	const ABSBossBase* Body = Boss.Get();
	const bool bIntro = Body != nullptr && Body->GetBossState() == EBSBossState::Intro;
	Overlay->Danger.bIntro = bIntro;
	if (Body == nullptr || RevealAt < 0.f)
	{
		return;
	}
	ShowAge += Dt;
	bStaged = bStaged || UBSBossStage::RevealOf(Body, -1.f) >= 0.f;
	RevealAt = UBSBossStage::RevealOf(Body, 0.35f);
	if (bIntro && ShowAge < RevealAt)
	{
		return;
	}
	RevealAt = -1.f;
	const FBSBossData Sheet = Body->GetBossData();
	const FColor Accent = FColor::FromHex(BossJson.TextOr(BossId + TEXT(".model.telegraph"), FString(TEXT("#E0331F"))));
	Overlay->Danger.NoteReveal(BSMatchPlay::BossLabel(BossId), BSLangue::Tr(Sheet.Epithet), BSPracticeStageDetail::Tint(Accent));
	Hold(RevealBeat, !bStaged); // une arrivée mise en scène a déjà ses propres secousses
}

void ABSPracticeStage::WatchFall(float Dt)
{
	if (DeathAge < 0.f)
	{
		return;
	}
	DeathAge += Dt;
	FVector HitAt = FallAt;
	float HitShare = 1.f;
	while (Falls.Num() > 0 && UBSBossStage::CorpseLanded(Corpse.Get(), FallsDone, DeathAge, Falls[0].At, HitAt, HitShare))
	{
		++FallsDone;
		const float Power = Falls[0].Power * HitShare;
		Falls.RemoveAt(0);
		PlayAt(TEXT("boss_corpse_fall"), HitAt);
		ABSVfxWorld::BossCorpse(this, TEXT("boss_corpse_fall"), HitAt, Power);
		if (UBSBossStage* Shaker = GetWorld()->GetSubsystem<UBSBossStage>()) { Shaker->AddShake(FallShake * Power); }
		if (UBSMatchHeroRig* Rig = HeroRig()) { Rig->RumbleBy(FallShake * Power); }
		if (Falls.Num() == 0)
		{
			PlayAt(TEXT("boss_corpse_rumble"), HitAt);
			ABSVfxWorld::BossCorpse(this, TEXT("boss_corpse_rumble"), HitAt);
			ChimeAt = DeathAge + ChimeDelayS;
		}
	}
	if (ChimeAt >= 0.f && DeathAge >= ChimeAt)
	{
		PlayCue(TEXT("boss_victory"));
		ABSVfxWorld::BossCorpse(this, TEXT("boss_victory"), FallAt);
		DeathAge = ChimeAt = -1.f;
	}
}

void ABSPracticeStage::WatchBoss()
{
	ACharacter* Me = Hero();
	if (Me != nullptr && HeroFeet().Z < GetActorLocation().Z - 800.0)
	{
		// Tombé hors de l'arène : reposé au centre, comme au tutoriel
		Me->SetActorLocation(FloorAt(FVector2D::ZeroVector) + FVector(0.0, 0.0, Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0), false, nullptr, ETeleportType::TeleportPhysics);
		Me->GetCharacterMovement()->StopMovementImmediately();
	}
	ABSBossBase* Body = Boss.Get();
	if (Body == nullptr || Body->IsDead())
	{
		return;
	}
	const FVector Gap = Body->GetActorLocation() - GetActorLocation();
	if (Gap.Z < -800.0 || Gap.Size2D() > (BossEdgeM + 15.f) * 150.0)
	{
		const FVector Feet = FloorAt(FVector2D::ZeroVector);
		Body->SetActorLocation(Feet + FVector(0.0, 0.0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0), false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void ABSPracticeStage::SinkCorpse(float Dt)
{
	using namespace BSPracticeStageDetail;
	ABSBossBase* Body = Corpse.Get();
	if (Body == nullptr)
	{
		return;
	}
	// Les dépouilles mises en scène (UBSBossStage) se dissolvent puis partent d'elles-mêmes : les enfoncer avant cacherait tout
	if (BossJson.Has(Body->BossId.ToString() + TEXT(".model.shatter.vanish.after_s"))) { return; }
	CorpseAge += Dt;
	if (CorpseAge < SinkFromS)
	{
		return;
	}
	Body->GetCharacterMovement()->DisableMovement();
	const float K = FMath::Clamp((CorpseAge - SinkFromS) / (SinkToS - SinkFromS), 0.f, 1.f);
	const float Speed = 4.8f * Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * K / (SinkToS - SinkFromS);
	Body->SetActorLocation(Body->GetActorLocation() - FVector(0.0, 0.0, Speed * Dt), false, nullptr, ETeleportType::TeleportPhysics);
	if (K >= 1.f)
	{
		Corpse.Reset();
		Body->Destroy();
	}
}

// --- Héros ---------------------------------------------------------------------------------------------------------

void ABSPracticeStage::ApplyCheats() const
{
	UBSMatchHeroRig* Rig = HeroRig();
	if (Rig == nullptr)
	{
		return;
	}
	Rig->RemoveModifiers(BSPractice::Source());
	for (const FBSPracticeMod& Mod : BSPractice::Modifiers(Cheats))
	{
		Rig->AddModifier(Mod.Stat, EBSStatLayer::Mult, Mod.Value, BSPractice::Source());
	}
	BSTrainingHeroes::SetShield(Hero(), Cheats.bInvincible);
}

void ABSPracticeStage::SyncStats() const
{
	UBSMatchHeroRig* Rig = HeroRig();
	const FBSHeroStats* Stats = Progress.IsValid() ? Progress->StatsOf(BSPracticeStageDetail::HeroSlot) : nullptr;
	if (Rig != nullptr && Stats != nullptr)
	{
		Rig->SyncStats(*Stats);
	}
}

void ABSPracticeStage::FillPause(FBSMenuRun& Run) const
{
	Run.Time = PlayedS;
	Run.Dealt = Dealt;
	const FBSRunProgression* Progression = Progress.IsValid() ? Progress->GetRun() : nullptr;
	const FBSPlayerProgress* Mine = Progression != nullptr ? Progression->Player(BSPracticeStageDetail::HeroSlot) : nullptr;
	const FBSHeroStats* Stats = Progress.IsValid() ? Progress->StatsOf(BSPracticeStageDetail::HeroSlot) : nullptr;
	const auto Mult = [Stats](const TCHAR* Name) { return Stats != nullptr ? Stats->GetOr(Name, 1.f) : 1.f; };
	float DamageMult = Mult(TEXT("damage_mult"));
	const float SpeedMult = Mult(TEXT("move_speed_mult"));
	float CooldownMult = Mult(TEXT("skill_cooldown_mult"));
	for (const FBSPracticeMod& Mod : BSPractice::Modifiers(Cheats))
	{
		// Les réglages du panneau comptent aussi : la pause dit ce que le héros vaut en ce moment
		const FString Stat = FString(Mod.Stat);
		if (Stat == TEXT("damage_mult")) { DamageMult *= Mod.Value; }
		else if (Stat == TEXT("skill_cooldown_mult")) { CooldownMult *= Mod.Value; }
	}
	const auto Head = [&Run](const FString& Label, float Value, bool bLessIsBetter)
	{
		const int32 Way = FMath::IsNearlyEqual(Value, 1.f, 0.005f) ? 0 : ((Value > 1.f) != bLessIsBetter ? 1 : -1);
		Run.Headline.Add(FBSMenuStat{Label, BSRunHudFormat::Stat(FString(TEXT("mult")), Value), Way});
	};
	Head(BS_TR("Dégâts"), DamageMult, false);
	Head(BS_TR("Vitesse de déplacement"), SpeedMult, false);
	Head(BS_TR("Recharge de compétence"), CooldownMult, true);
	if (Mine == nullptr)
	{
		return;
	}
	for (const FBSItemDef& Item : Mine->Picked)
	{
		if (FBSMenuPicked* Same = Run.Picked.FindByPredicate([&Item](const FBSMenuPicked& C) { return C.Id == Item.Id; }))
		{
			++Same->Count;
			continue;
		}
		FBSMenuPicked Card;
		Card.Id = Item.Id;
		Card.Emblem = BSTutorial::Emblem(CardArt, Item.Id, Item.Family, Item.Hero, Item.Kit);
		Card.Name = BSLangue::Tr(Item.Name);
		Card.Rarity = Item.Rarity;
		Card.Description = BSLangue::ShowLines(Item.Description);
		Card.Special = Item.Special;
		Card.Kit = Item.Kit;
		Card.bAugment = Item.IsKitItem();
		Run.Picked.Add(Card);
	}
}

int32 ABSPracticeStage::GetHeroLevel() const
{
	FBSRunProgression* Run = Progress.IsValid() ? Progress->GetRun() : nullptr;
	const FBSPlayerProgress* Mine = Run != nullptr ? Run->Player(BSPracticeStageDetail::HeroSlot) : nullptr;
	return Mine != nullptr ? Mine->Level : 1;
}

void ABSPracticeStage::LevelUp()
{
	if (Overlay->bDown)
	{
		++LevelsDue;
		return;
	}
	FBSRunProgression* Run = Progress.IsValid() ? Progress->GetRun() : nullptr;
	const FBSPlayerProgress* Mine = Run != nullptr ? Run->Player(BSPracticeStageDetail::HeroSlot) : nullptr;
	if (Mine != nullptr)
	{
		Run->AddXp(BSPracticeStageDetail::HeroSlot, BSPractice::XpToNextLevel(Mine->Xp, Run->XpNeeded(BSPracticeStageDetail::HeroSlot)));
	}
}

void ABSPracticeStage::WatchDown(float Dt)
{
	UBSMatchHeroRig* Rig = HeroRig();
	const ACharacter* Body = Hero();
	if (Rig == nullptr || Body == nullptr)
	{
		return;
	}
	const bool bDown = Rig->IsDead();
	FBSRunProgression* Run = Progress.IsValid() ? Progress->GetRun() : nullptr;
	if (bDown && !Overlay->bDown && Run != nullptr) { Run->SetAlive(BSPracticeStageDetail::HeroSlot, false); }
	Overlay->bDown = bDown;
	if (!bDown)
	{
		DownS = 0.f;
		return;
	}
	DownS += Dt;
	if (DownS < BSPractice::RespawnDelayS)
	{
		return;
	}
	DownS = 0.f;
	Overlay->bDown = false;
	TArray<FVector2D> Danger;
	if (Boss.IsValid()) { Danger.Add(BSWaveWorld::ToArena(Boss->GetActorLocation(), GetActorLocation())); }
	const FVector Feet = FreePoint(BSPracticeStageDetail::ReturnFarM, Danger, BSPracticeStageDetail::ReturnClearM, true);
	Rig->Respawn(Feet + FVector(0.0, 0.0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0), BSPractice::RespawnShieldS, 1.f);
	if (Run != nullptr) { Run->SetAlive(BSPracticeStageDetail::HeroSlot, true); }
	const FVector Look = (Boss.IsValid() ? Boss->GetActorLocation() : GetActorLocation()) - Feet;
	if (Player.IsValid() && Look.Size2D() > 100.0)
	{
		Player->SetControlRotation(FRotator(Rig->GetStartPitchDeg(), Look.Rotation().Yaw, 0.f));
	}
	if (ABSMatchMarker* Mark = ABSMatchMarker::Drop(*GetWorld(), EBSMatchMark::Return, Feet, 0.f, BSPractice::RespawnShieldS))
	{
		Mark->AttachToActor(Hero(), FAttachmentTransformRules::KeepWorldTransform);
	}
	UBSAudioSubsystem::Cue(this, FString(TEXT("hero.arrival")), Feet, Rig->HeroId.ToString());
	if (UBSMatchFeed* Feed = UBSMatchFeed::Of(this)) { Feed->NotifyHeroReturn(); }
	for (; LevelsDue > 0; --LevelsDue) { LevelUp(); }
	ApplyCheats(); // une relance remet le kit à neuf : les réglages du panneau restent
}

// --- Panneau -------------------------------------------------------------------------------------------------------

void ABSPracticeStage::OnPanelKey()
{
	ABSTrainingController* PC = Player.Get();
	if (PC == nullptr || !bStarted)
	{
		return;
	}
	if (Panel.IsValid())
	{
		Panel.Reset();
		PC->PlaySound(EBSMenuSound::Back);
		PC->CloseScreen();
		return;
	}
	if (PC->IsBusy() || Overlay->bDown)
	{
		return;
	}
	TArray<FBSPracticeBoss> List;
	for (const FString& Id : BSPractice::BossOrder())
	{
		List.Add(FBSPracticeBoss{Id, BSMatchPlay::BossLabel(Id)});
	}
	Panel = MakeShared<FBSPracticePanel>(PC->GetCatalog(), List, Cheats);
	Panel->Level = GetHeroLevel();
	Panel->Dps = Meter.GetDps();
	PC->ShowScreen(Panel, EBSTrainingHold::Hero);
}

void ABSPracticeStage::OnHotkey(int32 Index)
{
	const TArray<FString> Order = BSPractice::BossOrder();
	if (bStarted && Order.IsValidIndex(Index))
	{
		Summon(Order[Index]);
	}
}

void ABSPracticeStage::OnScreenEvent(const FBSMenuEvent& Event)
{
	ABSTrainingController* PC = Player.Get();
	if (PC == nullptr || !Panel.IsValid())
	{
		return;
	}
	if (Event.Id == TEXT("summon"))
	{
		Summon(Event.Arg);
	}
	else if (Event.Id == TEXT("foe"))
	{
		SummonFoe(Event.Arg);
	}
	else if (Event.Id == TEXT("clear"))
	{
		Dismiss();
		Panel->SetNotice(BS_TR("Terrain vidé"));
	}
	else if (Event.Id == TEXT("cheats"))
	{
		Cheats = Panel->GetCheats();
		ApplyCheats();
	}
	else if (Event.Id == TEXT("level"))
	{
		// Le panneau laisse la place : les cartes de niveau prennent la souris et figent le combat
		Panel.Reset();
		PC->CloseScreen();
		LevelUp();
	}
	else if (Event.Id == TEXT("close"))
	{
		Panel.Reset();
		PC->CloseScreen();
	}
}

void ABSPracticeStage::ReadThreats()
{
	TArray<FBSTrainingThreat>& Out = Overlay->Danger.Threats;
	Out.Reset();
	const ABSTrainingController* PC = Player.Get();
	if (PC == nullptr || PC->PlayerCameraManager == nullptr || Overlay->bDown)
	{
		return;
	}
	const APlayerCameraManager* Camera = PC->PlayerCameraManager;
	const float TanHalf = FMath::Tan(FMath::DegreesToRadians(Camera->GetFOVAngle() * 0.5f));
	int32 ViewW = 0;
	int32 ViewH = 0;
	PC->GetViewportSize(ViewW, ViewH);
	const float Aspect = ViewH > 0 ? static_cast<float>(ViewW) / static_cast<float>(ViewH) : 16.f / 9.f;
	const FVector Here = HeroFeet();
	TArray<FBSMatchThreat> Found;
	TArray<FVector2D> Shooters; // directions des tirs qui se préparent
	const auto Look = [&](const FVector& At, FBSMatchThreat::EKind Kind, bool bRanged = false)
	{
		FBSMatchThreat T;
		T.Kind = Kind;
		T.DistM = static_cast<float>(FVector::Dist(Here, At)) * 0.01f;
		T.Way = BSMatchPlay::EdgeWay(Camera->GetCameraRotation().UnrotateVector(At - Camera->GetCameraLocation()), TanHalf, Aspect, 0.95f);
		if (T.DistM <= BSMatchPlay::ThreatFarM && T.Way.SizeSquared() > 0.5)
		{
			Found.Add(T);
			if (bRanged) { Shooters.Add(FVector2D(T.Way.X, T.Way.Y)); }
		}
	};
	if (const ABSBossBase* Body = Boss.Get(); Body != nullptr && !Body->IsDead()) { Look(Body->GetActorLocation(), FBSMatchThreat::EKind::Boss); }
	for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
	{
		const bool bWinding = It->IsWindingUp();
		if (!It->IsDead()) { Look(It->GetActorLocation(), bWinding ? FBSMatchThreat::EKind::Windup : FBSMatchThreat::EKind::Foe, bWinding && It->IsA<ABSTireur>()); }
	}
	for (TActorIterator<ABSEnemyProjectile> It(GetWorld()); It; ++It)
	{
		const FVector At = It->GetActorLocation();
		if (!It->IsReflected() && FVector::DotProduct(It->GetDirection(), Here - At) > 0.0) { Look(At, FBSMatchThreat::EKind::Shot); }
	}
	BSMatchPlay::PickThreats(Found, BSPracticeStageDetail::MaxThreats);
	for (const FBSMatchThreat& T : Found)
	{
		FBSTrainingThreat Seen;
		Seen.Kind = static_cast<FBSTrainingThreat::EKind>(T.Kind);
		Seen.Way = FBSMenuPoint{static_cast<float>(T.Way.X), static_cast<float>(T.Way.Y)};
		Seen.DistM = T.DistM;
		Seen.bRanged = T.Kind == FBSMatchThreat::EKind::Windup && Shooters.ContainsByPredicate([&T](const FVector2D& Way) { return FVector2D::Distance(Way, FVector2D(T.Way.X, T.Way.Y)) < 0.001; });
		Out.Add(Seen);
	}
}
static_assert(static_cast<uint8>(FBSTrainingThreat::EKind::Foe) == static_cast<uint8>(FBSMatchThreat::EKind::Foe), "FBSTrainingThreat::EKind doit suivre FBSMatchThreat::EKind");

void ABSPracticeStage::ReadScreen(float Dt)
{
	ReadHero(*Overlay);
	if (UBSMatchHeroRig* Rig = HeroRig()) { Dealt += Rig->TakeDamageDealt(); }
	Meter.Tick(Dt, Dealt);
	const ABSTrainingController* PC = Player.Get();
	if (Panel.IsValid() && (PC == nullptr || !PC->IsScreenOpen())) { Panel.Reset(); }
	Overlay->Dps = Meter.GetDps();
	Overlay->bPanel = Panel.IsValid();
	Overlay->bShield = Cheats.bInvincible;
	const ABSBossBase* Body = Boss.Get();
	const bool bUp = Body != nullptr && !Body->IsDead();
	Overlay->Boss = bUp ? BSMatchPlay::BossLabel(BossId) : FString();
	Overlay->BossRatio = bUp ? Body->GetHealth() / FMath::Max(Body->GetMaxHealth(), 1.f) : 0.f;
	Overlay->BossPhase = bUp ? Body->GetBossPhase() : 1;
	if (Panel.IsValid())
	{
		Panel->Dps = Overlay->Dps;
		Panel->Level = Overlay->Hero.Level;
	}
}

void ABSPracticeStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (SlowUntil >= 0.0 && GetWorld()->GetRealTimeSeconds() >= SlowUntil) { EndSlow(); }
	// Vitesse choisie dans les options : le tutoriel et l'entraînement se jouent toujours seul
	if (const float Wanted = BSComfort::Pace(UBSSettingsSubsystem::Current().GameSpeed, true); SlowUntil < 0.0 && !FMath::IsNearlyEqual(Wanted, Pace))
	{
		Pace = Wanted;
		UGameplayStatics::SetGlobalTimeDilation(this, Pace);
	}
	if (!Overlay.IsValid() || (!bStarted && !TryStart()))
	{
		return;
	}
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	PlayedS += Dt;
	StatWait -= Dt;
	if (StatWait <= 0.f)
	{
		StatWait = BSPracticeStageDetail::StatEveryS;
		SyncStats();
	}
	if (Cheats.bInvincible) { RefillUltimate(Dt); }
	WatchDown(Dt);
	WatchBoss();
	WatchArrival(Dt);
	WatchFall(Dt);
	WatchAdds(Dt);
	SinkCorpse(Dt);
	Publish();
	ReadThreats();
	ReadScreen(Dt);
}

// --- Mode de jeu ---------------------------------------------------------------------------------------------------

ABSPracticeGameMode::ABSPracticeGameMode()
{
	DefaultPawnClass = ABSTrainingSevere::StaticClass();
	PlayerControllerClass = ABSTrainingController::StaticClass();
	// Il porte l'écran des cartes de niveau ; son HUD de partie ne dessine rien sans directeur
	HUDClass = ABSMatchHud::StaticClass();
}

FString ABSPracticeGameMode::ReadChoice(const FString& Options, const TCHAR* Key)
{
	FString Value = UGameplayStatics::ParseOption(Options, Key);
	if (Value.IsEmpty()) { FParse::Value(FCommandLine::Get(), *(FString(Key) + TEXT("=")), Value); }
	return Value;
}

void ABSPracticeGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	const FString Wanted = ReadChoice(Options, TEXT("BSHero"));
	const FString Known = BSMatchPlay::HeroIdOf(Wanted);
	if (!Known.IsEmpty()) { HeroId = Known; }
	else if (!Wanted.IsEmpty()) { UE_LOG(LogBestSlayer, Warning, TEXT("Entraînement : héros « %s » inconnu, Sévère à la place"), *Wanted); }
	FirstBoss = BSMatchPlay::BossIdOf(ReadChoice(Options, TEXT("BSBoss")));
	WantedArena = ReadChoice(Options, TEXT("BSMap"));
	// Les menus ouvrent l'accueil dès qu'une partie publie son moment, et ils décident au lancement du monde : pas ici
	IConsoleVariable* Auto = IConsoleManager::Get().FindConsoleVariable(TEXT("bs.Menu.Auto"));
	if (Auto != nullptr && Auto->GetInt() != 0)
	{
		MenuAuto = Auto->GetInt();
		Auto->Set(0, ECVF_SetByCode);
	}
}

UClass* ABSPracticeGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	UClass* Class = BSTrainingHeroes::ClassFor(HeroId);
	return Class != nullptr ? Class : Super::GetDefaultPawnClassForController_Implementation(InController);
}

void ABSPracticeGameMode::StartPlay()
{
	if (IConsoleVariable* Auto = MenuAuto >= 0 ? IConsoleManager::Get().FindConsoleVariable(TEXT("bs.Menu.Auto")) : nullptr)
	{
		Auto->Set(MenuAuto, ECVF_SetByCode); // les autres cartes retrouvent leur accueil
		MenuAuto = -1;
	}
	Super::StartPlay();
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}
	if (!BSPractice::Available(UE_BUILD_SHIPPING != 0))
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Entraînement : absent de la version publiée"));
		UBSMenuSubsystem::WantHome();
		UGameplayStatics::OpenLevel(World, FName(*UGameplayStatics::GetCurrentLevelName(World, true)), true, BSMenuTravel::WaitingOptions());
		return;
	}
	Arena = BSArenaStage::FindOrSpawn(*World, WantedArena);
	ABSTrainingController* PC = Cast<ABSTrainingController>(World->GetFirstPlayerController());
	ACharacter* Body = PC != nullptr ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	if (Body == nullptr)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Entraînement : pas de héros, rien n'est posé"));
		return;
	}
	if (Arena.IsValid())
	{
		// Le héros naît avant l'arène, au départ de la carte ouverte : il rejoint celui de l'arène en place
		const FRotator Look(0.f, Arena.HeroStart.Rotator().Yaw, 0.f);
		const double Half = Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		Body->SetActorLocationAndRotation(Arena.HeroStart.GetLocation() + FVector(0.0, 0.0, Half + 2.0), Look, false, nullptr, ETeleportType::TeleportPhysics);
		const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Body);
		PC->SetControlRotation(FRotator(Rig != nullptr ? Rig->GetStartPitchDeg() : 0.f, Look.Yaw, 0.f));
	}
	BSArenaStage::SpawnCharacterFill(*World, Arena);
	World->SpawnActor<ABSCombatFx>(ABSCombatFx::StaticClass(), FTransform::Identity);
	World->SpawnActor<ABSMatchFx>(ABSMatchFx::StaticClass(), FTransform::Identity);
	const IConsoleVariable* Vfx = IConsoleManager::Get().FindConsoleVariable(TEXT("bs.Vfx.World"));
	if (Vfx == nullptr || Vfx->GetInt() != 0)
	{
		ABSVfxWorld::Ensure(*World);
	}
	ABSPracticeStage* Floor = World->SpawnActor<ABSPracticeStage>(ABSPracticeStage::StaticClass(), FTransform(Arena.Center));
	if (Floor == nullptr)
	{
		return;
	}
	Floor->SetArena(Arena, BSArenaStage::FindOrSpawnBossDoor(*World, Arena));
	if (!Floor->Begin(*PC))
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Entraînement : données illisibles, voir les erreurs au-dessus"));
		Floor->Destroy();
		UBSMenuSubsystem::WantHome();
		UGameplayStatics::OpenLevel(World, FName(*UGameplayStatics::GetCurrentLevelName(World, true)), true, BSMenuTravel::WaitingOptions());
		return;
	}
	if (!FirstBoss.IsEmpty())
	{
		Floor->Summon(FirstBoss);
	}
}
