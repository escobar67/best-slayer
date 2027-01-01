// Base des boss : reprise de src/gameplay/bosses/boss_base.gd (GDD design/gdd/boss-scriptes.md).

#include "Bosses/BSBossBase.h"

#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Bosses/BSBossHitTag.h"
#include "Bosses/BSBossObserver.h"
#include "Combat/BSCombatMath.h"
#include "Combat/BSEnemyHit.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Match/BSMatchHeroRig.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/BSNetFixedZone.h"
#include "Hero/Common/BSUltimateGauge.h"
#include "Presentation/BSBossExecutionStage.h"
#include "PvP/BSHeroRoster.h"
#include "Vfx/BSVfxWorld.h"

namespace
{
	constexpr float BossBaseStepSeconds = 1.f / BSBossRules::TicksPerSecond;
	constexpr int32 BossBaseMaxStepsPerFrame = 8;
	/** La surbrillance est pleine dès le quart de la préparation (set_glow(t × 4) de boss_base.gd) : lecture précoce. */
	constexpr float GlowRamp = 4.f;
	/**
	 * Recul de l'onde de choc (m/s) : valeur de boss_base.gd (Combat.hit(…, 9.0, …)), absente de bosses.json.
	 * À déplacer dans les données le jour où bosses.json la porte (les JSON du jeu Godot ne sont pas modifiés ici).
	 */
	constexpr float ShockwaveKnockbackMS = 9.f;
	/** Hauteur d'une zone au sol (hit_query.gd > disc) : un héros plus haut n'est pas touché. */
	constexpr float DiscHeightCm = 240.f;

	FVector BossBaseFlat(const FVector& V) { return FVector(V.X, V.Y, 0.f); }
}

ABSBossBase::ABSBossBase()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
	Tags.Add(TEXT("Enemy"));
	Tags.Add(TEXT("Boss"));

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = false;
	Move->bRequestedMoveUseAcceleration = false;
	// Pas d'AIController (60 ennemis) : le composant simule quand même le déplacement demandé par RequestDirectMove.
	Move->bRunPhysicsWithNoController = true;
	Move->bEnablePhysicsInteraction = false;
	Move->bUseRVOAvoidance = false;
	Move->MaxWalkSpeed = 5000.f; // la vitesse vient de l'IA (RequestDirectMove)
	bUseControllerRotationYaw = false;
	// La caméra de jeu ne bute que sur le décor (player.tscn : bras limité au monde) : jamais sur un combattant
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
}

void ABSBossBase::BeginPlay()
{
	Super::BeginPlay();
	Rng.Initialize(AISeed);

	const UBSGameDataSubsystem* GameData = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
	const FBSBossData* Found = GameData ? GameData->FindBoss(BossId) : nullptr;
	if (!Found)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("%s : boss « %s » absent de bosses.json"), *GetName(), *BossId.ToString());
		SetActorTickEnabled(false);
		return;
	}
	Boss = *Found;
	bShortArrival = bShortArrival && Boss.UseShortArrival();
	Common = GameData->GetData().BossCommon;
	TelegraphColor = Boss.TelegraphColor;
	BSBossRiposteRules::ScaleCooldowns(Boss.Attacks, RiposteCooldownMult);
	BSBossRiposteRules::ScaleRecovery(Boss.Attacks, RecoverMult);
	Selector = FBSBossAttackSelector(Boss.Attacks, Common.RepeatWeightMult, Common.MaxRepeats);
	Phases = FBSBossPhases(Boss.PhaseThresholds);
	Stagger = FBSBossStagger(Common, TeamSize, Common.CoopStaggerPerHero);
	ExecutionRules = UBSBossExecutionStage::Rules(GetWorld());
	if (bRareStagger) { Stagger.MakeRare(Common, StaggerCap); }
	MaxHealth = Health = Boss.Health * BSBossRules::CoopHealthMult(TeamSize, Common.CoopHealthPerHero);
	// Armure à paliers : boss final seulement (final_only), réglages de bosses.json.
	Armor.bEnabled = bFinalBoss && Boss.bArmor;
	Armor.WindowTicks = Boss.ArmorWindowTicks;
	Armor.ThresholdShare = Boss.ArmorThresholdShare;
	Armor.MaxTier = Boss.ArmorMaxTier;
	Armor.ReductionPerTier = Boss.ArmorReductionPerTier;
	Armor.CalmTicks = Boss.ArmorCalmTicks;
	MoveSpeedCm = BSUnits::Meters(Boss.Speed);

	if (TelegraphOverlay && GetMesh())
	{
		OverlayInstance = UMaterialInstanceDynamic::Create(TelegraphOverlay, this);
		OverlayInstance->SetVectorParameterValue(TEXT("Color"), TelegraphColor);
		OverlayInstance->SetScalarParameterValue(TEXT("Intensity"), 0.f);
		GetMesh()->SetOverlayMaterial(OverlayInstance);
	}
	Patience.Load(Common.Contact, PatienceMult);
	Pincer.WindowS = Boss.GetNumber(TEXT("pincer.window"), 0.f);
	Pincer.MinAngleDeg = Boss.GetNumber(TEXT("pincer.min_angle_deg"), Pincer.MinAngleDeg);
	Pincer.CooldownS = Boss.GetNumber(TEXT("pincer.cooldown"), 0.f);
	FreezeHabits();
	OnBossSetup();
	Enter(EBSBossState::Intro);
	OnBossHealthChanged.Broadcast(Health, MaxHealth);
}

void ABSBossBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelExecution();
	Super::EndPlay(EndPlayReason);
}

void ABSBossBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsDead())
	{
		return;
	}
	StepAccumulator += DeltaSeconds;
	int32 Steps = 0;
	while (StepAccumulator >= BossBaseStepSeconds && Steps < BossBaseMaxStepsPerFrame)
	{
		StepAccumulator -= BossBaseStepSeconds;
		StepBoss(BossBaseStepSeconds);
		++Steps;
	}
	if (Steps == BossBaseMaxStepsPerFrame)
	{
		StepAccumulator = 0.f;
	}
	if (!IsDead() && GetCharacterMovement()->MovementMode != MOVE_Flying)
	{
		GetCharacterMovement()->RequestDirectMove(DesiredVelocity, false);
	}
}

// --- Boucle ---------------------------------------------------------------------------------------------------------

void ABSBossBase::AddStaggerAmount(float Amount)
{
	if (IsDead() || Amount <= 0.f || Stagger.IsStunned() || IsInvulnerableNow())
	{
		return;
	}
	if (Stagger.AddAmount(Amount))
	{
		FallStunned();
	}
	EmitStagger();
}

