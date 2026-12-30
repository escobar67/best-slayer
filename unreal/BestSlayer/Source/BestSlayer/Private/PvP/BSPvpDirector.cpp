#include "PvP/BSPvpDirector.h"

#include "Arena/BSArenaLayout.h"
#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Combat/BSCombatMath.h"
#include "Combat/BSEnemyHit.h"
#include "Combat/BSHittable.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Kismet/GameplayStatics.h"
#include "Hero/Control/BSHeroControlSeat.h"
#include "Hero/Control/BSHeroEntranceComponent.h"
#include "Hero/Control/BSHeroViewComponent.h"
#include "Match/BSMatchAura.h"
#include "Match/BSMatchBody.h"
#include "Match/BSMatchBosses.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchMarker.h"
#include "Match/BSMatchPlay.h"
#include "Misc/Paths.h"
#include "Presentation/BSBossStage.h"
#include "Progression/BSGroundPickup.h"
#include "Progression/BSProgressionSubsystem.h"
#include "PvP/BSHeroRoster.h"
#include "PvP/BSPvpArenaActor.h"
#include "PvP/BSPvpEffects.h"
#include "PvP/BSPvpEnd.h"
#include "PvP/BSPvpFanalActor.h"
#include "PvP/BSPvpFighterEcho.h"
#include "PvP/BSPvpGiftActor.h"
#include "PvP/BSPvpHeroes.h"
#include "PvP/BSPvpJsonNumbers.h"
#include "PvP/BSPvpOwnDesk.h"
#include "PvP/BSPvpTeamOutline.h"
#include "PvP/BSPvpWitness.h"
#include "Vfx/BSVfxRecipes.h"
#include "Vfx/BSVfxTypes.h"
#include "Vfx/BSVfxWorld.h"
#include "UI/Menus/BSMenuTransit.h"
#include "Waves/BSMatchFeed.h"
#include "Waves/BSWaveSchedule.h"
#include "Waves/BSWaveWorld.h"

namespace BSPvpDirectorImpl
{
	constexpr double StepS = 1.0 / 60.0;
	constexpr double MaxFrameS = 0.25;
	/** Héros jamais prêts : la partie renonce au lieu d'attendre sans fin. */
	constexpr float SeatPatienceS = 8.f;
	constexpr float KoShake = 0.35f;
	/** Transformation du joueur : même secousse qu'en solo (BSMatchDirectorBuild.cpp > MatchGainShake). */
	constexpr float FormShake = 0.5f;
	/** Coup de forge dans la main du joueur : arme, puis mutation ou enchantement. */
	constexpr float ForgedRumble = 0.18f;
	constexpr float ForgedGreatRumble = 0.35f;
	FLinearColor ForgedColor() { return BSVfxMath::HexToLinear(TEXT("#9EC6CE"), FLinearColor(0.35f, 0.56f, 0.62f)); }
	/** Lumière de la fosse (centre_boss.gd > _light) : hauteur, portée (cm), montée et descente (s). */
	constexpr float SpotHeight = 1800.f;
	constexpr float SpotRange = 2600.f;
	constexpr float SpotInS = 1.2f;
	constexpr float SpotOutS = 2.f;
	/** Le boss commun s'enfonce de tant en se retirant (cm). */
	constexpr float SinkCm = 600.f;
	/** Corps tombé hors de l'arène (cm sous le sol). */
	constexpr double LostBelowCm = 800.0;
	/** Souffle du cadeau, au-dessus du sol (cm). */
	constexpr double BlastUpCm = 40.0;
	const TCHAR* const HeavySource = TEXT("pvp_curse_heavy");

	FBSPvpJsonNumbers Read(const TCHAR* File, TArray<FString>& Errors)
	{
		return FBSPvpJsonNumbers::FromFile(FPaths::Combine(UBSGameDataSubsystem::ResolveDataDirectory(), File), Errors);
	}

	float HalfHeight(const ACharacter& Body) { return Body.GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); }
	FVector FeetOf(const ACharacter& Body) { return Body.GetActorLocation() - FVector(0.f, 0.f, HalfHeight(Body)); }
}

ABSPvpDirector::ABSPvpDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	Center = CreateDefaultSubobject<USceneComponent>(TEXT("Centre"));
	SetRootComponent(Center);
	PitSpot = CreateDefaultSubobject<USpotLightComponent>(TEXT("LumiereFosse"));
	PitSpot->SetupAttachment(Center);
	PitSpot->SetMobility(EComponentMobility::Movable);
	PitSpot->SetRelativeLocationAndRotation(FVector(0.f, 0.f, BSPvpDirectorImpl::SpotHeight), FRotator(-90.f, 0.f, 0.f));
	PitSpot->SetIntensityUnits(ELightUnits::Candelas);
	PitSpot->SetIntensity(0.f);
	PitSpot->SetAttenuationRadius(BSPvpDirectorImpl::SpotRange);
	PitSpot->SetVisibility(false);
	Outline = CreateDefaultSubobject<UBSPvpTeamOutline>(TEXT("ContourEquipe"));
}

ABSPvpDirector::~ABSPvpDirector() = default;

const FBSPvpFighter* ABSPvpDirector::FindFighter(int32 Slot) const
{
	return Fighters.FindByPredicate([Slot](const FBSPvpFighter& F) { return F.Slot == Slot; });
}

FBSPvpFighter* ABSPvpDirector::Fighter(int32 Slot)
{
	return Fighters.FindByPredicate([Slot](const FBSPvpFighter& F) { return F.Slot == Slot; });
}

const FBSPvpMonster* ABSPvpDirector::MonsterOf(const ABSEnemyBase& Enemy) const
{
	const FBody* Found = Bodies.FindByPredicate([&Enemy](const FBody& B) { return B.Enemy.Get() == &Enemy; });
	return Found && Match ? Match->FindMonster(Found->Id) : nullptr;
}

TArray<FBSPvpEvent> ABSPvpDirector::TakeHudEvents()
{
	TArray<FBSPvpEvent> Out = MoveTemp(HudEvents);
	HudEvents.Reset();
	return Out;
}

IBSPvpDesk& ABSPvpDirector::Desk()
{
	if (!Counter.IsValid()) { Counter = MakeUnique<FBSPvpOwnDesk>(*GetWorld(), Smiths, LocalSlot); }
	return *Counter;
}

FVector ABSPvpDirector::FloorAt(const FVector2D& Point) const
{
	FVector Feet;
	return Ground.IsValid() && Ground->FindFloor(Point, Feet) ? Feet : BSWaveWorld::ToWorld(Point, GetActorLocation());
}

FVector2D ABSPvpDirector::GroundOf(const AActor& Body) const
{
	return BSWaveWorld::ToArena(Body.GetActorLocation(), GetActorLocation());
}

FLinearColor ABSPvpDirector::TeamColor(EBSPvpTeam Team) const
{
	return ABSPvpEffects::Tint(Team == LocalTeam() ? Setup.Match.AllyColor : Setup.Match.EnemyColor);
}

void ABSPvpDirector::Sound(const TCHAR* EventId) const
{
	if (UBSAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBSAudioSubsystem>()) { Audio->PlayEvent(EventId, FVector::ZeroVector, false); }
}

void ABSPvpDirector::SoundAt(const TCHAR* EventId, const FVector& At) const
{
	if (UBSAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBSAudioSubsystem>()) { Audio->PlayEvent(EventId, At); }
}

// --- Lancement ------------------------------------------------------------------------------------------------------

bool ABSPvpDirector::LoadRules()
{
	using namespace BSPvpDirectorImpl;
	TArray<FString> Errors;
	FBSPvpData Data;
	const FBSPvpJsonNumbers Pvp = Read(TEXT("pvp.json"), Errors);
	const FBSPvpJsonNumbers Waves = Read(TEXT("arena_waves.json"), Errors);
	const FBSPvpJsonNumbers Foes = Read(TEXT("enemies.json"), Errors);
	FBSWaveSelection Wanted;
	Wanted.Difficulty = TEXT("normal");
	Wanted.Map = TEXT("debordement");
	Wanted.Mode = TEXT("debordement");
	const bool bRead = BSPvpData::Load(UBSGameDataSubsystem::ResolveDataDirectory(), Data, Errors) && BSWaveWorld::LoadTables(Wanted, Tables);
	if (!bRead || Errors.Num() > 0 || !Arena.IsValid() || !Arena->HasPlan())
	{
		for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Error, TEXT("PvP : %s"), *Error); }
		Failure = Errors.Num() > 0 ? Errors[0] : FString(TEXT("données ou arène du Débordement illisibles"));
		return false;
	}
	Setup.Debordement = Data.Debordement;
	Setup.Economy = Data.Economy;
	Setup.Combat = Data.Combat;
	Setup.Match = BSPvpMatchConfig::Load(Pvp, Waves, Foes);
	Setup.Waves = Tables;
	Setup.Half = Data.Half;
	Setup.Seed = static_cast<uint64>(Seed);
	Setup.ClockOffsetS = ClockOffsetS;
	double Guard = 0.0;
	if (Waves.Number(TEXT("respawn_invulnerability"), Guard)) { RespawnGuardS = static_cast<float>(Guard); }
	CritRolls.Initialize(static_cast<int32>(Seed));
	PitSpot->SetLightColor(ABSPvpEffects::Tint(Setup.Match.CentreSpotColor), true);
	PitSpot->SetOuterConeAngle(Setup.Match.CentreSpotAngleDeg);
	PitSpot->SetInnerConeAngle(Setup.Match.CentreSpotAngleDeg * 0.5f);
	return true;
}