void ABSBossBase::ScaleForTeam(int32 Heroes)
{
	const float More = BSBossRules::CoopHealthMult(Heroes, Common.CoopHealthPerHero) / BSBossRules::CoopHealthMult(TeamSize, Common.CoopHealthPerHero);
	const float Harder = FBSBossStagger::ThresholdFor(1.f, Common.CoopStaggerPerHero, Heroes) / FBSBossStagger::ThresholdFor(1.f, Common.CoopStaggerPerHero, TeamSize);
	TeamSize = FMath::Max(Heroes, 1);
	if (IsDead())
	{
		return;
	}
	Health *= More;
	MaxHealth *= More;
	Stagger.Rescale(Harder);
	OnBossHealthChanged.Broadcast(Health, MaxHealth);
	EmitStagger();
}

void ABSBossBase::StepBoss(float Dt)
{
	if (IsDead())
	{
		return;
	}
	bStepHeroesValid = false;
	++StateTicks;
	Selector.Tick();
	++TicksLived;
	if (!HasTarget() || (!IsTargetLocked() && BSEnemyRules::IsDecisionTick(TicksLived, Common.DecisionInterval)))
	{
		AcquireTarget();
	}
	const bool bStunOver = Stagger.Tick(State != EBSBossState::Windup && State != EBSBossState::Active);
	EmitStagger();
	const int32 TierBefore = Armor.Tier;
	Armor.Tick();
	if (Armor.bEnabled && Armor.Tier != TierBefore)
	{
		BP_OnArmorTier(Armor.Tier);
	}
	TickPhaseTimer();
	TickPatience(Dt);
	StepExecution(Dt);
	if (IsDead())
	{
		return; // le coup d'exécution l'a achevé
	}
	BossTick(Dt);
	TickBarrages(Dt);
	if (IsDead())
	{
		return; // une riposte de héros l'a tué pendant un coup
	}
	LightGroundCalls();
	UpdateShockwaves(Dt);
	UpdatePhasePush(Dt);

	const FVector ToTarget = TargetOffset();
	const float Dist = ToTarget.Size();
	FVector Desired = FVector::ZeroVector;
	switch (State)
	{
	case EBSBossState::Intro:
		// Héros tous morts ou en réapparition : l'entrée attend le retour d'un héros.
		if (!HasTarget())
		{
			StateTicks = 0;
		}
		else
		{
			Face(ToTarget, Dt);
		}
		if (StateTicks >= BSBossRules::ToTicks(IntroSeconds()))
		{
			Enter(EBSBossState::Choose);
			OnBossHealthChanged.Broadcast(Health, MaxHealth); // le HUD s'abonne après l'apparition
		}
		break;
	case EBSBossState::Transition:
		if (StateTicks >= BSBossRules::ToTicks(Boss.PhaseTransition))
		{
			Enter(EBSBossState::Choose);
		}
		break;
	case EBSBossState::Stunned:
		if (bStunOver || !Stagger.IsStunned())
		{
			BP_OnStunEnded();
			Execution.StunEnded();
			// Seuil atteint pendant l'Étourdi : l'Étourdi se termine d'abord, puis la phase change.
			if (Phases.bPending)
			{
				StartPhaseChange();
			}
			else if (Common.RiseTime > 0.f)
			{
				// Il se relève d'abord : aucune annonce de coup tant qu'il est encore à genoux
				Enter(EBSBossState::Reposition);
				bRising = true;
			}
			else
			{
				Enter(EBSBossState::Choose);
			}
		}
		break;
	case EBSBossState::Choose:
		if (!HasTarget())
		{
			break;
		}
		Face(ToTarget, Dt);
		ChooseAttack(Dist / BSUnits::CmPerMeter);
		if (CurrentAttack.IsNone())
		{
			Enter(EBSBossState::Reposition);
			Desired = IdleMove(ToTarget, Dist);
		}
		break;
	case EBSBossState::Reposition:
		if (bRising)
		{
			if (StateTicks >= BSBossRules::ToTicks(Common.RiseTime)) { Enter(EBSBossState::Choose); }
			break;
		}
		if (StateTicks >= BSBossRules::ToTicks(Common.RepositionTime))
		{
			Enter(EBSBossState::Choose);
		}
		if (HasTarget())
		{
			Face(ToTarget, Dt);
			Desired = IdleMove(ToTarget, Dist);
		}
		break;
	case EBSBossState::Windup:
	{
		const float T = FMath::Clamp(static_cast<float>(StateTicks) / static_cast<float>(FMath::Max(WindupTicks, 1)), 0.f, 1.f);
		WindupAmount = T;
		SetGlow(FMath::Min(T * GlowRamp, 1.f), T);
		if (bRiposte)
		{
			Face(RiposteFacing * 100.f, Dt); // la zone est figée : le corps s'aligne sur elle, jamais l'inverse
		}
		else
		{
			WindupTick(T, Dt, ToTarget);
		}
		SetZonesProgress(T);
		if (StateTicks >= WindupTicks)
		{
			SetGlow(0.f);
			RecoverOverrideTicks = -1;
			BP_OnRelease(CurrentAttack);
			if (bRiposte || OnRelease(CurrentAttack))
			{
				Enter(EBSBossState::Active);
			}
			else if (State == EBSBossState::Windup)
			{
				EndAttack();
			}
		}
		break;
	}
	case EBSBossState::Active:
		if (!bRiposte)
		{
			Desired = ActiveTick(Dt);
		}
		else if (!Barrages.ContainsByPredicate([](const FBSBossBarrage& B) { return B.bScripted; }))
		{
			FinishActive(OnRiposteDone(CurrentAttack));
		}
		break;
	case EBSBossState::Recover:
	{
		int32 Rec = RecoverOverrideTicks;
		if (Rec < 0)
		{
			Rec = BSBossRules::RecoverTicks(AttackCfg.Recover, Phases.Phase, Common.PhaseRecoverMult);
		}
		if (StateTicks >= Rec)
		{
			Enter(EBSBossState::Choose);
		}
		break;
	}
	case EBSBossState::Dead:
		return;
	}
	DesiredVelocity = BossBaseFlat(Desired);
	bStepHeroesValid = false;
}

FVector ABSBossBase::IdleMove(const FVector& ToTarget, float DistCm)
{
	return ToTarget / FMath::Max(DistCm, 1.f) * MoveSpeedCm;
}

AActor* ABSBossBase::HuggingHero() const
{
	const TArray<AActor*> Heroes = LivingHeroes();
	TArray<FVector> Places;
	TArray<float> Radii;
	for (const AActor* Hero : Heroes)
	{
		Places.Add(Hero->GetActorLocation());
		Radii.Add(HeroRadius(Hero));
	}
	const int32 Index = BSBossRiposteRules::NearestWithin(Places, Radii, GetActorLocation(), GetCapsuleComponent()->GetScaledCapsuleRadius() + BSUnits::Meters(Patience.GapM));
	return Index >= 0 ? Heroes[Index] : nullptr;
}