void ABSPvpDirector::BeginPlay()
{
	Super::BeginPlay();
	bRulesRead = LoadRules();
	if (!bRulesRead)
	{
		return;
	}
	Ground = MakeUnique<FBSWaveWorldGround>(GetWorld(), GetActorLocation(), Tables);
	Arena->SetViewer(LocalTeam());
	for (int32 I = 0; I < 2; ++I)
	{
		if (ABSPvpFanal* Tower = GetWorld()->SpawnActor<ABSPvpFanal>(ABSPvpFanal::StaticClass(), GetActorTransform()))
		{
			Tower->Raise(BSPvpTeams::At(I), Arena->GetPlan(), Setup.Match.FanalLook);
			Tower->SetState(1.f, 0.f);
			Tower->OnStruck.BindWeakLambda(this, [this](EBSPvpTeam Team, AActor* Attacker)
			{
				const UBSPvpHeroTag* Tag = UBSPvpHeroTag::Of(Attacker);
				return Match && Tag ? Match->HitFanal(Team, Tag->Slot) : 0.f;
			});
			Fanals[I] = Tower;
		}
	}
	SeatFighters();
}

void ABSPvpDirector::SeatFighters()
{
	using namespace BSPvpDirectorImpl;
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	int32 Count[2] = {0, 0};
	for (const FBSPvpSeat& Seat : Seats) { ++Count[BSPvpTeams::Index(BSPvpTeams::ForSlot(Seat.Slot))]; }
	int32 Rank[2] = {0, 0};
	for (const FBSPvpSeat& Seat : Seats)
	{
		FBSPvpFighter F;
		F.Slot = Seat.Slot;
		F.Team = BSPvpTeams::ForSlot(Seat.Slot);
		F.HeroId = Seat.HeroId;
		F.bBot = Seat.bBot;
		const int32 Side = BSPvpTeams::Index(F.Team);
		const TArray<FVector2D> Starts = BSDebordementRules::SpawnPoints(F.Team, Count[Side], Setup.Debordement);
		const FVector2D At = Starts.IsValidIndex(Rank[Side]) ? Starts[Rank[Side]] : FVector2D::ZeroVector;
		++Rank[Side];
		// Chacun regarde le mur du centre
		const float Yaw = BSArenaSpace::YawToUnreal(FMath::RadiansToDegrees(BSDebordementRules::FacingWallYaw(F.Team)));
		ACharacter* Hero = Seat.bLocal && Player ? Cast<ACharacter>(Player->GetPawn()) : nullptr;
		if (Hero)
		{
			Hero->SetActorLocationAndRotation(FloorAt(At) + FVector(0.f, 0.f, HalfHeight(*Hero) + 2.f), FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		}
		else if (UClass* Class = BSPvpHeroes::ClassFor(Seat.HeroId))
		{
			const float Half = CastChecked<ACharacter>(Class->GetDefaultObject())->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
			FActorSpawnParameters Params;
			Params.Owner = this;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Hero = GetWorld()->SpawnActor<ACharacter>(Class, FloorAt(At) + FVector(0.f, 0.f, Half + 2.f), FRotator(0.f, Yaw, 0.f), Params);
			if (Hero)
			{
				// Sans contrôleur : son mouvement doit tourner quand même
				Hero->GetCharacterMovement()->bRunPhysicsWithNoController = true;
				Hero->GetCharacterMovement()->SetDefaultMovementMode();
			}
		}
		if (!Hero)
		{
			UE_LOG(LogBestSlayer, Error, TEXT("PvP : héros « %s » (emplacement %d) impossible à poser"), *Seat.HeroId, Seat.Slot);
			continue;
		}
		if (UBSPvpHeroTag* Tag = UBSPvpHeroTag::Of(Hero))
		{
			Tag->Slot = F.Slot;
			Tag->Team = F.Team;
			Tag->bBot = F.bBot;
			F.Badge = Tag;
		}
		FBSFlatJson Sheet;
		TArray<FString> Errors;
		if (BSFlatJsonLoader::LoadDataFile(FString::Printf(TEXT("heroes/%s.json"), *F.HeroId), Sheet, Errors))
		{
			F.Kit.AttackRangeM = Sheet.NumberOr(TEXT("attack.range"), Setup.Match.Bots.DefaultRange);
			F.Kit.SkillRangeM = Sheet.NumberOr(TEXT("skill.range"), F.Kit.AttackRangeM);
		}
		// Regard, plans de caméra, arrivée, mort et relève
		BSHeroControl::Seat(*Hero);
		F.Body = Hero;
		F.Rig = UBSMatchHeroRig::Of(Hero);
		Arena->LetThrough(Hero->GetCapsuleComponent());
		Fighters.Add(MoveTemp(F));
	}
}

bool ABSPvpDirector::TryStart()
{
	for (FBSPvpFighter& F : Fighters)
	{
		if (!F.Rig.IsValid() && F.Body.IsValid()) { F.Rig = UBSMatchHeroRig::Of(F.Body.Get()); }
		if (!F.Rig.IsValid() || !F.Rig->IsReady())
		{
			return false;
		}
	}
	if (Fighters.Num() == 0)
	{
		return false;
	}
	for (int32 I = 0; I < 2; ++I)
	{
		Setup.bAutoSend[I] = !HasPlayer(I);
	}
	Match = MakeUnique<FBSPvpMatch>(Setup);
	Progress = GetWorld()->GetSubsystem<UBSProgressionSubsystem>();
	if (UBSProgressionSubsystem* P = Progress.Get())
	{
		P->LocalSlot = LocalSlot;
		P->SetOfferReserve(!bAutoLocal); // aucune pause en duel : le HUD du PvP montre la réserve dans sa bande de cartes
		P->bAutoPick = bAutoLocal;
		P->bXpOnly = true; // l'or et les matériaux vont à l'équipe qui défend cette moitié (PayLoot, DECISIONS V-62)
		if (!P->BeginRun(Seed, TEXT("debordement")))
		{
			UE_LOG(LogBestSlayer, Error, TEXT("PvP : progression non lancée, ni XP ni cartes"));
		}
		P->OnItemTaken.AddWeakLambda(this, [this](int32 Slot, const FBSItemDef& Item)
		{
			FBSPvpFighter* F = Fighter(Slot);
			const FBSHeroStats* Stats = F && Progress.IsValid() ? Progress->StatsOf(Slot) : nullptr;
			if (F && F->Rig.IsValid())
			{
				if (Stats) { F->Rig->SyncStats(*Stats); }
				if (!DuelItems.Take(Slot, Item)) { F->Rig->TakeItem(Item); }
			}
		});
	}
	if (FBSRunProgression* Run = Progress.IsValid() ? Progress->GetRun() : nullptr)
	{
		int32 Count[2] = {0, 0};
		for (const FBSPvpFighter& F : Fighters) { ++Count[BSPvpTeams::Index(F.Team)]; }
		Run->ShareLootBy(FMath::Max(Count[0], Count[1]));
	}
	if (Progress.IsValid() && Progress->GetData().Duel.bOn)
	{
		TArray<FString> Errors;
		const FBSPvpJsonNumbers Json = BSPvpDirectorImpl::Read(TEXT("pvp_items.json"), Errors);
		if (Json.IsValid()) { DuelItems.Open(FBSPvpItemsConfig::Load(Json)); }
	}
	Smiths.OnForm = [Weak = TWeakObjectPtr<ABSPvpDirector>(this)](int32 Who, const FBSTransformationDef& Form)
	{
		if (Weak.IsValid()) { Weak->TakeForm(Who, Form); }
	};
	Smiths.OnForged = [Weak = TWeakObjectPtr<ABSPvpDirector>(this)](int32 Who, bool bGreat)
	{
		if (Weak.IsValid()) { Weak->ShowForged(Who, bGreat); }
	};
	Smiths.Open(*GetWorld(), LocalSlot);
	for (FBSPvpFighter& F : Fighters) { WireFighter(F); }
	Outline->Prepare(TeamColor(LocalTeam()));
	for (const FBSPvpFighter& F : Fighters)
	{
		if (F.Slot != LocalSlot && F.Body.IsValid()) { Outline->Follow(*F.Body, F.Team == LocalTeam()); }
	}
	// Un seul héros est celui du joueur : ses sons, sa vie dans la musique. Les autres s'entendent depuis leur place
	const FBSPvpFighter* Mine = Local();
	UBSAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBSAudioSubsystem>();
	if (Audio && Mine && Mine->Body.IsValid()) { Audio->FollowHero(Mine->Body.Get()); }
	if (UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>())
	{
		// Le boss commun se lève dans la fosse, pas à la porte de la forge ; seuls ceux qui y sont ont la caméra prise
		Stage->bUseDoor = false;
		Stage->FocusWithinCm = Setup.Debordement.PitRadius * 100.f;
	}
	TWeakObjectPtr<ABSPvpDirector> Weak(this);
	BSHeroRoster::Set(*GetWorld(), [Weak](const AActor& Seeker, TArray<APawn*>& Out)
	{
		const ABSPvpDirector* Me = Weak.Get();
		if (!Me) { return; }
		// Un monstre ne voit que les héros de sa moitié, fosse exclue ; le boss commun les voit tous
		const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(&Seeker);
		const FBSPvpMonster* M = Enemy ? Me->MonsterOf(*Enemy) : nullptr;
		for (const FBSPvpFighter& F : Me->Fighters)
		{
			ACharacter* Body = F.Body.Get();
			if (!Body || F.bDown) { continue; }
			if (!M || BSDebordementRules::Sees(M->Zone, Me->GroundOf(*Body), Me->Setup.Debordement)) { Out.Add(Body); }
		}
	});
	UE_LOG(LogBestSlayer, Log, TEXT("PvP : Débordement lancé, %d combattants, graine %lld"), Fighters.Num(), Seed);
	return true;
}

void ABSPvpDirector::WireFighter(FBSPvpFighter& F)
{
	const int32 Slot = F.Slot;
	if (UBSPvpHeroTag* Tag = F.Badge.Get())
	{
		Tag->Rules = Setup.Combat;
		Tag->OnDuel.BindWeakLambda(this, [this](int32 Victim, const FBSPvpDuelHit& Hit)
		{
			if (!Match || bEnded) { return FBSPvpDuelOutcome(); }
			FBSPvpDuelHit Weighed = Hit;
			if (Hit.bSeenOpen || Match->Breach().bOpen) { Weighed.PveDamage *= DuelItems.DuelFactor(Hit.AttackerSlot, Victim); }
			const FBSPvpDuelOutcome Out = Match->HitHero(Victim, Weighed);
			if (Out.Damage > 0.f) { DuelItems.NoteDuel(Hit.AttackerSlot, Victim); }
			FBSPvpFighter* Hurt = Out.Damage > 0.f ? Fighter(Victim) : nullptr;
			if (Hurt) { Hurt->Pilot.NoteHit(FBSPvpMatch::HeroIdBase + Hit.AttackerSlot); }
			return Out;
		});
		Tag->Weigh = [Weak = TWeakObjectPtr<ABSPvpDirector>(this)](const FBSHitPacket& Packet, int32 AttackerSlot, bool bUltimate, bool bEmpowered)
		{
			return Weak.IsValid() ? Weak->WeighDuel(Packet, AttackerSlot, bUltimate, bEmpowered) : 0.f;
		};
	}
	if (UBSPvpHeroTag* Tag = F.Badge.Get())
	{
		Tag->ItemHealth = [Weak = Progress, Slot]
		{
			const FBSHeroStats* Sheet = Weak.IsValid() ? Weak->StatsOf(Slot) : nullptr;
			return Sheet ? BSPvpDuel::ItemHealth(*Sheet) : 0.f;
		};
	}
	UBSMatchHeroRig* Rig = F.Rig.Get();
	Rig->OnHit.AddWeakLambda(this, [this, Slot](const FBSMatchHit& Hit) { NoteHit(Slot, Hit); });
	UBSProgressionSubsystem* P = Progress.Get();
	if (P && P->IsRunning() && P->RegisterHero(Slot, F.Body.Get(), F.HeroId))
	{
		if (const FBSHeroStats* Stats = P->StatsOf(Slot)) { Rig->SyncStats(*Stats); }
	}
	DuelItems.Wire(F);
	Smiths.Seat(Slot, F.HeroId, *Rig, F.bBot || (bAutoLocal && Slot == LocalSlot));
	Rig->OnStruck.AddWeakLambda(this, [this, Slot](const FVector&) { Smiths.NoteHurt(Slot); });
	if (UBSHeroEntranceComponent* Show = F.Body->FindComponentByClass<UBSHeroEntranceComponent>()) { Show->BeginEntrance(); }
	if (Slot == LocalSlot) { UBSAudioSubsystem::Cue(this, TEXT("hero.arrival"), F.Body->GetActorLocation(), F.HeroId); }
	else
	{
		ABSVfxWorld::Accompany(*GetWorld(), *F.Body);
		UBSPvpFighterEcho::Attach(*F.Body, *Rig);
	}
}

void ABSPvpDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	BSHeroRoster::Clear(*GetWorld());
	DuelItems.Close();
	Smiths.Close();
	if (UBSProgressionSubsystem* P = Progress.Get())
	{
		P->OnItemTaken.RemoveAll(this);
		P->EndRun();
		P->SetOfferReserve(false);
		P->bAutoPick = false;
	}
	if (SlowUntil >= 0.0) { UGameplayStatics::SetGlobalTimeDilation(this, 1.f); }
	Super::EndPlay(EndPlayReason);
}

// --- Pas de partie --------------------------------------------------------------------------------------------------

void ABSPvpDirector::Tick(float DeltaSeconds)
{
	using namespace BSPvpDirectorImpl;
	Super::Tick(DeltaSeconds);
	if (SlowUntil >= 0.0 && GetWorld()->GetRealTimeSeconds() >= SlowUntil)
	{
		SlowUntil = -1.0;
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	}
	if (!bRulesRead || !Failure.IsEmpty())
	{
		return;
	}
	if (!Match && UBSMenuTransit::IsHiding(GetWorld()))
	{
		return; // le voile cache la cour : la partie attend qu'on la voie
	}
	if (!Match && !TryStart())
	{
		Waited += DeltaSeconds;
		if (Waited > SeatPatienceS)
		{
			Failure = TEXT("les héros ne sont pas prêts");
			UE_LOG(LogBestSlayer, Error, TEXT("PvP : %s"), *Failure);
		}
		return;
	}
	if (bHold || bHeld)
	{
		for (const FBSPvpFighter& F : Fighters)
		{
			if (F.Rig.IsValid() && !F.bDown) { F.Rig->SetInputLocked(bHold); }
		}
		bHeld = bHold;
		if (bHold) { return; }
	}
	Backlog = FMath::Min(Backlog + static_cast<double>(DeltaSeconds), MaxFrameS);
	while (Backlog >= StepS)
	{
		Backlog -= StepS;
		Step(static_cast<float>(StepS));
	}
	Fade.Follow(*GetWorld(), static_cast<double>(Match->Clock()));
	for (int32 I = 0; I < 2; ++I)
	{
		const EBSPvpTeam Team = BSPvpTeams::At(I);
		if (ABSPvpFanal* Tower = Fanals[I].Get())
		{
			Tower->SetState(Match->FanalRatio(Team), Match->Pressure(Team));
			Tower->SetOpen(Match->Breach().bOpen && !bEnded);
		}
	}
	for (const TWeakObjectPtr<ABSPvpGift>& Weak : Gifts)
	{
		ABSPvpGift* Box = Weak.Get();
		const int32 Id = Box ? Box->GetGiftId() : 0;
		if (const FBSPvpGift* G = Box ? Match->Gifts().FindByPredicate([Id](const FBSPvpGift& X) { return X.Id == Id; }) : nullptr)
		{
			Box->SetFuse(Match->FuseRatio(*G));
		}
	}
	SpotNow = FMath::FInterpConstantTo(SpotNow, bSpotOn ? 1.f : 0.f, DeltaSeconds, 1.f / (bSpotOn ? SpotInS : SpotOutS));
	PitSpot->SetVisibility(SpotNow > 0.f);
	PitSpot->SetIntensity(SpotNow * Setup.Match.CentreSpotEnergy * ABSPvpEffects::CandelasPerEnergy());
	SinkBoss(DeltaSeconds);
	for (const FBSPvpFighter& F : Fighters)
	{
		if (F.Body.IsValid()) { Outline->SetDown(*F.Body, F.bDown); }
	}
	StepItemAuras(DeltaSeconds);
	Outline->Step(DeltaSeconds, bFogged);
	Publish();
}

void ABSPvpDirector::Step(float Dt)
{
	if (bEnded)
	{
		return;
	}
	ReadMonsters();
	ReadBoss();
	WatchDeaths();
	ReadHeroes();
	TouchGifts();
	const TArray<FVector2D> Hazards = BSWaveWorld::CollectHazards(GetWorld(), GetActorLocation());
	for (const FBSWaveTracked& Back : Match->RecoverEscaped(Dt, *Ground, Hazards))
	{
		const FBody* Lost = Bodies.FindByPredicate([&Back](const FBody& B) { return B.Id == Back.Id; });
		if (ABSEnemyBase* Enemy = Lost ? Lost->Enemy.Get() : nullptr)
		{
			UE_LOG(LogBestSlayer, Warning, TEXT("PvP : %s sorti de la cour, ramené en (%.1f, %.1f)"), *Enemy->GetName(), Back.At.X, Back.At.Y);
			BSWaveWorld::Bring(Enemy, Back.At, GetActorLocation(), *Ground);
		}
	}
	Match->Step(Dt, *Ground, Hazards);
	PlayAll(Match->TakeEvents());
	if (bEnded)
	{
		return;
	}
	for (FBSPvpFighter& F : Fighters)
	{
		if (F.bDown && Match->Clock() >= F.BackAt) { Revive(F); }
	}
	SyncDuels();
	PlayAll(DuelItems.Step(Match->GetTick()));
	TickForge(Dt);
	DriveBots();
	if (++Steps % 30 == 0) { PickBotCards(); }
}