bool ABSBossBase::MayRiposte(EBSBossRiposte Kind) const
{
	if (Kind == EBSBossRiposte::Contact)
	{
		return HuggingHero() != nullptr;
	}
	const FVector Here = GetActorLocation();
	for (const AActor* Hero : LivingHeroes())
	{
		const FVector At = Hero->GetActorLocation();
		if (Kind == EBSBossRiposte::Rear && BSBossRiposteRules::IsBehind(At, Here, Forward(), Patience.RearDeg, BSUnits::Meters(Patience.RearReachM)))
		{
			return true;
		}
	}
	return false;
}

FName ABSBossBase::PickAttack(float DistM)
{
	if (!NextAttack.IsNone())
	{
		const FName Forced = NextAttack;
		NextAttack = NAME_None;
		if (HasAttack(Forced))
		{
			Selector.Record(Forced);
			return Forced;
		}
	}
	const TArray<FBSBossHabit>* Known = TargetHabits();
	return BSBossRiposteRules::Pick(Selector, Rng, Phases.Phase, DistM, Boss.Attacks, Patience.IsOut(),
		[this, DistM](FName Attack) { return CanUseAttack(Attack, DistM); },
		[this](EBSBossRiposte Kind) { return MayRiposte(Kind); },
		[this, Known](FName Attack) { return Known ? static_cast<float>(FBSBossAdaptive::WeightMult(*Known, Counters, Attack)) : 1.f; });
}

void ABSBossBase::ChooseAttack(float DistM)
{
	const TArray<FBSBossHabit>* Known = TargetHabits();
	const FName Id = PickAttack(DistM);
	CurrentAttack = NAME_None;
	if (Id.IsNone())
	{
		return;
	}
	if (UBSBossObserver* Observer = Known ? UBSBossObserver::Of(this) : nullptr)
	{
		// Le contre d'une habitude sort : le boss le dit, une seule fois par habitude
		for (const FBSBossHabit& H : *Known)
		{
			if (H.Force > 0.0 && Counters.Of(H.Habit) == Id) { Observer->Announce(Observer->SlotOf(GetTarget()), H.Habit, Boss.Id, Boss.Name); }
		}
	}
	// Le tirage a déjà enregistré l'attaque dans l'historique du sélecteur.
	StartAttack(Id, Boss.Attacks.FindChecked(Id));
}

void ABSBossBase::StartAttack(FName Id, const FBSBossAttackData& Cfg)
{
	CurrentAttack = StartedAttack = Id;
	AttackCfg = Cfg;
	WindupTicks = BSBossRules::TelegraphTicks(AttackCfg.Windup, Common.MinTelegraph);
	const EBSBossRiposte Kind = BSBossRiposteRules::KindOf(AttackCfg);
	if (Kind != EBSBossRiposte::None)
	{
		Patience.Reset();
	}
	// Dans le dos, il ne se retourne pas : c'est ce qui rend le dos lisible. Au contact, sa suite part du côté du héros qui le
	// colle (à plusieurs, ce n'est pas toujours sa cible)
	const AActor* Hugger = Kind == EBSBossRiposte::Contact ? HuggingHero() : nullptr;
	const FVector To = Hugger ? BossBaseFlat(Hugger->GetActorLocation() - GetActorLocation()) : TargetOffset();
	RiposteFacing = Kind == EBSBossRiposte::Contact && To.SizeSquared() > 1.f ? To.GetSafeNormal() : Forward();
	const TArray<FBSBossStrike> Strikes = Kind == EBSBossRiposte::None ? TArray<FBSBossStrike>()
		: BSBossRiposteRules::Read(AttackCfg, FeetLocation(), RiposteFacing);
	bRiposte = Strikes.Num() > 0;
	if (bRiposte)
	{
		ClearZones();
		Barrages.Add(FBSBossBarrage(Id, Strikes, BSUnits::Ticks(WindupTicks), Common.MinTelegraph, true));
		OnRiposteStart(Id);
	}
	else
	{
		OnWindupStart(Id);
	}
	BP_OnWindup(Id, BSUnits::Ticks(WindupTicks));
	Enter(EBSBossState::Windup);
}

// --- Suites de coups ------------------------------------------------------------------------------------------------

void ABSBossBase::TickPatience(float Dt)
{
	Pincer.Tick(Dt);
	if (Patience.IsOn() && State != EBSBossState::Intro && State != EBSBossState::Transition && State != EBSBossState::Stunned)
	{
		Patience.Tick(MayRiposte(EBSBossRiposte::Contact), Dt);
	}
}

void ABSBossBase::StartMemory(FName Attack, const TArray<FBSBossStrike>& Strikes)
{
	if (Strikes.Num() > 0 && HasAttack(Attack))
	{
		Barrages.Add(FBSBossBarrage(Attack, Strikes, 0.f, Common.MinTelegraph, false));
	}
}

void ABSBossBase::BreakOpen(float Seconds)
{
	CleanupEffects();
	ClearZones();
	DropBarrages();
	SetGlow(0.f);
	RecoverOverrideTicks = BSBossRules::ToTicks(Seconds);
	Enter(EBSBossState::Recover);
}

void ABSBossBase::DropBarrages()
{
	Barrages.Reset();
	Zones.RemoveAll([](const FBSBossZone& Z) { return Z.bOwnClock; });
}

void ABSBossBase::TickBarrages(float Dt)
{
	for (int32 b = 0; b < Barrages.Num(); ++b)
	{
		TArray<int32> Shown;
		TArray<int32> Landed;
		Barrages[b].Advance(Dt, Shown, Landed);
		for (const int32 i : Shown)
		{
			const FBSBossStrike& S = Barrages[b].Strikes[i];
			const FName Attack = Barrages[b].Attack;
			const FBSBossAttackData* Cfg = Boss.Attacks.Find(Attack);
			const FLinearColor* Own = Cfg ? Cfg->Colors.Find(TEXT("color")) : nullptr;
			const int32 Id = AddZone(static_cast<EBSBossZoneShape>(S.Shape), S.Center, S.Dir, S.SizeA, S.SizeB, Own ? *Own : TelegraphColor, Attack);
			Zones.Last().bOwnClock = true;
			Barrages[b].ZoneIds[i] = Id;
		}
		for (int32 i = 0; i < Barrages[b].ZoneIds.Num(); ++i)
		{
			const int32 ZoneId = Barrages[b].ZoneIds[i];
			if (FBSBossZone* Zone = ZoneId > 0 ? Zones.FindByPredicate([ZoneId](const FBSBossZone& Z) { return Z.Id == ZoneId; }) : nullptr)
			{
				Zone->Progress = Barrages[b].Progress(i);
			}
		}
		TArray<AActor*> Struck; // deux jets qui se croisent au même instant : un seul coup par héros
		for (const int32 i : Landed)
		{
			LandStrike(Barrages[b], i, i == Landed[0], Struck);
			// Un coup renvoyé par un héros a pu l'étourdir, changer sa phase ou le tuer : les suites sont déjà coupées
			if (!Barrages.IsValidIndex(b))
			{
				return;
			}
		}
	}
	Barrages.RemoveAll([](const FBSBossBarrage& B) { return B.IsDone(); });
}