void ABSPvpDirector::PlayAll(const TArray<FBSPvpEvent>& Events)
{
	for (const FBSPvpEvent& E : Events)
	{
		Play(E);
		HudEvents.Add(E);
		if (Witness) { Witness->PvpPlayed(E); }
	}
}

bool ABSPvpDirector::HasPlayer(int32 Team) const
{
	return Fighters.ContainsByPredicate([this, Team](const FBSPvpFighter& F)
	{
		return BSPvpTeams::Index(F.Team) == Team && !F.bBot && !(bAutoLocal && F.Slot == LocalSlot);
	});
}

void ABSPvpDirector::SetRelief(int32 Slot, bool bOn)
{
	FBSPvpFighter* F = Fighter(Slot);
	if (!F || F->bBot || F->bRelief == bOn) { return; }
	F->bRelief = bOn;
	F->Pilot = FBSPvpBotPilot();
	if (UBSMatchHeroRig* Rig = F->Rig.Get(); Rig && !bEnded)
	{
		// Le dernier geste de celui qui rend la main ne reste pas tenu
		Rig->SetMove(FVector::ZeroVector);
		Rig->SetAttackHeld(false);
	}
}

void ABSPvpDirector::SetBot(int32 Slot)
{
	FBSPvpFighter* F = Fighter(Slot);
	if (!F || F->bBot || Slot == LocalSlot) { return; }
	SetRelief(Slot, true);
	F->bRelief = false;
	F->bBot = true;
	if (F->Badge.IsValid()) { F->Badge->bBot = true; }
	Smiths.SetAuto(Slot);
	if (Match) { Match->SetAutoSend(F->Team, !HasPlayer(BSPvpTeams::Index(F->Team))); }
}

void ABSPvpDirector::ReadHeroes()
{
	const FBSRunProgression* Run = Progress.IsValid() ? Progress->GetRun() : nullptr;
	TArray<FBSPvpHero> Party;
	for (FBSPvpFighter& F : Fighters)
	{
		const ACharacter* Body = F.Body.Get();
		const UBSMatchHeroRig* Rig = F.Rig.Get();
		if (!Body || !Rig) { continue; }
		const FBSPlayerProgress* Sheet = Run ? Run->Player(F.Slot) : nullptr;
		FBSPvpHero H;
		H.Slot = F.Slot;
		H.Team = F.Team;
		H.At = GroundOf(*Body);
		H.bAlive = !F.bDown && !Rig->IsDead();
		H.bBot = F.IsDriven();
		H.Level = Sheet ? static_cast<float>(Sheet->Level) : 1.f;
		H.Health = Rig->GetHealth();
		H.MaxHealth = Rig->GetMaxHealth();
		H.RadiusM = Body->GetCapsuleComponent()->GetScaledCapsuleRadius() / 100.f;
		Party.Add(H);
	}
	Match->SetHeroes(Party);
}

void ABSPvpDirector::ReadMonsters()
{
	for (int32 I = Bodies.Num() - 1; I >= 0; --I)
	{
		ABSEnemyBase* Enemy = Bodies[I].Enemy.Get();
		if (!Enemy || Enemy->IsDead())
		{
			// Sorti sans prévenir : sa place est rendue (sans effet s'il a déjà été compté mort)
			Match->OnMonsterGone(Bodies[I].Id);
			Bodies.RemoveAt(I);
			continue;
		}
		if (Enemy->GetActorLocation().Z < GetActorLocation().Z - BSPvpDirectorImpl::LostBelowCm)
		{
			const FBSPvpMonster* M = Match->FindMonster(Bodies[I].Id);
			BSWaveWorld::Bring(Enemy, FVector2D(BSDebordementRules::Side(M ? M->Zone : EBSPvpTeam::Rouge) * Setup.Half * 0.5f, 0.f), GetActorLocation(), *Ground);
		}
		Match->MoveMonster(Bodies[I].Id, GroundOf(*Enemy), Enemy->GetCapsuleComponent()->GetScaledCapsuleRadius() / 100.f);
	}
}

void ABSPvpDirector::ReadBoss()
{
	// Les coups d'abord : le dernier compte dans le partage de la récompense
	for (FBSPvpFighter& F : Fighters)
	{
		if (F.BossDealt > 0.f && Match->IsBossAlive()) { Match->OnBossDamaged(F.Team, F.BossDealt); }
		F.BossDealt = 0.f;
	}
	if (const ABSBossBase* B = Boss.Get(); B && !B->IsDead()) { Match->SetBossHealth(B->GetHealth()); }
	if (bBossFell)
	{
		bBossFell = false;
		Match->OnBossKilled();
	}
}

void ABSPvpDirector::NoteHit(int32 Slot, const FBSMatchHit& Hit)
{
	DuelItems.NoteHit(Slot, Hit);
	FBSPvpFighter* F = Fighter(Slot);
	if (F && Hit.Damage > 0 && Hit.Target.IsValid() && Hit.Target.Get() == Boss.Get()) { F->BossDealt += static_cast<float>(Hit.Damage); }
}

void ABSPvpDirector::WatchDeaths()
{
	FBSRunProgression* Run = Progress.IsValid() ? Progress->GetRun() : nullptr;
	for (FBSPvpFighter& F : Fighters)
	{
		UBSMatchHeroRig* Rig = F.Rig.Get();
		if (!Rig || F.bDown)
		{
			continue;
		}
		if (F.Body.IsValid() && F.Body->GetActorLocation().Z < GetActorLocation().Z - BSPvpDirectorImpl::LostBelowCm)
		{
			ReturnHome(F, Match->RespawnPoint(F.Slot)); // passé sous le sol : ramené chez lui, sans pénalité
		}
		if (!Rig->IsDead())
		{
			continue;
		}
		F.bDown = true;
		if (F.Badge.IsValid()) { F.Badge->Fall(); }
		F.BackAt = Match->Clock() + Match->RespawnSeconds(F.Slot);
		Match->OnHeroKilled(F.Slot, F.Badge.IsValid() ? F.Badge->KilledBy() : 0);
		if (Run) { Run->SetAlive(F.Slot, false); }
	}
}

void ABSPvpDirector::TouchGifts()
{
	// OpenGift retire le cadeau de la liste : on lit une copie
	const TArray<FBSPvpGift> Laid = Match->Gifts();
	for (const FBSPvpGift& G : Laid)
	{
		for (const FBSPvpFighter& F : Fighters)
		{
			const ACharacter* Body = F.bDown || F.Team != G.Target ? nullptr : F.Body.Get();
			if (Body && FVector2D::Distance(GroundOf(*Body), G.At) <= static_cast<double>(Setup.Match.GiftOpenRadius) && Match->OpenGift(G.Id, F.Slot))
			{
				break;
			}
		}
	}
}

void ABSPvpDirector::SyncDuels()
{
	const bool bOpen = Match->Breach().bOpen;
	for (FBSPvpFighter& F : Fighters)
	{
		UBSPvpHeroTag* Tag = F.Badge.Get();
		if (!Tag || !F.Body.IsValid()) { continue; }
		Tag->bDuelOpen = bOpen && !F.bDown;
		Tag->Watch(Match->GetTick());
	}
}

float ABSPvpDirector::WeighDuel(const FBSHitPacket& Packet, int32 AttackerSlot, bool bUltimate, bool bEmpowered)
{
	const FBSHeroStats* Stats = Progress.IsValid() ? Progress->StatsOf(AttackerSlot) : nullptr;
	const FString Tag = Packet.TagName.IsNone() ? FString(BSHeroTags::Name(Packet.Tag)) : Packet.TagName.ToString();
	// « Acier résonant » : l'armure gagnée par Brèche compte aussi contre un héros
	const FBSPvpFighter* From = FindFighter(AttackerSlot);
	const UBSBrecheComponent* Breche = From && From->Body.IsValid() ? From->Body->FindComponentByClass<UBSBrecheComponent>() : nullptr;
	const float Armor = Breche ? Breche->GetKit().ArmorPowerBonus() : 0.f;
	const float Power = Stats ? BSPvpDuel::DamageStat(*Stats, Tag, bUltimate, Setup.Combat, bEmpowered, Armor) : Packet.DamageStat;
	const bool bCrit = Packet.bCrit && (!Stats || CritRolls.FRand() < BSPvpCombatRules::CritKeepChance(Stats->GetOr(TEXT("crit_chance"), 0.f), Setup.Combat));
	Packet.bCrit = bCrit; // un critique retiré ne s'affiche ni ne s'entend
	return BSCombatMath::ResolveDamageExact(Packet.BaseDamage, Power, bCrit, BSPvpDuel::CritDamage(Packet.CritDamage, Setup.Match), 0.f, 0.f, Packet.bPhysical);
}

// --- Bots -----------------------------------------------------------------------------------------------------------

void ABSPvpDirector::DriveBots()
{
	const ABSBossBase* Foe = Boss.Get();
	const FVector2D BossAt = Foe ? GroundOf(*Foe) : FVector2D::ZeroVector;
	FBSPvpSensed World = Match->Sense(BossAt, Foe ? Foe->GetCapsuleComponent()->GetScaledCapsuleRadius() / 100.f : 0.f);
	for (FBSPvpSensedHero& H : World.Heroes)
	{
		const FBSPvpFighter* F = FindFighter(H.Slot);
		if (F && F->IsDriven()) { H.TargetId = F->Pilot.GetTargetId(); }
		const UBSMatchHeroRig* Hand = F ? F->Rig.Get() : nullptr;
		H.bStriking = Hand && Hand->SinceAttack() < Setup.Match.Bots.DodgeSeeS;
		// Rien de caché : ce que les auras et l'annonce des cartes montrent aussi au joueur
		H.bBark = HasAura(H.Slot, TEXT("bark"));
		H.bShield = HasAura(H.Slot, TEXT("shield"));
		H.bBreaker = DuelItems.Count(H.Slot, TEXT("garde_brisee")) > 0;
	}
	World.bBossStriking = Foe && Foe->GetWindupAmount() >= Setup.Match.Bots.DodgeBossWindup;
	const FBSPvpPaths& Paths = Arena.IsValid() ? Arena->GetPlan().Paths : FBSDebordementLayout().Paths;
	for (FBSPvpFighter& F : Fighters)
	{
		UBSMatchHeroRig* Rig = F.Rig.Get();
		const bool bAuto = bAutoLocal && F.Slot == LocalSlot;
		if (!Rig || (!F.IsDriven() && !bAuto)) { continue; }
		const FBSPvpBotFrame Do = F.Pilot.NextFrame(F.Slot, World, F.Kit, Paths, Setup.Debordement, Setup.Match.Bots);
		if (F.bDown)
		{
			Rig->SetMove(FVector::ZeroVector);
			continue;
		}
		const float Yaw = BSUnits::GodotXZToUE(-FMath::Sin(Do.YawRad), -FMath::Cos(Do.YawRad)).Rotation().Yaw;
		if (APlayerController* Hand = bAuto ? Cast<APlayerController>(F.Body->GetController()) : nullptr) { Hand->SetControlRotation(FRotator(Rig->GetStartPitchDeg(), Yaw, 0.f)); }
		else { Rig->SetAim(Yaw, 0.f); }
		Rig->SetMove(BSUnits::GodotXZToUE(Do.Move.X, Do.Move.Y) / BSUnits::CmPerMeter);
		if (Do.bJump) { Rig->PressJump(); }
		if (Do.bAttack) { Rig->PressAttack(); }
		if (Do.bSkill) { Rig->PressSkill(); }
		if (Do.bUltimate) { Rig->PressUltimate(); }
		if (Do.bDash) { Rig->PressDash(); }
	}
}

void ABSPvpDirector::PickBotCards()
{
	FBSRunProgression* Run = Progress.IsValid() ? Progress->GetRun() : nullptr;
	if (!Run) { return; }
	for (const FBSPvpFighter& F : Fighters)
	{
		if (!F.bBot) { continue; }
		// Chacun son goût : attaque, défense ou spéciale à tour de rôle, sans tirage
		for (const int32 Offer : Run->Offers().Queue(F.Slot))
		{
			const FBSPlayerProgress* Sheet = Run->Player(F.Slot);
			const FBSLootOffer* Shown = Run->Offers().Find(Offer);
			const int32 Cards = Shown ? Shown->Cards.Num() : 1;
			Run->Choose(F.Slot, Offer, (Sheet ? Sheet->Picked.Num() + F.Slot : 0) % FMath::Max(Cards, 1));
		}
	}
}

// --- Forge et butin ----------------------------------------------------------------------------------------------------

void ABSPvpDirector::TickForge(float Dt)
{
	for (const FBSPvpFighter& F : Fighters)
	{
		FBSPvpForgeSeen Seen;
		Seen.bRunning = Match && Progress.IsValid() && Progress->IsRunning();
		Seen.bOver = bEnded;
		Seen.bAlive = !F.bDown;
		Seen.bHome = F.Body.IsValid() && GroundOf(*F.Body).X * static_cast<double>(BSDebordementRules::Side(F.Team)) > 0.0;
		Smiths.See(F.Slot, Seen);
	}
	Smiths.Step(Dt);
}

void ABSPvpDirector::TakeForm(int32 Slot, const FBSTransformationDef& Form)
{
	FBSPvpFighter* F = Fighter(Slot);
	if (!F || !F->Rig.IsValid() || !F->Body.IsValid())
	{
		return;
	}
	F->Rig->TakeSpecial(Form.Special, Form.Source());
	if (Witness) { Witness->PvpFormed(Slot, Form); }
	UBSMatchAuraComponent::Gain(*F->Body, BSVfxMath::HexToLinear(Form.Color, FLinearColor(0.7f, 0.8f, 0.9f)), Form.Scale);
	if (Slot != LocalSlot)
	{
		return; // celle des autres se voit sur leur corps
	}
	Sound(TEXT("transformation"));
	if (UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>()) { Stage->AddShake(BSPvpDirectorImpl::FormShake); }
	F->Rig->RumbleBy(BSPvpDirectorImpl::FormShake);
	Forms.Add(Form);
}