float ABSBossBase::OptionalNumber(FName Attack, FName Key, float Default) const
{
	const FBSBossAttackData* Cfg = Boss.Attacks.Find(Attack);
	return Cfg ? Cfg->GetNumber(Key, Default) : Default;
}

FName ABSBossBase::AttackText(FName Attack, FName Key) const
{
	const FBSBossAttackData* Cfg = Boss.Attacks.Find(Attack);
	const FString* Found = Cfg ? Cfg->Strings.Find(Key) : nullptr;
	return Found && !Found->IsEmpty() ? FName(**Found) : NAME_None;
}

void ABSBossBase::LandStrike(FBSBossBarrage& Barrage, int32 Index, bool bLoud, TArray<AActor*>& Struck)
{
	const FBSBossBarrage Now = Barrage; // copie : les coups peuvent couper les suites
	const FBSBossStrike& S = Now.Strikes[Index];
	const int32 ZoneId = Now.ZoneIds[Index];
	Zones.RemoveAll([ZoneId](const FBSBossZone& Z) { return Z.Id == ZoneId; });
	const float FloorTop = static_cast<float>(FeetLocation().Z) + DiscHeightCm;
	const auto Under = [S, FloorTop](const AActor& Hero) { return HeroFeet(&Hero).Z <= FloorTop && S.Hits(Hero.GetActorLocation(), HeroRadius(&Hero)); };
	const FName Tag = AttackText(Now.Attack, TEXT("tag"));
	const float Damage = BossDamage(AttackNumber(Now.Attack, TEXT("damage"), 20.f));
	{
		const FBSNetFixedZone Zone(Under); // coop : un invité sorti à temps n'est pas blessé
		const TArray<AActor*> Heroes = LivingHeroes();
		for (AActor* Hero : Heroes)
		{
			if (!Struck.Contains(Hero) && Under(*Hero))
			{
				Struck.Add(Hero);
				HitHero(Hero, Damage, AttackNumber(Now.Attack, TEXT("knockback"), 8.f), GetActorLocation(), true, Tag.IsNone() ? Now.Attack : Tag,
					AttackText(Now.Attack, TEXT("damage_type")));
			}
		}
	}
	// Effet à la taille exacte de la zone, rejoué chez les invités (BSNetBossStrikes)
	const FName Shown = bLoud ? Now.Attack : FName(*(Now.Attack.ToString() + TEXT("_quiet")));
	if (S.Shape == FBSBossStrike::EShape::Corridor)
	{
		ABSVfxWorld::PressSlam(this, S.Center, S.Dir, S.SizeA, S.SizeB, Shown);
	}
	else
	{
		const float Radius = S.Shape == FBSBossStrike::EShape::Annulus ? S.SizeB : S.SizeA;
		BP_OnImpact(Shown, S.Center, Radius);
		ABSVfxWorld::BossImpact(this, Shown, S.Center, Radius, S.Shape == FBSBossStrike::EShape::Annulus ? S.SizeA : 0.f);
	}
	if (!IsDead())
	{
		OnStrikeLanded(Now, S, bLoud);
	}
}

bool ABSBossBase::ChainOn()
{
	const FName Wanted = bChains ? AttackText(StartedAttack, TEXT("chain_to")) : NAME_None;
	const FName Next = Wanted.IsNone() ? NAME_None : BSBossRiposteRules::ChainTo(Boss.Attacks, Wanted, [this](EBSBossRiposte Kind) { return MayRiposte(Kind); });
	if (Next.IsNone() || !HasAttack(Next) || !HasTarget() || Phases.Phase < FMath::RoundToInt(AttackCfg.GetNumber(TEXT("chain_min_phase"), 1.f)))
	{
		return false;
	}
	BeginAttack(Next);
	return true;
}

void ABSBossBase::FreezeHabits()
{
	const UBSBossObserver* Observer = UBSBossObserver::Of(this);
	Counters = Observer ? Observer->CountersOf(Boss.Id) : FBSBossCounters();
	Habits.Reset();
	if (Observer && Counters.HasAny()) { Habits = Observer->Profiles(); }
}

const TArray<FBSBossHabit>* ABSBossBase::TargetHabits() const
{
	const UBSBossObserver* Observer = Habits.Num() > 0 ? UBSBossObserver::Of(this) : nullptr;
	return Observer ? Habits.Find(Observer->SlotOf(GetTarget())) : nullptr;
}

void ABSBossBase::BeginAttack(FName Id)
{
	const FBSBossAttackData* Cfg = Boss.Attacks.Find(Id);
	if (!Cfg)
	{
		FinishActive();
		return;
	}
	Selector.Record(Id);
	StartAttack(Id, *Cfg);
}

void ABSBossBase::FinishActive(float RecoverOverrideS)
{
	RecoverOverrideTicks = RecoverOverrideS >= 0.f ? BSBossRules::ToTicks(RecoverOverrideS) : -1;
	EndAttack();
}

void ABSBossBase::EndAttack()
{
	if (ChainOn())
	{
		return;
	}
	Enter(EBSBossState::Recover);
}

void ABSBossBase::Enter(EBSBossState NewState)
{
	State = NewState;
	StateTicks = 0;
	bRising = false;
	if (NewState != EBSBossState::Windup)
	{
		SetGlow(0.f);
		WindupAmount = 0.f;
	}
	if (NewState == EBSBossState::Choose || NewState == EBSBossState::Reposition)
	{
		CurrentAttack = NAME_None;
	}
	BP_OnStateChanged(NewState);
	if (NewState == EBSBossState::Intro)
	{
		BP_OnIntro(IntroSeconds());
	}
}

float ABSBossBase::AttackNumber(FName Attack, FName Key, float Default) const
{
	const FBSBossAttackData* Cfg = Boss.Attacks.Find(Attack);
	const float* Found = Cfg ? Cfg->Numbers.Find(Key) : nullptr;
	if (Found)
	{
		return *Found;
	}
	// Clé absente (faute de frappe, ou valeur à ajouter dans bosses.json) : signalée une fois, jamais en silence.
	const FString Where = FString::Printf(TEXT("%s > attacks > %s > %s"), *Boss.Id.ToString(), *Attack.ToString(), *Key.ToString());
	if (!ReportedKeys.Contains(Where))
	{
		ReportedKeys.Add(Where);
		UE_LOG(LogBestSlayer, Warning, TEXT("bosses.json : %s absent, repli sur %g"), *Where, Default);
	}
	return Default;
}

float ABSBossBase::BossDamage(float Base) const
{
	return BSBossRules::ScaledDamage(Base, Boss.DamageMult, DamageScale, 1.f);
}

// --- Dégâts reçus, phases, déséquilibre ----------------------------------------------------------------------------

int32 ABSBossBase::ReceiveHeroHit(const FBSHitPacket& Packet)
{
	if (!CanReceiveHeroHit())
	{
		return 0;
	}
	// F1 (combat_math.gd) ; recul ignoré : knockback_resist 1 pour les boss (boss_base.gd). From est en m.
	const int32 Final = BSCombatMath::ResolveDamage(Packet.BaseDamage, Packet.DamageStat, Packet.bCrit, Packet.CritDamage, 0.f, 0.f, Packet.bPhysical);
	return FMath::RoundToInt(ApplyResolvedHit(static_cast<float>(Final), Packet.From * BSUnits::CmPerMeter, BSBossHitTag::Of(Packet.TagName, Packet.Tag), Packet.Source.Get()));
}

float ABSBossBase::ApplyResolvedHit(float Damage, const FVector& From, FName Tag, AActor* Source)
{
	if (IsInvulnerableNow() || Damage <= 0.f)
	{
		return 0.f;
	}
	Damage *= IncomingMultiplier();
	// Déséquilibre d'abord : un coup qui remplit la jauge ET atteint un seuil étourdit, puis la phase change après.
	const bool bBack = FBSBossStagger::IsBackHit(Forward(), GetActorLocation(), From, Stagger.GetBackAngleDeg());
	if (Stagger.AddHit(Tag.IsNone() ? FName(TEXT("normal")) : Tag, bBack))
	{
		FallStunned();
	}
	EmitStagger();
	const float Applied = LoseHealth(Damage, From, Tag, Source, bBack);
	// Étourdi, un coup de la touche d'attaque porté d'assez près devient l'exécution. Elle part au pas suivant : le kit qui
	// vient de frapper finit d'abord son propre pas
	if (State == EBSBossState::Stunned && ExecutionRules && !Challenger.IsValid() && ABSEnemyBase::IsHero(Source))
	{
		const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Source);
		if (Rig && Execution.Accepts(*ExecutionRules, Rig->HeroId, Tag, GapTo(*Source) / BSUnits::CmPerMeter)) { Challenger = Source; }
	}
	return Applied;
}

float ABSBossBase::LoseHealth(float Damage, const FVector& From, FName Tag, AActor* Source, bool bBack)
{
	// Pas de saut de phase : les PV s'arrêtent au seuil, le reste du coup est perdu.
	const float NextT = Phases.NextThresholdHP(MaxHealth);
	const float Applied = Phases.ClampDamage(Health, MaxHealth, Damage);
	Health -= Applied;
	if (ABSEnemyBase::IsHero(Source))
	{
		TargetPicker.Cfg = Common.Targeting;
		TargetPicker.RecordHit(Source->GetUniqueID(), BossClock(), Damage);
	}
	if (Armor.Record(Applied, MaxHealth))
	{
		BP_OnArmorTier(Armor.Tier);
	}
	BP_OnDamaged(Applied, From, Tag, bBack, Applied + KINDA_SMALL_NUMBER < Damage);
	if (Health <= 0.f)
	{
		Health = 0.f;
		OnBossHealthChanged.Broadcast(0.f, MaxHealth);
		Die(Source);
		return Applied;
	}
	// Pendant l'Étourdi, un changement en attente reste unique, joué à la fin de l'Étourdi.
	if (Phases.Reached(Health, MaxHealth))
	{
		Health = NextT;
		if (State == EBSBossState::Stunned)
		{
			Phases.bPending = true;
		}
		else if (State != EBSBossState::Transition)
		{
			StartPhaseChange();
		}
	}
	OnBossHealthChanged.Broadcast(Health, MaxHealth);
	const bool bBusy = State == EBSBossState::Choose || State == EBSBossState::Reposition || State == EBSBossState::Windup || State == EBSBossState::Active;
	if (bBusy && ABSEnemyBase::IsHero(Source))
	{
		OnHeroHit(Source, Applied, Tag);
		if (Pincer.Hit(static_cast<int32>(Source->GetUniqueID() & 0x7fffffff), GetActorLocation(), Source->GetActorLocation()))
		{
			OnPincer();
		}
	}
	return Applied;
}

// --- Étourdissement et exécution --------------------------------------------------------------------------------------

void ABSBossBase::FallStunned()
{
	CleanupEffects();
	ClearZones();
	DropBarrages();
	Enter(EBSBossState::Stunned);
	Challenger.Reset();
	if (bRareStagger && ExecutionRules) { Execution.StunBegan(*ExecutionRules); }
	OnStaggered.Broadcast();
}

float ABSBossBase::GapTo(const AActor& Hero) const
{
	return static_cast<float>(FVector::Dist2D(GetActorLocation(), Hero.GetActorLocation())) - GetCapsuleComponent()->GetScaledCapsuleRadius() - HeroRadius(&Hero);
}

void ABSBossBase::StepExecution(float Dt)
{
	if (RecoilTicksLeft > 0)
	{
		--RecoilTicksLeft;
		AddActorWorldOffset(RecoilStep, true); // balayé : un mur l'arrête
	}
	if (!ExecutionRules)
	{
		return;
	}
	AActor* Ready = Challenger.Get();
	Challenger.Reset();
	if (Ready && State == EBSBossState::Stunned) { BeginExecution(*Ready); }
	AActor* Hero = Executioner.Get();
	const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Hero);
	if (Execution.IsPlaying() && (State != EBSBossState::Stunned || !Rig || Rig->IsDead()))
	{
		CancelExecution();
		return;
	}
	if (Execution.GetStep() == EBSExecutionStep::Rush && RushTicksLeft > 0)
	{
		const FBSExecutionGesture* Gesture = ExecutionRules->Of(Rig->HeroId);
		const float Left = GapTo(*Hero) - BSUnits::Meters(Gesture ? Gesture->StandM : 0.f);
		if (Left > 0.f)
		{
			// Droit sur lui, balayé : ni mur ni caisse ne se traverse, et personne n'est repoussé s'il est déjà plus près
			Hero->AddActorWorldOffset(BossBaseFlat(GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal() * (Left / static_cast<float>(RushTicksLeft)), true);
		}
		--RushTicksLeft;
	}
	const EBSExecutionBeat Beat = Execution.Tick();
	if (Beat == EBSExecutionBeat::Blow) { StrikeExecution(); }
	else if (Beat == EBSExecutionBeat::Over) { ReleaseExecutioner(); }
}