void ABSPvpDirector::ShowForged(int32 Slot, bool bGreat)
{
	using namespace BSPvpDirectorImpl;
	const FBSPvpFighter* F = Fighter(Slot);
	if (!F || !F->Body.IsValid())
	{
		return;
	}
	// Tout le monde le voit : un adversaire qui vient de forger frappe plus fort
	const ACharacter& Hero = *F->Body;
	const FVector Hand = Hero.GetActorLocation() + Hero.GetActorForwardVector() * 45.0 + Hero.GetActorRightVector() * 25.0;
	const FVector Feet = Hero.GetActorLocation() - FVector(0.0, 0.0, Hero.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(&Hero))
	{
		Vfx->Play(Hand, 1.f, [&Hand, &Feet, bGreat](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
		{
			BSVfxRecipes::ItemStar(Sim, Cfg, Hand, bGreat ? 130.f : 80.f, ForgedColor(), bGreat ? 1.f : 0.6f);
			if (bGreat) { BSVfxRecipes::ItemPulse(Sim, Cfg, Feet, ForgedColor()); }
		});
	}
	if (Witness) { Witness->PvpForged(Slot, bGreat); }
	if (Slot == LocalSlot && F->Rig.IsValid()) { F->Rig->RumbleBy(bGreat ? ForgedGreatRumble : ForgedRumble); }
}

TArray<FBSTransformationDef> ABSPvpDirector::TakeForms()
{
	TArray<FBSTransformationDef> Out = MoveTemp(Forms);
	Forms.Reset();
	return Out;
}

void ABSPvpDirector::EndWave(EBSPvpTeam Team, int32 Wave)
{
	if (!WavePay.Close(Team, Wave))
	{
		return;
	}
	for (TActorIterator<ABSGroundPickup> It(GetWorld()); It; ++It)
	{
		const bool bHere = GroundOf(**It).X * static_cast<double>(BSDebordementRules::Side(Team)) > 0.0;
		if (bHere) { It->Magnet.bPulled = true; }
	}
	if (Progress.IsValid() && Progress->GetData().Drops.IsShortWaveRewarded(Wave)) { PayLoot(Team, TEXT("short_wave"), Wave); }
}

void ABSPvpDirector::PayLoot(EBSPvpTeam Team, const FString& Source, int32 Wave, const FString& Affix, const FVector* Feet)
{
	UBSProgressionSubsystem* P = Progress.Get();
	FBSRunProgression* Run = P && P->IsRunning() ? P->GetRun() : nullptr;
	if (!Run)
	{
		return;
	}
	for (const FBSPvpFighter& F : Fighters)
	{
		if (F.Team != Team) { continue; }
		const TArray<FBSResourceAmount> Gains = BSPvpForgeRules::Useful(Run->RollDrops(F.Slot, Source, Wave, Affix));
		// Un joueur voit et ramasse le sien ; un bot n'irait pas le chercher
		if (Feet && !F.IsDriven()) { P->DropLoot(*Feet, F.Slot, Gains); }
		else { Run->Grant(F.Slot, Gains); }
	}
}

// --- Évènements -----------------------------------------------------------------------------------------------------

void ABSPvpDirector::Play(const FBSPvpEvent& E)
{
	UWorld& World = *GetWorld();
	switch (E.Type)
	{
	case EBSPvpEventType::WaveStarted:
		if (E.Team == LocalTeam()) { bBossLull = false; } // le gong part de UBSMatchFeed (Publish)
		EndWave(E.Team, E.Count - 1); // une vague débordée par la suivante paie aussi : l'équipe en retard n'est pas punie deux fois
		break;
	case EBSPvpEventType::ZoneCleared:
		EndWave(E.Team, E.Count);
		break;
	case EBSPvpEventType::GroupSound:
		UBSAudioSubsystem::Cue(this, TEXT("match.group_spawn"), FloorAt(E.At));
		break;
	case EBSPvpEventType::MonsterAnnounced:
	{
		if (E.Monster.bNoPool) { break; } // la colonne du mini-boss l'annonce déjà
		FMark Mark;
		Mark.Id = E.Monster.Id;
		Mark.Mark = ABSMatchMarker::Drop(World, EBSMatchMark::Spawn, FloorAt(E.Monster.At), static_cast<float>(E.Monster.AISeed % 360), E.Monster.MarkerS, false,
			E.Monster.Entry.bElite ? static_cast<float>(Tables.MarkerEliteScale) : 1.f);
		if (Mark.Mark.IsValid())
		{
			Mark.Mark->Announce(E.Monster.Entry.TypeId);
			if (E.Monster.bSent)
			{
				// Renfort : au signe et à la couleur de qui l'envoie (l'ambre adverse seul se confond avec l'orange d'un Pétard)
				Mark.Mark->Crest(E.Monster.Sender != LocalTeam());
				Mark.Mark->Tint(TeamColor(E.Monster.Sender));
			}
		}
		Marks.Add(Mark);
		break;
	}
	case EBSPvpEventType::MonsterArrived:
		SpawnMonster(E.Monster);
		break;
	case EBSPvpEventType::BreachesChanged:
		if (Arena.IsValid()) { Arena->SetBreaches(E.bOn, E.bWarn); }
		if (E.bOn) { DuelItems.OpenBreach(); }
		Sound(E.bWarn && !E.bOn ? TEXT("gate_announce") : (E.bOn ? TEXT("pvp_breach_open") : TEXT("pvp_breach_close")));
		break;
	case EBSPvpEventType::ReturnHero:
		if (FBSPvpFighter* F = Fighter(E.Slot)) { ReturnHome(*F, E.At); }
		break;
	case EBSPvpEventType::FanalHit:
		if (ABSPvpFanal* Tower = Fanals[BSPvpTeams::Index(E.Team)].Get())
		{
			Tower->Flinch();
			SoundAt(TEXT("wall_slam"), Tower->GetActorLocation()); // la pierre sonne sous le coup
		}
		break;
	case EBSPvpEventType::ItemTaken:
	case EBSPvpEventType::ItemMoment:
		ShowItem(E);
		break;
	case EBSPvpEventType::HeroDown:
		DuelItems.NoteDown(E.Slot, E.Id);
		// Une élimination de héros réarme la Cape du Dernier Souffle de celui qui l'a faite
		if (const FBSPvpFighter* Slayer = FindFighter(E.Id); Slayer && Slayer->Rig.IsValid()) { Slayer->Rig->RearmBreath(); }
		// Le coup qui met à terre se sent, pour celui qui l'a porté seulement
		if (UBSBossStage* Stage = E.Id == LocalSlot ? World.GetSubsystem<UBSBossStage>() : nullptr) { Stage->AddShake(BSPvpDirectorImpl::KoShake); }
		break;
	case EBSPvpEventType::FanalDestroyed:
		if (ABSPvpFanal* Tower = Fanals[BSPvpTeams::Index(E.Team)].Get()) { Tower->Fall(); }
		Sound(TEXT("pvp_fanal_destroyed"));
		if (UBSBossStage* Stage = World.GetSubsystem<UBSBossStage>()) { Stage->AddShake(0.6f); }
		break;
	case EBSPvpEventType::MinibossIncoming:
		if (ABSPvpEffects* Fx = ABSPvpEffects::Ensure(World)) { Fx->PlayArrival(FloorAt(E.At), TeamColor(E.Team), E.Team == LocalTeam(), E.Amount); }
		SoundAt(TEXT("pvp_miniboss_warn"), FloorAt(E.At));
		break;
	case EBSPvpEventType::CurseChanged:
		SetCurse(E.Team, E.Kind, E.bOn);
		break;
	case EBSPvpEventType::GiftDropped:
		DropGift(E);
		break;
	case EBSPvpEventType::GiftOpened:
		// Les Pétards s'annoncent par leurs repères et leur mèche ; seul l'or sonne
		if (const FBSProgressionData* Money = E.Count <= 0 ? Desk().Data() : nullptr)
		{
			const FString& Gold = Money->Wallet.Pickup.SoundGold;
			if (!Gold.IsEmpty()) { SoundAt(*Gold, FloorAt(E.At)); }
		}
		break;
	case EBSPvpEventType::GiftExploded:
		BlastGift(E);
		break;
	case EBSPvpEventType::BossSpawned:
		SpawnBoss(E);
		break;
	case EBSPvpEventType::BossWithdrawn:
		if (ABSBossBase* B = Boss.Get())
		{
			B->DropDanger();
			B->SetActorTickEnabled(false);
			B->GetCharacterMovement()->DisableMovement();
			B->SetActorEnableCollision(false);
			Leaving = B;
			LeaveAge = 0.f;
			Boss.Reset();
		}
		bSpotOn = false;
		bBossLull = true;
		break;
	case EBSPvpEventType::BossDefeated:
		bSpotOn = false;
		bBossLull = true;
		break;
	case EBSPvpEventType::BossOffer:
		if (UBSProgressionSubsystem* P = Progress.Get())
		{
			P->OpenReward(E.Slot);
			if (P->IsRunning()) { P->GetRun()->Grant(E.Slot, BSPvpForgeRules::Useful(P->GetRun()->RollDrops(E.Slot, TEXT("boss"), Match->WaveOf(BSPvpTeams::ForSlot(E.Slot))))); }
		}
		break;
	case EBSPvpEventType::GrantGold:
		if (UBSProgressionSubsystem* P = Progress.Get(); P && P->IsRunning()) { P->GetRun()->Grant(E.Slot, {{TEXT("gold"), E.Count}}); }
		break;
	case EBSPvpEventType::Decided:
		Finish(E);
		break;
	default:
		break; // messages, compteurs et sons d'interface : au HUD
	}
	// Un cadeau ouvert, explosé ou retiré quitte la cour
	if (E.Type == EBSPvpEventType::GiftOpened || E.Type == EBSPvpEventType::GiftExploded || E.Type == EBSPvpEventType::GiftRemoved)
	{
		for (int32 I = Gifts.Num() - 1; I >= 0; --I)
		{
			ABSPvpGift* Box = Gifts[I].Get();
			if (Box && Box->GetGiftId() != E.Id) { continue; }
			if (Box) { Box->Destroy(); }
			Gifts.RemoveAt(I);
		}
	}
}

void ABSPvpDirector::SpawnMonster(const FBSPvpMonster& M)
{
	for (int32 I = Marks.Num() - 1; I >= 0; --I)
	{
		if (Marks[I].Id != M.Id) { continue; }
		if (ABSMatchMarker* Mark = Marks[I].Mark.Get()) { Mark->Leave(0.3f); }
		Marks.RemoveAt(I);
	}
	TArray<FVector2D> Seen;
	for (const FBSPvpFighter& F : Fighters)
	{
		if (!F.bDown && F.Body.IsValid() && BSDebordementRules::Sees(M.Zone, GroundOf(*F.Body), Setup.Debordement)) { Seen.Add(GroundOf(*F.Body)); }
	}
	FBSWaveOrder Order;
	Order.Entry = M.Entry;
	Order.At = M.At;
	Order.Wave = M.Wave;
	Order.HoldsWave = M.bSent ? 0 : M.Wave;
	Order.HealthScale = M.HealthScale;
	Order.DamageScale = M.DamageScale;
	Order.AISeed = M.AISeed;
	const float Tier = Progress.IsValid() ? Progress->GetData().Xp.ValueTier(Match->Clock() / 60.f) : 1.f;
	Order.XpScale = BSWaveSchedule::XpScale(Tier, FMath::Max(Match->TeamCount(M.Zone), 1), Tables);
	ABSEnemyBase* Enemy = BSWaveWorld::SpawnOrder(GetWorld(), Order, GetActorLocation(), *Ground, Seen, this);
	if (!Enemy)
	{
		Match->OnMonsterGone(M.Id);
		return;
	}
	FBody Body;
	Body.Id = M.Id;
	Body.Enemy = Enemy;
	Bodies.Add(Body);
	Enemy->OnDied.AddUniqueDynamic(this, &ABSPvpDirector::HandleEnemyDied);
	if (M.bSent) { BSPvpHeroes::SpareSender(*Enemy, M.Sender); }
	if (!FMath::IsNearlyEqual(M.VisualScale, 1.f)) { Enemy->SetActorScale3D(Enemy->GetActorScale3D() * M.VisualScale); }
	if (M.bMiniboss) { SoundAt(TEXT("pvp_miniboss_emerge"), Enemy->GetActorLocation()); }
}

void ABSPvpDirector::HandleEnemyDied(ABSEnemyBase* Enemy, bool bKilledByHero)
{
	const int32 At = Bodies.IndexOfByPredicate([Enemy](const FBody& B) { return B.Enemy.Get() == Enemy; });
	if (!Enemy || !Match || At == INDEX_NONE)
	{
		return;
	}
	const int32 Id = Bodies[At].Id;
	Bodies.RemoveAt(At);
	const bool bBeaten = Enemy->GetHealth() <= 0.f; // sinon il s'est fait exploser : ni butin ni Rancune
	if (bBeaten && !bEnded)
	{
		const UBSPvpHeroTag* By = UBSPvpHeroTag::Of(Enemy->GetKiller());
		EBSPvpTeam Zone = EBSPvpTeam::Rouge;
		const FBSPvpMonster* Told = Match->FindMonster(Id);
		const bool bBig = Told && Told->bMiniboss;
		const bool bKnown = Match->OnMonsterKilled(Id, By ? By->Slot : 0, &Zone);
		if (FBSPvpFighter* F = By ? Fighter(By->Slot) : nullptr) { ++F->Kills; }
		const UBSWaveSpawnInfo* Info = UBSWaveSpawnInfo::Of(Enemy);
		if (By && bKnown) { DuelItems.NoteKill(By->Slot, *Enemy, bBig, Info && Info->bElite, Info ? Info->Wave : 0, Zone); }
		const UGameInstance* Game = GetGameInstance();
		const UBSGameDataSubsystem* Data = Game ? Game->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
		const FBSEnemyData* Type = Data ? Data->FindEnemy(Enemy->EnemyId) : nullptr;
		if (Info && Progress.IsValid())
		{
			FBSKillLoot Loot;
			Loot.Xp = BSMatchPlay::KillXp(Type ? Type->GetNumber(TEXT("xp"), 1.f) : 1.f, Info->XpMult, Info->XpScale);
			Loot.bElite = Info->bElite;
			Loot.Affix = Info->Affix;
			const FVector Feet = BSPvpDirectorImpl::FeetOf(*Enemy);
			Progress->DropForKill(Feet, Loot, Info->Wave);
			// Le butin va à ceux qui tiennent cette moitié : un renfort adverse abattu les paie aussi
			if (bKnown) { PayLoot(Zone, Loot.bElite ? TEXT("elite") : TEXT("normal"), Info->Wave, Loot.Affix, &Feet); }
			else { UE_LOG(LogBestSlayer, Warning, TEXT("Débordement : monstre %d inconnu de la partie, son butin n'est à personne"), Id); }
		}
	}
	Match->OnMonsterGone(Id);
}

void ABSPvpDirector::DropGift(const FBSPvpEvent& E)
{
	const FVector Feet = FloorAt(E.At);
	// Le crâne regarde l'équipe qui va le trouver
	const FVector2D Start(BSDebordementRules::Side(E.Team) * Setup.Half, 0.f);
	const float Yaw = BSUnits::GodotXZToUE(Start.X - E.At.X, 0.0).Rotation().Yaw;
	if (ABSPvpGift* Box = GetWorld()->SpawnActor<ABSPvpGift>(ABSPvpGift::StaticClass(), Feet + FVector(0.f, 0.f, 5.f), FRotator(0.f, Yaw, 0.f)))
	{
		Box->Lay(E.Id, TeamColor(BSDebordementRules::Other(E.Team)), Setup.Match.GiftLookScale);
		Gifts.Add(Box);
	}
}

void ABSPvpDirector::BlastGift(const FBSPvpEvent& E)
{
	const FVector At = FloorAt(E.At) + FVector(0.f, 0.f, BSPvpDirectorImpl::BlastUpCm);
	const float Radius = E.Extra * 100.f;
	ABSVfxWorld::PetardExplode(this, At, Radius);
	if (ABSPvpEffects* Fx = ABSPvpEffects::Ensure(*GetWorld())) { Fx->PlayDust(FloorAt(E.At), Radius, 1.1f); }
	SoundAt(TEXT("petard_explosion"), At);
	for (const FBSPvpFighter& F : Fighters)
	{
		ACharacter* Body = F.bDown || F.Team != E.Team ? nullptr : F.Body.Get();
		IBSHeroDamageable* Target = Body ? Cast<IBSHeroDamageable>(Body) : nullptr;
		if (!Target || FVector::Dist2D(Body->GetActorLocation(), At) > Radius) { continue; }
		FBSEnemyHitPacket Blow;
		Blow.Damage = E.Amount;
		Blow.Knockback = E.Extra2 * 100.f;
		Blow.From = At;
		Blow.DamageType = TEXT("feu");
		Blow.bArea = true;
		Blow.Tag = TEXT("cadeau");
		Blow.Source = this;
		Target->ReceiveEnemyHit(Blow);
	}
	const FBSPvpFighter* Me = Local();
	UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>();
	if (Stage && Me && Me->Body.IsValid() && FVector::Dist2D(Me->Body->GetActorLocation(), At) < Radius * 5.f) { Stage->AddShake(0.45f); }
}

void ABSPvpDirector::SetCurse(EBSPvpTeam Team, const FString& Kind, bool bOn)
{
	if (Kind == TEXT("curse_heavy"))
	{
		for (FBSPvpFighter& F : Fighters)
		{
			if (F.Team == Team) { Burden(F, bOn); }
		}
	}
	else if (Kind == TEXT("curse_fog") && Team == LocalTeam())
	{
		bFogged = bOn;
		if (ABSPvpEffects* Fx = ABSPvpEffects::Ensure(*GetWorld())) { Fx->SetFog(bOn); }
	}
}

void ABSPvpDirector::Burden(FBSPvpFighter& F, bool bOn)
{
	UBSMatchHeroRig* Rig = F.Rig.Get();
	if (!Rig) { return; }
	Rig->RemoveModifiers(BSPvpDirectorImpl::HeavySource);
	if (bOn)
	{
		Rig->AddModifier(TEXT("jump_velocity_mult"), EBSStatLayer::Mult, Setup.Match.HeavyMoveMult, BSPvpDirectorImpl::HeavySource);
		Rig->AddModifier(TEXT("dash_speed_mult"), EBSStatLayer::Mult, Setup.Match.HeavyMoveMult, BSPvpDirectorImpl::HeavySource);
	}
	if (ABSPvpEffects* Fx = ABSPvpEffects::Ensure(*GetWorld())) { Fx->SetYoke(F.Body.Get(), bOn, TeamColor(BSDebordementRules::Other(F.Team))); }
}

// --- Boss commun ----------------------------------------------------------------------------------------------------

void ABSPvpDirector::SpawnBoss(const FBSPvpEvent& E)
{
	UClass* Class = BSMatchBosses::ClassFor(Setup.Match.CentreBossId);
	if (!Class || !Class->IsChildOf(ABSBossBase::StaticClass()))
	{
		UE_LOG(LogBestSlayer, Error, TEXT("PvP : boss commun « %s » introuvable"), *Setup.Match.CentreBossId);
		return;
	}
	const FVector Feet = FloorAt(FVector2D::ZeroVector);
	const ABSBossBase* Default = CastChecked<ABSBossBase>(Class->GetDefaultObject());
	const FTransform Xf(FRotator(0.f, 90.f, 0.f), Feet + FVector(0.f, 0.f, Default->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() + 2.f));
	ABSBossBase* Spawned = GetWorld()->SpawnActorDeferred<ABSBossBase>(Class, Xf, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Spawned)
	{
		return;
	}
	Spawned->AISeed = static_cast<int32>(Seed % 100000) + E.Count;
	Spawned->ArenaCenter = GetActorLocation();
	Spawned->ArenaHalfSizeM = E.Extra;
	Spawned->bFinalBoss = false;
	Spawned->bAllowPhaseTimer = false;
	if (UBSMatchBody* Stand = Spawned->FindComponentByClass<UBSMatchBody>()) { Stand->WantedHealth = E.Amount; }
	Spawned->OnBossDied.AddUniqueDynamic(this, &ABSPvpDirector::HandleBossDied);
	Spawned->OnRequestAdds.AddUniqueDynamic(this, &ABSPvpDirector::HandleBossAdds);
	const FBSPvpFighter* Me = Local();
	if (UBSMatchHeroRig* MyRig = Me ? Me->Rig.Get() : nullptr) { Spawned->OnShake.AddUniqueDynamic(MyRig, &UBSMatchHeroRig::HandleBossShake); }
	Boss = Spawned;
	bBossFell = false;
	Spawned->FinishSpawning(Xf);
	if (ABSMatchMarker* Mark = ABSMatchMarker::Drop(*GetWorld(), EBSMatchMark::Spawn, Feet, 35.f, 0.f, false, 3.6f)) { Mark->Leave(1.4f); }
	if (UBSMatchFeed* Feed = UBSMatchFeed::Of(this)) { Feed->NotifyBoss(Spawned); }
	SoundAt(TEXT("boss_spawn"), Feet);
	bSpotOn = true;
}

void ABSPvpDirector::HandleBossAdds(ABSBossBase* Caller, FName Type, const TArray<FVector>& Points)
{
	if (!Match) { return; }
	TArray<FVector2D> Asked;
	for (const FVector& P : Points) { Asked.Add(BSWaveWorld::ToArena(P, GetActorLocation())); }
	Match->AddBossAdds(Type.ToString(), Asked);
}

void ABSPvpDirector::HandleBossDied()
{
	// Le coup fatal est relevé après cet appel : la partie n'est prévenue qu'au pas suivant
	bBossFell = true;
	if (UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>()) { Stage->AddShake(Stage->Felt(0.7f, FloorAt(FVector2D::ZeroVector))); }
	if (ABSBossBase* Dead = Boss.Get()) { Dead->SetLifeSpan(6.f); }
}

void ABSPvpDirector::SinkBoss(float Dt)
{
	ABSBossBase* B = Leaving.Get();
	if (!B)
	{
		return;
	}
	const float Span = FMath::Max(Setup.Match.CentreVanishS, 0.05f);
	const float Before = FMath::Clamp(LeaveAge / Span, 0.f, 1.f);
	LeaveAge += Dt;
	const float After = FMath::Clamp(LeaveAge / Span, 0.f, 1.f);
	B->SetActorLocation(B->GetActorLocation() - FVector(0.f, 0.f, BSPvpDirectorImpl::SinkCm * (After * After - Before * Before)), false, nullptr, ETeleportType::TeleportPhysics);
	if (After >= 1.f)
	{
		Leaving.Reset();
		B->Destroy();
	}
}

// --- Retours et fin -------------------------------------------------------------------------------------------------

void ABSPvpDirector::ReturnHome(FBSPvpFighter& F, const FVector2D& At, float GuardS)
{
	ACharacter* Body = F.Body.Get();
	if (!Body || F.bDown)
	{
		return;
	}
	const FVector Feet = FloorAt(At);
	const float Yaw = BSArenaSpace::YawToUnreal(FMath::RadiansToDegrees(BSDebordementRules::FacingWallYaw(F.Team)));
	Body->GetCharacterMovement()->StopMovementImmediately();
	Body->SetActorLocationAndRotation(Feet + FVector(0.f, 0.f, BSPvpDirectorImpl::HalfHeight(*Body) + 2.f), FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	if (AController* Hand = Body->GetController()) { Hand->SetControlRotation(FRotator(F.Rig.IsValid() ? F.Rig->GetStartPitchDeg() : 0.f, Yaw, 0.f)); }
	if (UBSHeroViewComponent* Look = Body->FindComponentByClass<UBSHeroViewComponent>()) { Look->NotePlacedLook(); }
	if (ABSMatchMarker* Mark = ABSMatchMarker::Drop(*GetWorld(), EBSMatchMark::Return, Feet, 0.f, FMath::Max(GuardS, 1.f)))
	{
		Mark->Tint(TeamColor(F.Team)); // on sait d'un coup d'œil si celui qui revient protégé est des siens
		Mark->AttachToActor(Body, FAttachmentTransformRules::KeepWorldTransform);
		// Le héros a sa propre séquence de retour : le trait commun la cacherait
		const UBSHeroEntranceComponent* Show = Body->FindComponentByClass<UBSHeroEntranceComponent>();
		if (Show && Show->GetShow().IsPlaying()) { Mark->HideBeam(); }
		if (GuardS > 0.f && F.Badge.IsValid()) { F.Badge->GuardMark = Mark; }
	}
	UBSAudioSubsystem::Cue(this, TEXT("hero.arrival"), Feet, F.HeroId);
	if (Witness) { Witness->PvpPlaced(F.Slot, GuardS); }
}

void ABSPvpDirector::Revive(FBSPvpFighter& F)
{
	UBSMatchHeroRig* Rig = F.Rig.Get();
	ACharacter* Body = F.Body.Get();
	if (!Rig || !Body)
	{
		return;
	}
	const FVector2D At = Match->RespawnPoint(F.Slot);
	const FVector Feet = FloorAt(At);
	Rig->Respawn(Feet + FVector(0.f, 0.f, BSPvpDirectorImpl::HalfHeight(*Body) + 2.f), RespawnGuardS, 1.f);
	F.bDown = false;
	if (F.Badge.IsValid()) { F.Badge->Forget(); }
	if (FBSRunProgression* Run = Progress.IsValid() ? Progress->GetRun() : nullptr) { Run->SetAlive(F.Slot, true); }
	Match->OnHeroRespawned(F.Slot);
	ReturnHome(F, At, RespawnGuardS); // regard, trait de lumière et son d'arrivée
	if (Match->CurseLeft(F.Team, TEXT("curse_heavy")) > 0.f) { Burden(F, true); }
	if (UBSMatchFeed* Feed = F.Slot == LocalSlot ? UBSMatchFeed::Of(this) : nullptr) { Feed->NotifyHeroReturn(); }
}

void ABSPvpDirector::Abandon()
{
	if (!Match || bEnded)
	{
		return;
	}
	Match->Abandon(LocalTeam());
	PlayAll(Match->TakeEvents());
}

void ABSPvpDirector::Finish(const FBSPvpEvent& E)
{
	if (bEnded)
	{
		return;
	}
	bEnded = true;
	Smiths.Close();
	for (const FBody& B : Bodies)
	{
		if (B.Enemy.IsValid()) { B.Enemy->CustomTimeDilation = 0.f; }
	}
	for (TActorIterator<ABSEnemyProjectile> It(GetWorld()); It; ++It) { It->Destroy(); }
	if (Boss.IsValid() && !Boss->IsDead()) { Boss->CustomTimeDilation = 0.f; }
	BSWaveWorld::ClearHazards(GetWorld());
	for (const FMark& M : Marks)
	{
		if (ABSMatchMarker* Mark = M.Mark.Get()) { Mark->Leave(0.5f); }
	}
	Marks.Reset();
	bSpotOn = false;
	// Le regard va au Fanal tombé ; à égalité ou au temps, au sien
	const EBSPvpTeam Lost = E.Winner == EBSPvpWinner::Rouge ? EBSPvpTeam::Bleu : (E.Winner == EBSPvpWinner::Bleu ? EBSPvpTeam::Rouge : LocalTeam());
	for (FBSPvpFighter& F : Fighters)
	{
		if (F.Badge.IsValid()) { F.Badge->bDuelOpen = false; }
		UBSMatchHeroRig* Rig = F.Rig.Get();
		if (!Rig) { continue; }
		Rig->SetMove(FVector::ZeroVector);
		Rig->SetInputLocked(true);
		if (F.Slot == LocalSlot && E.Text == TEXT("fanal")) { Rig->StartEndShot(Fanals[BSPvpTeams::Index(Lost)].Get()); }
	}
	UGameplayStatics::SetGlobalTimeDilation(this, BSPvpEndModel::SlowK);
	SlowUntil = GetWorld()->GetRealTimeSeconds() + static_cast<double>(BSPvpEndModel::SlowS);
	if (UBSProgressionSubsystem* P = Progress.Get()) { P->EndRun(); }
	UE_LOG(LogBestSlayer, Log, TEXT("PvP : partie finie (%s), vainqueur %d, %.0f s, Fanaux %.0f %% et %.0f %%"), *E.Text, static_cast<int32>(E.Winner), Match->Clock(),
		Match->FanalRatio(EBSPvpTeam::Rouge) * 100.f, Match->FanalRatio(EBSPvpTeam::Bleu) * 100.f);
}

void ABSPvpDirector::ClearCourt()
{
	if (!bEnded)
	{
		return;
	}
	Outline->Clear();
	for (const EBSPvpTeam Team : {EBSPvpTeam::Rouge, EBSPvpTeam::Bleu})
	{
		SetCurse(Team, TEXT("curse_heavy"), false);
		SetCurse(Team, TEXT("curse_fog"), false);
	}
	if (ABSPvpEffects* Fx = ABSPvpEffects::Ensure(*GetWorld())) { Fx->ClearMoments(); }
	const auto Hide = [](AActor* Who) { if (Who) { Who->SetActorHiddenInGame(true); } };
	for (const FBSPvpFighter& F : Fighters)
	{
		Hide(F.Body.Get());
		if (F.Badge.IsValid()) { Hide(F.Badge->GuardMark.Get()); } // attaché au corps, mais un acteur à part
	}
	for (TActorIterator<ABSGroundPickup> It(GetWorld()); It; ++It) { Hide(*It); }
	for (const FBody& B : Bodies) { Hide(B.Enemy.Get()); }
	for (const TWeakObjectPtr<ABSPvpGift>& Box : Gifts) { Hide(Box.Get()); }
	Hide(Boss.Get());
	Hide(Leaving.Get());
	PitSpot->SetVisibility(false);
	SpotNow = 0.f;
}

void ABSPvpDirector::Publish()
{
	UBSMatchFeed* Feed = UBSMatchFeed::Of(this);
	const FBSPvpFighter* Me = Local();
	if (!Feed || !Me || !Me->Rig.IsValid())
	{
		return;
	}
	Feed->SetHero(Me->bDown ? 0.f : Me->Rig->GetHealth() / FMath::Max(Me->Rig->GetMaxHealth(), 1.f), Me->bDown);
	int32 Count = 0;
	for (const FBSPvpMonster& M : Match->Monsters()) { Count += M.Zone == LocalTeam() ? 1 : 0; }
	Feed->SetCounts(Count, 0, -1.f);
	// Jamais Victory ni Defeat : l'écran de fin du Débordement remplace celui des menus
	const int32 Wave = Match->WaveOf(LocalTeam());
	const bool bBossUp = Boss.IsValid() && !Boss->IsDead();
	EBSMatchPhase Moment = Wave > 0 ? EBSMatchPhase::Wave : EBSMatchPhase::Prep;
	if (bEnded || bBossLull) { Moment = EBSMatchPhase::Break; }
	else if (bBossUp) { Moment = EBSMatchPhase::Boss; }
	Feed->SetPhase(Moment, Wave);
	FBSMatchFeedDuel Duel;
	Duel.Mine = Match->Pressure(LocalTeam());
	Duel.Theirs = Match->Pressure(BSDebordementRules::Other(LocalTeam()));
	Duel.bBreachOpen = Match->Breach().bOpen;
	Duel.bSudden = Match->IsSudden();
	Duel.bOver = bEnded;
	Duel.bDraw = Match->GetWinner() == EBSPvpWinner::Nul;
	Duel.bWon = Match->GetWinner() == (LocalTeam() == EBSPvpTeam::Rouge ? EBSPvpWinner::Rouge : EBSPvpWinner::Bleu);
	Feed->SetDuel(Duel);
}