void ABSBossBase::BeginExecution(AActor& Hero)
{
	UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(&Hero);
	if (!Rig || Rig->IsDead() || !Execution.Begin(*ExecutionRules, Rig->HeroId))
	{
		return;
	}
	const FBSExecutionGesture& Gesture = *ExecutionRules->Of(Rig->HeroId);
	Executioner = &Hero;
	RushTicksLeft = BSBossRules::ToTicks(Gesture.RushS);
	Rig->HoldForGesture(Gesture.EndS);
	// À genoux jusqu'au bout du geste, puis un souffle : ni relevé sous la lame, ni étourdi plus longtemps que voulu
	Stagger.HoldStun(Execution.TicksLeft() + BSBossRules::ToTicks(ExecutionRules->AfterS));
}

void ABSBossBase::StrikeExecution()
{
	AActor* Hero = Executioner.Get();
	UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Hero);
	if (!Rig)
	{
		return;
	}
	static const FName Tag(TEXT("execution"));
	const FVector From = Hero->GetActorLocation();
	const FVector Away = BossBaseFlat(GetActorLocation() - From).GetSafeNormal();
	RecoilTicksLeft = FMath::Max(BSBossRules::ToTicks(ExecutionRules->RecoilS), 1);
	RecoilStep = Away * (BSUnits::Meters(ExecutionRules->RecoilM) / static_cast<float>(RecoilTicksLeft));
	const float Due = ExecutionRules->HealthShare * MaxHealth * Armor.DamageMult();
	float Applied = LoseHealth(Due, From, Tag, Hero, false);
	// Le seuil de phase l'a coupée : la phase attend la fin de l'étourdissement, le reste du coup passe donc tout de suite
	if (Phases.bPending && Health > 0.f && Due - Applied > 1.f) { Applied += LoseHealth(Due - Applied, From, Tag, Hero, false); }
	FBSMatchHit Hit;
	Hit.Target = this;
	Hit.Damage = FMath::RoundToInt(Applied);
	Hit.bEmpowered = true;
	Hit.Tag = Tag;
	Hit.Direction = Away;
	Rig->Land(Hit);
	// Sa récompense ; la jauge de l'hôte fait foi, l'invité la suit
	if (FBSUltimateGauge* Gauge = Rig->MutableGauge()) { Gauge->Add(ExecutionRules->UltShare * Gauge->MaxCharge); }
}

void ABSBossBase::CancelExecution()
{
	Challenger.Reset();
	Execution.Cancel();
	ReleaseExecutioner();
}

void ABSBossBase::ReleaseExecutioner()
{
	if (UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Executioner.Get())) { Rig->HoldForGesture(0.f); }
	Executioner.Reset();
}

void ABSBossBase::FollowExecution(EBSExecutionStep Told, AActor* Hero)
{
	const bool bWas = Execution.IsPlaying();
	Execution.Follow(Told);
	UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Hero);
	const FBSExecutionGesture* Gesture = Rig && ExecutionRules ? ExecutionRules->Of(Rig->HeroId) : nullptr;
	if (Execution.IsPlaying() && Gesture && !bWas)
	{
		Executioner = Hero;
		Rig->HoldForGesture(Gesture->EndS);
	}
	else if (!Execution.IsPlaying())
	{
		ReleaseExecutioner();
	}
}

void ABSBossBase::StartPhaseChange()
{
	CancelExecution();
	Phases.Advance();
	CleanupEffects();
	ClearZones();
	DropBarrages();
	Enter(EBSBossState::Transition);
	Shake(0.8f);
	PushTicksLeft = BSBossRules::ToTicks(Common.PhaseChange.FindRef(TEXT("push_time")));
	BP_OnPhasePush(BSUnits::Meters(Common.PhaseChange.FindRef(TEXT("push_radius"))));
	FreezeHabits(); // le boss relit le joueur à chaque phase : changer de jeu le déjoue
	OnPhaseEntered(Phases.Phase);
	OnBossPhaseChanged.Broadcast(Phases.Phase);
}

void ABSBossBase::TickPhaseTimer()
{
	// Boss final (bosses.json > <boss> > phase_timer, final_only) : après PhaseTimerSeconds de combat actif par phase,
	// la phase suivante démarre même si les PV n'ont pas atteint le seuil. Le changement attend un état sûr.
	if (!bFinalBoss || !bAllowPhaseTimer || !Boss.bPhaseTimer || IsDead())
	{
		return;
	}
	if (State == EBSBossState::Intro || State == EBSBossState::Transition || State == EBSBossState::Stunned)
	{
		return;
	}
	++FightTicks;
	if (State != EBSBossState::Choose && State != EBSBossState::Reposition && State != EBSBossState::Recover)
	{
		return;
	}
	if (FBSBossPhases::TimeDue(FightTicks, Phases.Phase, BSBossRules::ToTicks(Boss.PhaseTimerSeconds), Phases.PhaseCount()))
	{
		BP_OnPhaseTimer();
		StartPhaseChange();
	}
}

void ABSBossBase::UpdatePhasePush(float Dt)
{
	if (PushTicksLeft <= 0)
	{
		return;
	}
	--PushTicksLeft;
	// Onde du changement de phase : les héros proches sont repoussés (phase_change > push_radius, push_speed).
	const float Radius = BSUnits::Meters(Common.PhaseChange.FindRef(TEXT("push_radius")));
	const float Speed = BSUnits::Meters(Common.PhaseChange.FindRef(TEXT("push_speed")));
	for (AActor* Hero : LivingHeroes())
	{
		const FVector Away = BossBaseFlat(Hero->GetActorLocation() - GetActorLocation());
		const float D = Away.Size();
		if (D <= Radius && D > 1.f)
		{
			Hero->AddActorWorldOffset(Away / D * Speed * Dt, true);
		}
	}
}

void ABSBossBase::EmitStagger()
{
	const float V = Stagger.GetShown();
	if (!FMath::IsNearlyEqual(V, LastStaggerSent))
	{
		LastStaggerSent = V;
		OnStaggerChanged.Broadcast(V, Stagger.GetThreshold());
	}
}

void ABSBossBase::Die(AActor* Killer)
{
	Vanquisher = Killer;
	CancelExecution();
	CleanupEffects();
	ClearZones();
	DropBarrages();
	for (const FShockwave& W : Waves)
	{
		if (W.bStarted)
		{
			BP_OnShockwaveEnd(W.Id); // l'onde retombe en poussière avec le boss
			ABSVfxWorld::ShockwaveEnd(this, W.Id);
		}
	}
	Waves.Reset();
	State = EBSBossState::Dead;
	DesiredVelocity = FVector::ZeroVector;
	GetCharacterMovement()->StopMovementImmediately();
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	SetGlow(0.f);
	BP_OnStateChanged(State);
	BP_OnDeath();
	OnBossDied.Broadcast();
}

// --- Cible et déplacements ------------------------------------------------------------------------------------------

void ABSBossBase::AcquireTarget()
{
	TArray<AActor*> Heroes;
	TArray<FBSTargetCandidate> Candidates;
	BSEnemyWorld::GatherTargets(*this, Heroes, Candidates);
	TargetPicker.Cfg = Common.Targeting;
	const int64 Chosen = TargetPicker.Pick(Candidates, BossClock());
	const int32 Index = Candidates.IndexOfByPredicate([Chosen](const FBSTargetCandidate& Candidate) { return Candidate.Key == Chosen; });
	Target = Index == INDEX_NONE ? nullptr : Heroes[Index];
}

bool ABSBossBase::IsTargetLocked() const
{
	return (Common.Targeting.bLockWindup && State == EBSBossState::Windup) || (Common.Targeting.bLockActive && State == EBSBossState::Active);
}

TArray<AActor*> ABSBossBase::LivingHeroes() const
{
	if (bStepHeroesValid)
	{
		return StepHeroes;
	}
	TArray<AActor*>& Out = StepHeroes;
	Out.Reset();
	bStepHeroesValid = State != EBSBossState::Dead;
	BSHeroRoster::ForEach(*this, [&Out](APawn& Pawn) { Out.Add(&Pawn); });
	return Out;
}

bool ABSBossBase::HasTarget() const
{
	if (!Target.IsValid())
	{
		return false;
	}
	const IBSHeroDamageable* Hero = Cast<IBSHeroDamageable>(Target.Get());
	return !Hero || Hero->IsTargetable();
}

FVector ABSBossBase::TargetOffset() const
{
	return HasTarget() ? BossBaseFlat(Target->GetActorLocation() - GetActorLocation()) : FVector::ZeroVector;
}

void ABSBossBase::Face(const FVector& Dir, float Dt)
{
	const FVector D = BossBaseFlat(Dir);
	if (D.SizeSquared() < 1.f)
	{
		return;
	}
	const float Alpha = 1.f - FMath::Exp(-TurnSpeed * Dt);
	FRotator R = GetActorRotation();
	R.Yaw += FMath::FindDeltaAngleDegrees(R.Yaw, D.Rotation().Yaw) * Alpha;
	SetActorRotation(R);
}

FVector ABSBossBase::Forward() const
{
	return BossBaseFlat(GetActorForwardVector()).GetSafeNormal();
}

FVector ABSBossBase::FeetLocation() const
{
	return GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

FVector ABSBossBase::HeroFeet(const AActor* Hero)
{
	if (const ACharacter* C = Cast<ACharacter>(Hero))
	{
		return C->GetActorLocation() - FVector(0.f, 0.f, C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	}
	return Hero ? Hero->GetActorLocation() : FVector::ZeroVector;
}

float ABSBossBase::HeroRadius(const AActor* Hero)
{
	if (const ACharacter* C = Cast<ACharacter>(Hero))
	{
		return C->GetCapsuleComponent()->GetScaledCapsuleRadius();
	}
	return 40.f;
}

// --- Coups sur les héros --------------------------------------------------------------------------------------------

float ABSBossBase::HitHero(AActor* Hero, float Damage, float KnockbackMS, const FVector& From, bool bArea, FName Tag, FName DamageType, bool bSoft)
{
	if (!Hero || Damage <= 0.f)
	{
		return 0.f;
	}
	if (bArea && !bSoft && BSEnemyWorld::CoveredFromArea(GetWorld(), Common.AreaCover, Tag, From, HeroFeet(Hero)))
	{
		return 0.f; // à l'abri derrière le décor
	}
	if (IBSHeroDamageable* Damageable = Cast<IBSHeroDamageable>(Hero))
	{
		FBSEnemyHitPacket Packet;
		const UBSMatchHeroRig* Rig = HitCapShare > 0.f && !bSoft ? Hero->FindComponentByClass<UBSMatchHeroRig>() : nullptr;
		Packet.Damage = Rig ? BSBossRiposteRules::Capped(Damage, Rig->GetMaxHealth(), HitCapShare) : Damage;
		Packet.Knockback = BSUnits::Meters(KnockbackMS);
		Packet.From = From;
		Packet.DamageType = DamageType;
		Packet.bArea = bArea;
		Packet.bSoft = bSoft;
		Packet.Tag = Tag;
		Packet.Source = this;
		return Damageable->ReceiveEnemyHit(Packet);
	}
	// Le héros doit implémenter IBSHeroDamageable en C++ (ABSHeroCharacter, branche du combat) : pas de repli silencieux.
	// Signalé une fois par boss, pas à chaque pas.
	if (!ReportedKeys.Contains(TEXT("#IBSHeroDamageable")))
	{
		ReportedKeys.Add(TEXT("#IBSHeroDamageable"));
		UE_LOG(LogBestSlayer, Error, TEXT("%s : %s n'implémente pas IBSHeroDamageable, coups ignorés"), *GetName(), *GetNameSafe(Hero));
	}
	return 0.f;
}

TArray<AActor*> ABSBossBase::HeroesInDisc(const FVector& Center, float RadiusCm) const
{
	TArray<AActor*> Out;
	for (AActor* Hero : LivingHeroes())
	{
		if (FVector::Dist2D(Hero->GetActorLocation(), Center) <= RadiusCm + HeroRadius(Hero) && HeroFeet(Hero).Z <= Center.Z + DiscHeightCm)
		{
			Out.Add(Hero);
		}
	}
	return Out;
}

void ABSBossBase::GroundImpact(const FVector& Center, float RadiusCm, float Damage, float KnockbackMS, FName Tag, FName Feel)
{
	{
		const FBSNetFixedZone Zone(Center, RadiusCm); // coop : un invité sorti à temps n'est pas blessé
		for (AActor* Hero : HeroesInDisc(Center, RadiusCm))
		{
			HitHero(Hero, Damage, KnockbackMS, Center, true, Tag);
		}
	}
	// Impact à la taille EXACTE de la zone qui frappe (audit des ondes 2026-12-13 P0-1).
	BP_OnImpact(Feel, Center, RadiusCm);
	ABSVfxWorld::BossImpact(this, Feel, Center, RadiusCm);
}

void ABSBossBase::SpawnShockwave(const FVector& Center, float R0M, float R1M, float DurS, float WidthM, float Damage, float JumpM, FName Feel, float DelayS)
{
	FShockwave& W = Waves.AddDefaulted_GetRef();
	W.Center = FVector(Center.X, Center.Y, FeetLocation().Z);
	W.T = -DelayS;
	W.R0 = R0M;
	W.R1 = R1M;
	W.Dur = FMath::Max(DurS, 0.01f);
	W.Width = WidthM;
	W.Damage = Damage;
	W.Jump = JumpM;
	W.Feel = Feel;
	W.Id = NextWaveId++;
}

void ABSBossBase::UpdateShockwaves(float Dt)
{
	for (int32 i = Waves.Num() - 1; i >= 0; --i)
	{
		FShockwave& W = Waves[i];
		W.T += Dt;
		if (W.T < 0.f)
		{
			continue;
		}
		if (!W.bStarted)
		{
			W.bStarted = true;
			// Crête un peu sous la hauteur de saut qui l'évite (boss_base.gd : jump × 0,9).
			BP_OnShockwave(W.Id, W.Feel, W.Center, BSUnits::Meters(W.R0), BSUnits::Meters(W.R1), W.Dur, BSUnits::Meters(W.Width),
				BSUnits::Meters(W.Jump * 0.9f));
			ABSVfxWorld::Shockwave(this, W.Id, W.Center, BSUnits::Meters(W.R0), BSUnits::Meters(W.R1), W.Dur, BSUnits::Meters(W.Width),
				BSUnits::Meters(W.Jump * 0.9f), W.Feel);
			if (UBSAudioSubsystem::ShockwaveSounds(this, W.Feel))
			{
				ABSVfxWorld::BossFeel(this, W.Feel, W.Center);   // `boss_base.gd` : ressenti de l'onde à son départ
			}
		}
		const float K = FMath::Clamp(W.T / W.Dur, 0.f, 1.f);
		const float Radius = FMath::Lerp(W.R0, W.R1, K);
		for (AActor* Hero : LivingHeroes())
		{
			if (W.Hit.Contains(Hero))
			{
				continue;
			}
			const float FlatM = (FVector::Dist2D(Hero->GetActorLocation(), W.Center)) / BSUnits::CmPerMeter;
			const float HeightM = (HeroFeet(Hero).Z - W.Center.Z) / BSUnits::CmPerMeter;
			// Centre du héros contre la bande montrée (boss_base.gd) : on n'est jamais touché par une vague déjà passée.
			const float HalfW = W.Width * 0.5f;
			if (BSBossRules::RingHits(FlatM, Radius, HalfW, HeightM, W.Jump))
			{
				const bool bLanded = HitHero(Hero, W.Damage, ShockwaveKnockbackMS, W.Center, true, TEXT("shockwave")) > 0.f;
				// Une riposte peut tuer le boss dans ce coup : Die() vide Waves, W ne vaut plus rien
				if (State == EBSBossState::Dead || !Waves.IsValidIndex(i))
				{
					return;
				}
				if (bLanded)
				{
					Waves[i].Hit.Add(Hero);
				}
			}
		}
		if (W.T >= W.Dur)
		{
			BP_OnShockwaveEnd(W.Id);
			ABSVfxWorld::ShockwaveEnd(this, W.Id);
			Waves.RemoveAt(i);
		}
	}
}

// --- Zones au sol ---------------------------------------------------------------------------------------------------

int32 ABSBossBase::AddZone(EBSBossZoneShape Shape, const FVector& Center, const FVector& Dir, float SizeA, float SizeB, const FLinearColor& Color, FName AttackTag)
{
	FBSBossZone& Z = Zones.AddDefaulted_GetRef();
	Z.Id = NextZoneId++;
	Z.Attack = AttackTag.IsNone() ? CurrentAttack : AttackTag;
	Z.EdgeSeed = static_cast<int32>(HashCombine(GetTypeHash(Z.Id), GetTypeHash(AISeed))); // hors du flux de jeu
	Z.Shape = Shape;
	Z.Center = FVector(Center.X, Center.Y, FeetLocation().Z);
	Z.Direction = BossBaseFlat(Dir).GetSafeNormal();
	Z.SizeA = SizeA;
	Z.SizeB = SizeB;
	Z.Color = Color;
	BP_OnZoneAdded(Z);
	return Z.Id;
}

int32 ABSBossBase::AddSweep(const FVector& From, const FVector& Dir, float LengthCm, float RadiusCm, const FLinearColor& Color)
{
	return AddZone(EBSBossZoneShape::Sweep, From, Dir, LengthCm, 2.f * (RadiusCm + HeroRadius(GetTarget())), Color);
}

void ABSBossBase::MoveZone(int32 Id, const FVector& Center)
{
	for (FBSBossZone& Z : Zones)
	{
		if (Z.Id == Id)
		{
			Z.Center = FVector(Center.X, Center.Y, Z.Center.Z);
			BP_OnZoneMoved(Id, Z.Center);
		}
	}
}

void ABSBossBase::SetZonesProgress(float Progress)
{
	BSBossZoneRules::Fill(Zones, Progress);
}

void ABSBossBase::ClearZones()
{
	if (BSBossZoneRules::Clear(Zones))
	{
		BP_OnZonesCleared();
	}
}

void ABSBossBase::HoldZone(int32 Id)
{
	BSBossZoneRules::Hold(Zones, Id);
}

void ABSBossBase::DropZone(int32 Id)
{
	BSBossZoneRules::Drop(Zones, Id);
}

void ABSBossBase::LightGroundCalls()
{
	const bool bOther = State == EBSBossState::Windup || (GlowProgress > 0.f && GlowAttack.IsNone());
	if (bOther || IsDead())
	{
		return; // sa préparation, ou un coup enchaîné, garde la lumière
	}
	const FBSBossZone* Lead = nullptr;
	for (const FBSBossZone& Zone : Zones)
	{
		const FBSBossAttackData* Cfg = Boss.Attacks.Find(Zone.Attack);
		if (Cfg && BSBossRiposteRules::KindOf(*Cfg) != EBSBossRiposte::None && (!Lead || Zone.Progress > Lead->Progress)) { Lead = &Zone; }
	}
	if (Lead) { SetGlow(FMath::Min(Lead->Progress * GlowRamp, 1.f), Lead->Progress, Lead->Attack); }
	else if (!GlowAttack.IsNone()) { SetGlow(0.f); }
}

void ABSBossBase::SetGlow(float Amount, float Progress, FName For)
{
	GlowAttack = Amount > 0.f ? For : NAME_None;
	GlowProgress = Amount > 0.f ? FMath::Clamp(Progress < 0.f ? Amount : Progress, 0.f, 1.f) : 0.f;
	if (OverlayInstance)
	{
		OverlayInstance->SetScalarParameterValue(TEXT("Intensity"), Amount);
	}
}
