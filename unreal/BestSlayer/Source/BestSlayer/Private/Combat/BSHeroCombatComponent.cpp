#include "Combat/BSHeroCombatComponent.h"

#include "BestSlayer.h"
#include "Combat/BSCombatDataLoader.h"
#include "Combat/BSCombatMath.h"
#include "Combat/BSHitGeometry.h"
#include "Hero/Common/BSHeroStepProbe.h"
#include "Combat/BSHittable.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/DamageEvents.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Common/BSHeroStats.h"

namespace
{
	constexpr double SimStep = 1.0 / 60.0;
	/** Au-delà, l'image a trop traîné : on ne rattrape pas plus de 15 ticks (évite la spirale). */
	constexpr double MaxCatchUp = 0.25;
	constexpr float Cm = 100.f;
	/** Appui vers le bas du kick d'un coup droit devant (`camera_kick_model.gd > screen_dir`, codé en dur côté Godot). */
	constexpr float KickDepthFactor = 0.5f;

	FBSCombatEventInfo ToInfo(const FBSCombatEventData& E)
	{
		FBSCombatEventInfo I;
		I.Kind = static_cast<EBSCombatEventKind>(static_cast<uint8>(E.Type));
		I.Step = E.Step;
		I.bFinisher = E.bFinisher;
		I.bMoulinet = E.bMoulinet;
		I.ActiveIndex = E.ActiveIndex;
		I.ActiveCount = E.ActiveCount;
		I.Direction = E.Dir;
		I.From = E.From * Cm;
		I.To = E.To * Cm;
		I.ReachCm = E.Reach * Cm;
		I.HalfAngleDeg = E.HalfAngleDeg;
		I.PitchDeg = E.PitchDeg;
		I.bDisc = E.bDisc;
		I.bCharge = E.bCharge;
		I.Ratio = E.Ratio;
		return I;
	}
}

void FBSHitstopPresentationTick::ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread,
	const FGraphEventRef& MyCompletionGraphEvent)
{
	if (Target && IsValid(Target))
	{
		Target->UpdateFrozen();
	}
}

UBSHeroCombatComponent::UBSHeroCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	PresentationTick.bCanEverTick = true;
	PresentationTick.bStartWithTickEnabled = true;
	PresentationTick.TickGroup = TG_PostUpdateWork;
}

void UBSHeroCombatComponent::RegisterComponentTickFunctions(bool bRegister)
{
	Super::RegisterComponentTickFunctions(bRegister);
	if (bRegister)
	{
		if (SetupActorComponentTickFunction(&PresentationTick))
		{
			PresentationTick.Target = this;
		}
	}
	else if (PresentationTick.IsTickFunctionRegistered())
	{
		PresentationTick.UnRegisterTickFunction();
	}
}

void UBSHeroCombatComponent::BeginPlay()
{
	Super::BeginPlay();
	Character = Cast<ACharacter>(GetOwner());
	CritStream.Initialize(CritSeed);

	FBSCombatConfig Loaded;
	TArray<FString> Errors;
	if (FBSCombatDataLoader::Load(UBSGameDataSubsystem::ResolveDataDirectory(), HeroId, Loaded, Errors))
	{
		ApplyConfig(Loaded);
	}
	else
	{
		for (const FString& Error : Errors)
		{
			UE_LOG(LogBestSlayer, Error, TEXT("Combat de %s : %s"), *HeroId.ToString(), *Error);
		}
	}
	LoadKit();
}

void UBSHeroCombatComponent::LoadKit()
{
	if (HeroId != TEXT("fantassin"))
	{
		return;
	}
	FBSFlatJson HeroJson, FeedbackJson, LootJson, StatsJson, EnemiesJson;
	TArray<FString> Errors;
	bool bOk = BSFlatJsonLoader::LoadDataFile(TEXT("heroes/fantassin.json"), HeroJson, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), FeedbackJson, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("loot_items.json"), LootJson, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("stats.json"), StatsJson, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("enemies.json"), EnemiesJson, Errors);
	FBSFantassinConfig KitConfig;
	if (bOk && FBSFantassinConfig::Load(HeroJson, FeedbackJson, LootJson, KitConfig, Errors))
	{
		const FBSFlatReader S(StatsJson, TEXT("stats.json"), Errors);
		ChainFree = S.Num(TEXT("damage_chain.free_until"));
		ChainSoftCap = S.Num(TEXT("damage_chain.soft_cap"));
		const FBSFlatReader E(EnemiesJson, TEXT("enemies.json"), Errors);
		Cover.bEnabled = E.OptBool(TEXT("ai.area_cover.enabled"), true);
		Cover.OriginLift = E.Opt(TEXT("ai.area_cover.origin_lift_m"), 0.6f);
		Cover.TargetLift = E.Opt(TEXT("ai.area_cover.target_lift_m"), 0.9f);
		Cover.BossTargetLift = E.Opt(TEXT("ai.area_cover.boss_target_lift_m"), 2.f);
		Cover.MinDistance = E.Opt(TEXT("ai.area_cover.min_distance_m"), 0.5f);
		Cover.ExemptTags = EnemiesJson.Texts(TEXT("ai.area_cover.exempt_tags"));
		Kit.Configure(KitConfig);
		bKitReady = Errors.IsEmpty();
	}
	for (const FString& Error : Errors)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Kit du Fantassin : %s"), *Error);
	}
}

void UBSHeroCombatComponent::ApplyConfig(const FBSCombatConfig& InConfig)
{
	Config = InConfig;
	Combat.Configure(Config);
	Hitstop = FBSHitstopModel(Config.HitstopBudgetMsPerS);
	Hitstop.Tiers = Config.Impact.Tiers;
	Shake.Along = Config.Impact.Along;
	Shake.MaxOffset = Config.ShakeMaxOffset;
	Shake.MaxRollDeg = Config.ShakeMaxRollDeg;
	Shake.Decay = Config.ShakeDecayPerS;
	Kick.InS = Config.KickInS;
	Kick.OutS = Config.KickOutS;
	bConfigured = true;

	// Le héros ne bute que sur le décor, jamais sur un combattant (Godot : masque du décor seul). Les coups cherchent par
	// type d'objet : cette réponse ne les change pas
	if (Character.IsValid() && Character->GetCapsuleComponent())
	{
		Character->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}
	if (bConfigureCharacterMovement && Character.IsValid())
	{
		if (UCharacterMovementComponent* Cmc = Character->GetCharacterMovement())
		{
			// Le combat impose la vitesse à chaque tick : ni freinage ni frottement du moteur, pas de plafond plus bas
			// que le dash, gravité du jeu Godot (9,8 m/s² × gravity_multiplier ; Unreal : 980 cm/s² × GravityScale).
			Cmc->GravityScale = Config.GravityMultiplier;
			Cmc->BrakingDecelerationWalking = 0.f;
			Cmc->BrakingDecelerationFalling = 0.f;
			Cmc->BrakingFrictionFactor = 0.f;
			Cmc->GroundFriction = 0.f;
			Cmc->FallingLateralFriction = 0.f;
			Cmc->AirControl = 0.f;
			Cmc->MaxWalkSpeed = FMath::Max3(Config.DashSpeed, Config.DashAttackStrikeSpeed, Config.ChargeStrikeSpeed) * Cm * 1.5f;
			Cmc->bOrientRotationToMovement = false;
		}
		Character->bUseControllerRotationYaw = false;
	}
	if (Character.IsValid() && Character->GetCharacterMovement())
	{
		// Le mouvement du personnage lit la vitesse imposée par le combat dans la même image
		Character->GetCharacterMovement()->PrimaryComponentTick.AddPrerequisite(this, PrimaryComponentTick);
	}
}

void UBSHeroCombatComponent::RetuneConfig(const FBSCombatConfig& InConfig)
{
	if (!bConfigured)
	{
		ApplyConfig(InConfig);
		return;
	}
	Config = InConfig;
	Combat.Retune(Config);
}

double UBSHeroCombatComponent::NowSeconds() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetRealTimeSeconds() : 0.0;
}

bool UBSHeroCombatComponent::IsHitstopFrozen() const
{
	return Hitstop.IsFrozen(static_cast<int64>(NowSeconds() * 1000.0));
}

void UBSHeroCombatComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bConfigured)
	{
		return;
	}
	// Simulation à pas fixe de 60 Hz, comme le jeu Godot (les durées des JSON sont en ticks)
	Accumulator = FMath::Min(Accumulator + DeltaTime, MaxCatchUp);
	SubTickOffset = FVector::ZeroVector;
	Motion.BeginFrame();
	while (Accumulator >= SimStep)
	{
		StepSimulation();
		Accumulator -= SimStep;
		if (Accumulator >= SimStep)
		{
			// Le tick suivant part de là où celui-ci mène vraiment : l'avance prévue s'arrête au mur, elle aussi
			const FVector Torso = FeetMeters() + FVector(0.0, 0.0, BSHeroStepRule::Chest);
			SubTickOffset = ClipPath(Torso, Torso + SubTickOffset) - Torso;
		}
	}
	if (UCharacterMovementComponent* Mover = Character.IsValid() ? Character->GetCharacterMovement() : nullptr)
	{
		Mover->Velocity = Motion.EndFrame(Mover->Velocity);
	}
	SubTickOffset = FVector::ZeroVector;
	Shake.Step(DeltaTime);
	UpdateFacing(DeltaTime);
	UpdateBlink();
	const float FovTarget = Combat.IsDashing() ? Config.DashFovKickDeg * FMath::Clamp(ScreenShakeSetting, 0.f, 1.f) : 0.f;
	DashFov += (FovTarget - DashFov) * (1.f - FMath::Exp(-Config.DashFovLerpK * DeltaTime));
}

FVector UBSHeroCombatComponent::FeetMeters() const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FVector::ZeroVector;
	}
	FVector Feet = Owner->GetActorLocation();
	if (Character.IsValid() && Character->GetCapsuleComponent())
	{
		Feet.Z -= Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}
	return Feet / Cm;
}

void UBSHeroCombatComponent::StepSimulation()
{
	FBSCombatTickInput In;
	In.bAttackPressed = bPendingAttack;
	In.bDashPressed = bPendingDash;
	In.bJumpPressed = bPendingJump;
	In.bAttackHeld = bAttackHeld;
	const bool bSkill = bPendingSkill;
	const bool bUltimate = bPendingUltimate;
	bPendingAttack = bPendingDash = bPendingJump = bPendingSkill = bPendingUltimate = false;
	In.MoveDir = FVector(MoveInput.X, MoveInput.Y, 0.f).GetClampedToMaxSize(1.f);
	In.AimYawDeg = AimYaw;
	const bool bAims = In.bAttackPressed || Combat.WantsSwingAim();
	// L'aimant (requête physique) ne sert qu'aux ticks où un coup du combo peut partir : clic ou coup en cours
	In.SwingYawDeg = bAims ? AssistedAimYaw() : AimYaw;
	In.bHasSwingYaw = true;
	In.StepRoomM = bAims ? StepRoomMeters(true) : -1.f;
	In.AimPitchDeg = AimPitch;
	In.BodyDir = GetOwner()->GetActorForwardVector().GetSafeNormal2D();
	In.Position = FeetMeters() + SubTickOffset;
	TickFeet = In.Position; // les coups de ce tick partent d'ici (avant le déplacement, comme Godot)

	UCharacterMovementComponent* Cmc = Character.IsValid() ? Character->GetCharacterMovement() : nullptr;
	In.bGrounded = Cmc ? Cmc->IsMovingOnGround() : true;
	In.Velocity = Cmc ? Motion.Resume(Cmc->Velocity, 1.0) / Cm : FVector::ZeroVector;

	// L'ordre d'un tick de Godot : minuteurs, entrées et clic, compétence et ultime, puis coup, ruée, dash et déplacement
	if (bKitReady)
	{
		StepKitPulls();
		if (KnownTargets.Num() > 128)
		{
			for (auto It = KnownTargets.CreateIterator(); It; ++It)
			{
				if (!It.Value().IsValid())
				{
					It.RemoveCurrent();
				}
			}
		}
		Kit.PreTick(TickFeet, Combat, *this);
	}
	Combat.BeginTick(In);
	if (bKitReady)
	{
		Kit.Act(In, bSkill, bUltimate, Combat, *this);
	}
	Combat.EndTick(In);

	if (Cmc)
	{
		const FBSCombatMoveOutput& Move = Combat.GetMove();
		FVector V = Move.Velocity * Cm;
		if (!Move.bOverrideZ)
		{
			V.Z = Cmc->Velocity.Z;
		}
		Cmc->Velocity = V;
		if (Move.bOverrideZ && Move.Velocity.Z > 0.f && Cmc->IsMovingOnGround())
		{
			Cmc->SetMovementMode(MOVE_Falling); // saut, suspension de l'estoc : le personnage quitte le sol
		}
	}

	// Deux ticks dans la même image : le second part de là où le premier a mené le héros
	const FVector TickVelocity(Combat.GetMove().Velocity.X, Combat.GetMove().Velocity.Y, 0.f);
	SubTickOffset += TickVelocity * SimStep;
	Motion.AddTick(TickVelocity * Cm);
	for (const FBSHeroReflexEvent& Reflex : Combat.GetReflex().TakeEvents())
	{
		OnHeroReflex.Broadcast(Reflex);
	}

	// Les touches d'un tick sont rendues en une fois (`hero_attack.gd > deal_hits`) : un seul gel, une secousse, un kick
	Pending = FPendingHits();
	// Copie : rendre les touches et faire voler les lames ajoutent des événements (enchaînement ouvert, lame rattrapée)
	const TArray<FBSCombatEventData> TickEvents = Combat.GetEvents();
	for (const FBSCombatEventData& Event : TickEvents)
	{
		HandleCombatEvent(Event);
		BroadcastCombatEvent(Event);
	}
	ReflectOrbs();
	if (Pending.Swing.Count > 0)
	{
		Feedback(EBSHitSource::Swing, Pending.Swing.Count, Pending.Swing.bAnyCrit, Pending.Swing.Actors);
	}
	if (Pending.Lunge.Count > 0)
	{
		Feedback(EBSHitSource::Lunge, Pending.Lunge.Count, Pending.Lunge.bAnyCrit, Pending.Lunge.Actors);
	}
	if (Pending.Rising.Count > 0)
	{
		Feedback(EBSHitSource::Rising, Pending.Rising.Count, false, Pending.Rising.Actors);
	}
	if (Pending.bPlungeLanded)
	{
		// La réception ne fige que le héros (`hero_plunge.gd > land`)
		Feedback(EBSHitSource::Plunge, Pending.Plunge.Count, false, TArray<AActor*>());
	}
	// Orbes renvoyées (`hero_attack.gd > deal_hits`) : son « reflect » ; gel et secousse seulement si rien d'autre n'a porté
	const int32 Reflected = Pending.Swing.Reflected + Pending.Lunge.Reflected + Pending.Plunge.Reflected + Pending.Rising.Reflected;
	if (Reflected > 0)
	{
		if (Pending.Swing.Count == 0 && Pending.Lunge.Count == 0 && !Pending.bPlungeLanded)
		{
			ApplyFeedback(Combat.ReflectFeedback(), TArray<AActor*>());
		}
		OnOrbsReflectedBP.Broadcast(Reflected, FName(TEXT("reflect")));
	}
	if (bKitReady)
	{
		// Les lames bougent après le héros, comme les nœuds de Godot
		Kit.TickBlades(FeetMeters() + SubTickOffset, Combat, *this);
	}
	const TArray<FBSCombatEventData> LateEvents = Combat.GetEvents();
	for (int32 I = TickEvents.Num(); I < LateEvents.Num(); ++I)
	{
		BroadcastCombatEvent(LateEvents[I]);
	}
	FlushKit();
	if (Combat.IsDead() && !bDeathAnnounced)
	{
		bDeathAnnounced = true;
		OnHeroDiedBP.Broadcast();
	}
}

void UBSHeroCombatComponent::BroadcastCombatEvent(const FBSCombatEventData& Event)
{
	OnCombatEvent.Broadcast(Event);
	OnCombatEventBP.Broadcast(ToInfo(Event));
	if (Event.Type == EBSCombatEvent::SwingStart || Event.Type == EBSCombatEvent::LungeStart || Event.Type == EBSCombatEvent::PlungeStart
		|| Event.Type == EBSCombatEvent::RisingSlash)
	{
		bSnapFacing = true; // le corps se tourne d'un coup vers le coup qui part
		SnapDir = Combat.Facing();
	}
}

void UBSHeroCombatComponent::FlushKit()
{
	const TArray<FKitLanded> Landed = MoveTemp(KitLanded);
	KitLanded.Reset();
	for (const FKitLanded& Hit : Landed)
	{
		if (AActor* Target = Hit.Target.Get())
		{
			AnnounceHit(Target, Hit.Packet, Hit.Final, Hit.bFirstEmpowered);
		}
	}
	if (!bKitReady || Kit.GetEvents().IsEmpty())
	{
		return;
	}
	const TArray<FBSFantassinEventData> KitEvents = Kit.GetEvents();
	Kit.ClearEvents();
	// Plusieurs touches dans le tick : un seul gel et une seule secousse, les plus forts
	FBSHitFeedback Fb;
	TArray<AActor*> Struck;
	int32 Orbs = 0;
	for (const FBSFantassinEventData& Event : KitEvents)
	{
		Fb.HitstopMs = FMath::Max(Fb.HitstopMs, Event.HitstopMs);
		Fb.Trauma = FMath::Max(Fb.Trauma, Event.Trauma);
		if (Event.Type == EBSFantassinEvent::BladeHit)
		{
			if (AActor* Target = KnownActor(Event.TargetId))
			{
				Struck.AddUnique(Target);
			}
		}
		Orbs += Event.Type == EBSFantassinEvent::OrbReflected ? 1 : 0;
		if (Event.Type == EBSFantassinEvent::BladeThrow || Event.Type == EBSFantassinEvent::SpinThrow)
		{
			bSnapFacing = true;
			SnapDir = Combat.Facing();
		}
		OnFantassinEvent.Broadcast(Event);
	}
	ApplyFeedback(Fb, Struck);
	if (Orbs > 0)
	{
		OnOrbsReflectedBP.Broadcast(Orbs, FName(TEXT("reflect")));
	}
}

float UBSHeroCombatComponent::AssistedAimYaw() const
{
	// Chaque coup du combo (aussi ceux enchaînés par la mémoire de clic) s'aimante à son départ
	if (!bMeleeAimAssist || Config.MeleeSnapDeg <= 0.f)
	{
		return AimYaw;
	}
	TArray<BSHitGeometry::FAimCandidate> Candidates;
	const FVector Feet = FeetMeters();
	for (const FCandidate& C : GatherCandidates(Feet, Config.MeleeSnapRangeM))
	{
		const AActor* A = C.Actor.Get();
		BSHitGeometry::FAimCandidate& Aim = Candidates.AddDefaulted_GetRef();
		Aim.Feet = C.Feet;
		Aim.bEnemyProjectile = A && A->ActorHasTag(EnemyProjectileTag);
	}
	return BSHitGeometry::MeleeSnapYaw(Feet, AimYaw, BSHitGeometry::AimAssistPoints(Candidates), Config.MeleeSnapDeg, Config.MeleeSnapRangeM);
}

float UBSHeroCombatComponent::StepRoomMeters(bool bGiven) const
{
	const FBSHeroReflexConfig& Rule = Combat.GetReflex().Config;
	const UCharacterMovementComponent* Mover = Character.IsValid() ? Character->GetCharacterMovement() : nullptr;
	if (!Rule.HasStep() || (Mover && !Mover->IsMovingOnGround()))
	{
		return -1.f;
	}
	const FVector Feet = FeetMeters() + SubTickOffset;
	const bool bFromFrame = bGiven && bStepGiven;
	TArray<FVector> Points;
	TArray<float> Radii;
	for (const FCandidate& C : bFromFrame ? TArray<FCandidate>() : GatherCandidates(Feet, Rule.StepSeekM))
	{
		const AActor* A = C.Actor.Get();
		if (A && !A->ActorHasTag(EnemyProjectileTag))
		{
			Points.Add(C.Feet);
			Radii.Add(C.Radius);
		}
	}
	const FVector Dir = Combat.IsAttacking() ? Combat.AttackDir() : BSHitGeometry::DirFromYaw(AssistedAimYaw());
	const UCapsuleComponent* Body = Character.IsValid() ? Character->GetCapsuleComponent() : nullptr;
	return BSHeroStepProbe::Clip(GetWorld(), GetOwner(), Feet, Dir,
		bFromFrame ? GivenStepRoom : BSHitGeometry::StepRoom(Feet, Dir, Points, Radii, Rule.StepConeDeg, Rule.StepSeekM, Rule.StepGapM),
		Body ? static_cast<float>(Body->GetScaledCapsuleRadius() / Cm) : 0.4f);
}

TArray<UBSHeroCombatComponent::FCandidate> UBSHeroCombatComponent::GatherCandidates(const FVector& CenterMeters, float RadiusMeters) const
{
	TArray<FCandidate> Out;
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (!World || !Owner || RadiusMeters <= 0.f)
	{
		return Out;
	}
	// Marge de 2 m : on ramasse large, la forme exacte du coup est jugée ensuite (BSHitGeometry)
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSHeroCombat), false, Owner);
	// Par type d'objet, pas par canal : un boss qui ignore les pions pendant sa charge reste frappable, comme en Godot
	FCollisionObjectQueryParams Types;
	Types.AddObjectTypesToQuery(ECC_Pawn);         // ennemis et boss (capsules)
	Types.AddObjectTypesToQuery(ECC_WorldDynamic); // orbes, œufs, cubes
	World->OverlapMultiByObjectType(Overlaps, CenterMeters * Cm, FQuat::Identity, Types,
		FCollisionShape::MakeSphere((RadiusMeters + 2.f) * Cm), Params);

	TSet<AActor*> Seen;
	for (const FOverlapResult& O : Overlaps)
	{
		AActor* A = O.GetActor();
		if (!A || A == Owner || Seen.Contains(A) || !IsValid(A))
		{
			continue;
		}
		Seen.Add(A);
		KnownTargets.Add(static_cast<uint64>(A->GetUniqueID()), A);
		const IBSHittable* Hittable = Cast<IBSHittable>(A);
		if (Hittable ? !Hittable->CanReceiveHitFrom(*Owner) : !A->ActorHasTag(EnemyTag))
		{
			continue;
		}
		FCandidate C;
		C.Actor = A;
		if (const ACharacter* Ch = Cast<ACharacter>(A); Ch && Ch->GetCapsuleComponent())
		{
			const UCapsuleComponent* Capsule = Ch->GetCapsuleComponent();
			const float Half = Capsule->GetScaledCapsuleHalfHeight();
			C.Feet = (A->GetActorLocation() - FVector(0.f, 0.f, Half)) / Cm;
			C.Radius = Capsule->GetScaledCapsuleRadius() / Cm;
			C.Height = 2.f * Half / Cm;
		}
		else
		{
			FVector Origin, Extent;
			A->GetActorBounds(true, Origin, Extent);
			C.Feet = (Origin - FVector(0.f, 0.f, Extent.Z)) / Cm;
			C.Radius = FMath::Max(Extent.X, Extent.Y) / Cm;
			C.Height = 2.f * Extent.Z / Cm;
		}
		Out.Add(C);
	}
	return Out;
}

void UBSHeroCombatComponent::ReflectOrbs()
{
	FBSHeroCombat::FOrbSector Arc;
	if (!Combat.OrbSector(Arc))
	{
		return;
	}
	const FBSHitSpec Spec = Combat.CurrentHit();
	for (const FCandidate& C : GatherCandidates(TickFeet, Arc.Reach + BSHitGeometry::OrbExtraReach))
	{
		AActor* A = C.Actor.Get();
		if (!A || !A->ActorHasTag(EnemyProjectileTag) || !BSHitGeometry::OrbWedgeHits(TickFeet, Arc.Dir, Arc.Reach, Arc.HalfAngleDeg,
			FBSHeroCombat::SwingMinZ, FBSHeroCombat::SwingMaxZ, C.Feet, C.Radius, C.Height)
			|| !Combat.RegisterTarget(static_cast<uint64>(A->GetUniqueID())))
		{
			continue;
		}
		ApplyMelee(C, Spec, TickFeet);
		// L'orbe absorbe le coup (0 dégât) ; elle ne se laisse plus frapper une fois renvoyée
		const IBSHittable* Orb = Cast<IBSHittable>(A);
		if (Orb && !Orb->CanReceiveHeroHit())
		{
			++Pending.Swing.Reflected;
		}
	}
}

void UBSHeroCombatComponent::HandleCombatEvent(const FBSCombatEventData& Event)
{
	const FVector Feet = TickFeet;
	FPendingHits::FGroup* Group = Event.Type == EBSCombatEvent::SwingActive ? &Pending.Swing
		: Event.Type == EBSCombatEvent::LungeSweep ? &Pending.Lunge
		: Event.Type == EBSCombatEvent::RisingSlash ? &Pending.Rising : &Pending.Plunge;

	auto TryHit = [&](const FCandidate& C, const FBSHitSpec& Spec, const FVector& From)
	{
		AActor* A = C.Actor.Get();
		// Percée, plongée et Lame montante ne cherchent que des ennemis : seuls l'épée du combo et la lame lancée renvoient
		if (!A || A->ActorHasTag(EnemyProjectileTag) || !Combat.RegisterTarget(static_cast<uint64>(A->GetUniqueID())))
		{
			return;
		}
		const FBSKitHitResult Result = ApplyMelee(C, Spec, From);
		if (Result.Final > 0)
		{
			++Group->Count;
			Group->bAnyCrit |= Result.bCrit;
			Group->Actors.Add(A);
			if (bKitReady)
			{
				Kit.NoteHit(BSHeroTags::Name(Spec.Tag), Result);
				Kit.OnMeleeLanded(static_cast<uint64>(A->GetUniqueID()), Spec.Tag, Combat, *this);
			}
		}
	};

	switch (Event.Type)
	{
	case EBSCombatEvent::SwingActive:
	{
		const FBSHitSpec Spec = Combat.CurrentHit();
		for (const FCandidate& C : GatherCandidates(Feet, Event.Reach))
		{
			const bool bTouch = Event.bDisc
				? BSHitGeometry::DiscHits(Feet, Event.Reach, FBSHeroCombat::DiscHeight, C.Feet, C.Radius, C.Height)
				: BSHitGeometry::PitchedWedgeHits(Feet, Event.Dir, Event.Reach, Event.HalfAngleDeg,
					FBSHeroCombat::SwingMinZ, FBSHeroCombat::SwingMaxZ, Event.PitchDeg, Config.AimOriginHeight,
					C.Feet, C.Radius, C.Height);
			if (bTouch)
			{
				TryHit(C, Spec, Feet);
			}
		}
		break;
	}
	case EBSCombatEvent::LungeSweep:
	{
		const FBSHitSpec Spec = Combat.CurrentHit();
		const FVector Mid = (Event.From + Event.To) * 0.5f;
		const float Span = (Event.To - Event.From).Size() * 0.5f + Event.Reach;
		for (const FCandidate& C : GatherCandidates(Mid, Span))
		{
			if (BSHitGeometry::SweepHits(Event.From, Event.To, Event.Reach, C.Feet, C.Radius, C.Height))
			{
				TryHit(C, Spec, Feet - Event.Dir); // le recul part de derrière le héros, dans l'axe de la ruée
			}
		}
		break;
	}
	case EBSCombatEvent::PlungeLand:
	{
		// La lame frappe d'abord sous sa pointe (estoc), puis l'onde touche les autres
		const FBSHitSpec Stab = Combat.PlungeStabHit();
		const FBSHitSpec Wave = Combat.PlungeWaveHit();
		const TArray<FCandidate> Near = GatherCandidates(Event.From, FMath::Max(Event.Reach, Config.PlungeStabOffset + Config.PlungeStabRadius));
		for (const FCandidate& C : Near)
		{
			if (BSHitGeometry::DiscHits(Event.To, Config.PlungeStabRadius, FBSHeroCombat::DiscHeight, C.Feet, C.Radius, C.Height))
			{
				// Cible pleine d'Emprise : l'estoc la dévore (dégâts en plus, soin, éclat)
				FBSHitSpec Spec = Stab;
				const AActor* A = C.Actor.Get();
				const float Bonus = bKitReady && A ? Kit.Devour(static_cast<uint64>(A->GetUniqueID()), Combat, *this) : 0.f;
				if (Bonus > 0.f)
				{
					Spec.Damage += Bonus;
					Spec.Tag = EBSHitTag::Devour;
				}
				TryHit(C, Spec, Event.From);
			}
		}
		for (const FCandidate& C : Near)
		{
			if (BSHitGeometry::DiscHits(Event.From, Event.Reach, FBSHeroCombat::DiscHeight, C.Feet, C.Radius, C.Height))
			{
				TryHit(C, Wave, Event.From);
			}
		}
		Pending.bPlungeLanded = true;
		break;
	}
	case EBSCombatEvent::RisingSlash:
	{
		KickWorldDir = Event.Dir;
		const FBSHitSpec Spec = Combat.RisingHit();
		for (const FCandidate& C : GatherCandidates(Feet, Event.Reach))
		{
			if (BSHitGeometry::WedgeHits(Feet, Event.Dir, Event.Reach, Event.HalfAngleDeg, FBSHeroCombat::SwingMinZ, FBSHeroCombat::SwingMaxZ,
				C.Feet, C.Radius, C.Height))
			{
				TryHit(C, Spec, Feet);
			}
		}
		break;
	}
	case EBSCombatEvent::SwingStart:
	case EBSCombatEvent::LungeStart:
	case EBSCombatEvent::DashStart:
		KickWorldDir = Event.Dir;
		break;
	default:
		break;
	}
}

FBSKitHitResult UBSHeroCombatComponent::ApplyMelee(const FCandidate& Target, const FBSHitSpec& Spec, const FVector& FromMeters)
{
	FBSKitHitResult Result;
	AActor* A = Target.Actor.Get();
	if (!A)
	{
		return Result;
	}
	if (Spec.bArea)
	{
		// L'onde s'arrête sur le décor (`combat.gd > AreaCover`) ; la pointe de la lame, elle, est un coup direct
		FBSKitHit Wave;
		Wave.From = FromMeters;
		Wave.Tag = BSHeroTags::Name(Spec.Tag);
		if (!HasClearShot(*A, Target.Feet, Wave)) { return Result; }
	}
	const bool bRolledCrit = Spec.bCanCrit && Config.CritChance > 0.f && CritStream.FRand() < Config.CritChance;
	const bool bEmpowered = Combat.IsEmpowered();
	const bool bFirstEmpowered = Combat.IsEmpoweredUnspent();

	FBSHitPacket Packet;
	Packet.BaseDamage = Spec.Damage;
	Packet.Knockback = Spec.Knockback;
	Packet.From = FromMeters;
	const FVector Away(Target.Feet.X - FromMeters.X, Target.Feet.Y - FromMeters.Y, 0.f);
	Packet.Direction = Away.SizeSquared() > 1e-6f ? Away.GetSafeNormal() : Combat.AttackDir();
	Packet.Tag = Spec.Tag;
	Packet.TagName = BSHeroTags::Name(Spec.Tag);
	Packet.bCrit = bRolledCrit;
	Packet.CritDamage = Config.CritDamage;
	// Coup renforcé par une esquive lue : bonus de dégâts (`player.gd > _hero_opts`)
	Packet.DamageStat = Config.DamageMult * Combat.EmpoweredDamageFactor();
	// Chaîne des multiplicateurs compressée au-dessus du seuil de `stats.json > damage_chain` (`combat.gd > hit`)
	Packet.BaseDamage *= FBSStatValue::ChainFactor(Packet.DamageStat * (bRolledCrit ? Packet.CritDamage : 1.f), ChainFree, ChainSoftCap);
	Packet.bArea = Spec.bArea;
	Packet.Blow = Spec.Blow;
	Packet.Source = GetOwner();
	const uint64 Id = static_cast<uint64>(A->GetUniqueID());
	const bool bWasWindingUp = IsWindingUp(Id);

	int32 Final = 0;
	if (IBSHittable* Hittable = Cast<IBSHittable>(A))
	{
		Final = Hittable->ReceiveHeroHit(Packet);
	}
	else
	{
		// Repli de la partie courte : dégâts sans armure par TakeDamage, recul par LaunchCharacter
		Final = BSCombatMath::ResolveDamage(Packet.BaseDamage, Packet.DamageStat, Packet.bCrit, Packet.CritDamage, 0.f, 0.f, Packet.bPhysical);
		if (Final > 0)
		{
			FHitResult Hit;
			Hit.ImpactPoint = Target.Feet * Cm;
			Hit.ImpactNormal = -Packet.Direction;
			const FPointDamageEvent DamageEvent(static_cast<float>(Final), Hit, Packet.Direction, nullptr);
			APawn* Instigator = Cast<APawn>(GetOwner());
			A->TakeDamage(static_cast<float>(Final), DamageEvent, Instigator ? Instigator->GetController() : nullptr, GetOwner());
			if (ACharacter* Ch = Cast<ACharacter>(A))
			{
				Ch->LaunchCharacter(Packet.Direction * BSCombatMath::EffectiveKnockback(Packet.Knockback, 0.f) * Cm, true, false);
			}
		}
	}
	if (Final > 0)
	{
		Result.Final = Final;
		Result.bCrit = Packet.bCrit;
		Result.bKilled = !IsAlive(Id);
		Result.bInterrupted = bWasWindingUp && !Result.bKilled && !IsWindingUp(Id);
		AnnounceHit(A, Packet, Final, bFirstEmpowered);
		if (bEmpowered)
		{
			Combat.SpendEmpowered(); // étincelles or sur la première cible, puis le bonus tombe
		}
	}
	return Result;
}

void UBSHeroCombatComponent::AnnounceHit(AActor* Target, const FBSHitPacket& Packet, int32 Final, bool bFirstEmpowered)
{
	FBSHitPacket Told = Packet;
	Told.bEmpowered = bFirstEmpowered;
	OnHitLanded.Broadcast(Target, Told, Final);
	FBSHitLandedInfo Info;
	Info.Target = Target;
	Info.FinalDamage = Final;
	Info.bCrit = Packet.bCrit;
	Info.Kind = static_cast<EBSHitKind>(static_cast<uint8>(Packet.Tag));
	Info.Direction = Packet.Direction;
	Info.bArea = Packet.bArea;
	Info.bEmpowered = bFirstEmpowered; // étincelles or sur la première cible du coup renforcé
	OnHitLandedBP.Broadcast(Info);
}

void UBSHeroCombatComponent::Feedback(EBSHitSource Source, int32 Count, bool bAnyCrit, const TArray<AActor*>& HitActors)
{
	ApplyFeedback(Combat.ReportHits(Source, Count, bAnyCrit), HitActors);
}

void UBSHeroCombatComponent::ApplyFeedback(const FBSHitFeedback& Fb, const TArray<AActor*>& HitActors)
{
	StartHitstop(Fb.HitstopMs, HitActors);
	if (Fb.Trauma > 0.f)
	{
		Shake.Axis = KickScreenDir(KickWorldDir);
		Shake.Add(Fb.Trauma);
	}
	if (Fb.KickM > 0.f)
	{
		// Sens à l'écran fixé au moment du coup (un dash lancé pendant le kick ne le retourne pas)
		Kick.Kick(static_cast<float>(NowSeconds()), Fb.KickM, KickScreenDir(KickWorldDir));
	}
	if (Fb.HitstopMs > 0 || Fb.Trauma > 0.f || Fb.KickM > 0.f)
	{
		OnHitFeedback.Broadcast(Fb);
		FBSHitFeedbackInfo Info;
		Info.HitstopMs = Fb.HitstopMs;
		Info.Trauma = Fb.Trauma;
		Info.KickCm = Fb.KickM * Cm;
		OnHitFeedbackBP.Broadcast(Info);
	}
}

void UBSHeroCombatComponent::StartHitstop(int32 Ms, const TArray<AActor*>& Targets)
{
	if (Ms <= 0)
	{
		return;
	}
	const int64 NowMs = static_cast<int64>(NowSeconds() * 1000.0);
	Hitstop.Request(NowMs, Ms);
	if (!Hitstop.IsFrozen(NowMs))
	{
		return; // budget de 160 ms par seconde épuisé
	}
	FreezeActor(GetOwner(), false, FVector::ZeroVector);
	for (AActor* A : Targets)
	{
		if (IsValid(A))
		{
			const FVector Dir = (A->GetActorLocation() - GetOwner()->GetActorLocation()).GetSafeNormal2D();
			FreezeActor(A, true, Dir);
		}
	}
}

FVector2D UBSHeroCombatComponent::KickScreenDir(const FVector& WorldDir) const
{
	// `camera_kick_model.gd > screen_dir` : composante latérale, léger appui vers le bas pour la profondeur
	const FVector Flat(WorldDir.X, WorldDir.Y, 0.f);
	if (!bHasCameraYaw || Flat.SizeSquared() < 1e-6f)
	{
		return FVector2D::ZeroVector;
	}
	const FRotationMatrix Cam(FRotator(0.f, LastCameraYaw, 0.f));
	const FVector F = Flat.GetSafeNormal();
	const FVector2D V(static_cast<float>(FVector::DotProduct(F, Cam.GetUnitAxis(EAxis::Y))),
		-KickDepthFactor * FMath::Abs(static_cast<float>(FVector::DotProduct(F, Cam.GetUnitAxis(EAxis::X)))));
	return V.SizeSquared() > 1e-6f ? V.GetSafeNormal() : FVector2D::ZeroVector;
}

float UBSHeroCombatComponent::ReceiveEnemyHit(const FBSEnemyHitPacket& Packet)
{
	if (!bConfigured)
	{
		return 0.f;
	}
	AActor* Source = Packet.Source.Get();
	FString EnemyId;
	if (const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Source))
	{
		EnemyId = Enemy->EnemyId.ToString();
	}
	FBSIncomingHit Hit;
	Hit.Damage = Packet.Damage;
	Hit.Knockback = Packet.Knockback / Cm;
	Hit.From = Packet.From / Cm;
	Hit.HeroPosition = FeetMeters();
	Hit.bPhysical = Packet.DamageType.IsNone() || Packet.DamageType == FName(TEXT("physique"));
	Hit.bInterrupts = FBSHeroCombat::Interrupts(Config, EnemyId, Source && Source->ActorHasTag(TEXT("Boss")));
	Hit.bSoft = Packet.bSoft;
	Hit.bDuel = Packet.bDuel;
	Hit.DuelBase = Packet.DuelBase;
	Hit.DuelStaggerTicks = Packet.DuelStaggerTicks;
	FBSHookedHit Hook;
	const FBSHurtResult R = Combat.ReceiveHitFrom(Hit, Source ? static_cast<uint64>(Source->GetUniqueID()) : 0,
		Packet.Tag == FName(TEXT("projectile")), &Hook);

	if (Hook.bLanded)
	{
		if (bKitReady && !R.bDied && !Packet.bDuel)
		{
			Kit.NoteDamageTaken(static_cast<float>(R.Taken));
		}
		StartHitstop(R.HitstopMs, TArray<AActor*>());
		if (R.Trauma > 0.f)
		{
			Shake.Axis = KickScreenDir(GetOwner()->GetActorLocation() - Packet.From);
			Shake.Add(R.Trauma);
		}
	}
	// Rafale de coups ignorés pendant l'invulnérabilité : rien à montrer ; l'esquive lue, elle, se voit
	if (R.bCancelledAttack || R.bCancelledDash)
	{
		FBSCombatEventData Cancel;
		Cancel.Type = R.bCancelledAttack ? EBSCombatEvent::AttackCancelled : EBSCombatEvent::DashEnd;
		Cancel.Dir = Combat.AttackDir();
		OnCombatEvent.Broadcast(Cancel);
		OnCombatEventBP.Broadcast(ToInfo(Cancel));
	}
	if (Hook.bLanded || R.bReadDodge)
	{
		FBSHeroHurtInfo Info;
		Info.Taken = R.Taken;
		Info.bLanded = Hook.bLanded;
		Info.bEvaded = R.bEvaded;
		Info.bReadDodge = R.bReadDodge;
		Info.bKeptAttack = R.bKeptAttack;
		Info.bStaggered = R.bStaggered;
		Info.bDied = R.bDied;
		Info.bSoft = R.bSoft;
		Info.Tag = Packet.Tag;
		Info.Health = Combat.GetHealth();
		Info.MaxHealth = Combat.GetMaxHealth();
		Info.Source = Source;
		Info.SourceId = Packet.SourceId;
		Info.Knockback = R.Knockback;
		Info.Trauma = Hook.bLanded ? R.Trauma : 0.f;
		OnHeroHurtBP.Broadcast(Info);
	}
	// Après l'armure même si un bouclier a tout pris : l'orbe s'arrête et le crochet accroche, comme dans Godot
	return static_cast<float>(Hook.AfterArmor);
}

void UBSHeroCombatComponent::FreezeActor(AActor* Actor, bool bShakeTarget, const FVector& ShakeDir)
{
	if (!Actor)
	{
		return;
	}
	TArray<USkeletalMeshComponent*> Meshes;
	Actor->GetComponents<USkeletalMeshComponent>(Meshes);
	for (USkeletalMeshComponent* Mesh : Meshes)
	{
		FFrozenMesh* Existing = Frozen.FindByPredicate([Mesh](const FFrozenMesh& F) { return F.Mesh.Get() == Mesh; });
		if (Existing && !Existing->bReleased)
		{
			continue; // déjà figé : le gel est prolongé par le modèle, pas recommencé
		}
		FFrozenMesh Entry;
		if (Existing)
		{
			// Regelé pendant son retour : on fige la pose affichée, sans le décalage résiduel
			Entry.RelativeLocation = Existing->RelativeLocation;
			Entry.RelativeRotation = Existing->RelativeRotation;
			Frozen.RemoveAll([Mesh](const FFrozenMesh& F) { return F.Mesh.Get() == Mesh; });
		}
		else
		{
			Entry.RelativeLocation = Mesh->GetRelativeLocation();
			Entry.RelativeRotation = Mesh->GetRelativeRotation();
		}
		Entry.Mesh = Mesh;
		Entry.FrozenWorld = Mesh->GetComponentLocation();
		Entry.FrozenRotation = Mesh->GetComponentQuat();
		Entry.bShake = bShakeTarget;
		Entry.ShakeDir = ShakeDir;
		Entry.FrozenAt = NowSeconds();
		Mesh->bPauseAnims = true;
		Frozen.Add(Entry);
	}
}

void UBSHeroCombatComponent::UpdateFrozen()
{
	const double Now = NowSeconds();
	const bool bFrozenNow = Hitstop.IsFrozen(static_cast<int64>(Now * 1000.0));
	for (int32 i = Frozen.Num() - 1; i >= 0; --i)
	{
		FFrozenMesh& F = Frozen[i];
		USkeletalMeshComponent* Mesh = F.Mesh.Get();
		if (!Mesh || !Mesh->GetAttachParent())
		{
			Frozen.RemoveAt(i);
			continue;
		}
		const FVector SimWorld = Mesh->GetAttachParent()->GetComponentTransform().TransformPosition(F.RelativeLocation);
		const FVector HeldAt = BSHitstopReturn::Held(F.FrozenWorld, SimWorld, Mesh->GetOwner() == GetOwner());
		if (bFrozenNow && !F.bReleased)
		{
			// La cible encaisse : elle tremble dans l'axe du coup (feedback.json > hitstop_freeze)
			FVector Offset = FVector::ZeroVector;
			if (F.bShake)
			{
				Offset = F.ShakeDir * (BSHitstopReturn::Recoil(Now, Now - F.FrozenAt, Config.Impact.PunchM, Config.FreezeShakeM, Config.FreezeShakeHz) * Cm);
			}
			// Position ET orientation figées : un coup enchaîné qui tourne l'acteur ne fait pas pivoter le corps gelé
			Mesh->SetWorldLocationAndRotation(HeldAt + Offset, F.FrozenRotation);
			continue;
		}
		if (!F.bReleased)
		{
			F.bReleased = true;
			F.ReleasedAt = Now;
			F.GapAtRelease = (HeldAt - SimWorld) / Cm;
			Mesh->bPauseAnims = false;
			Mesh->SetRelativeRotation(F.RelativeRotation); // l'orientation reprend tout de suite, le corps glisse en place
		}
		const FVector Remaining = BSHitstopReturn::Remaining(F.GapAtRelease, static_cast<float>(Now - F.ReleasedAt),
			Config.HitstopReturnS, Config.HitstopReturnMaxM);
		if (Remaining.IsNearlyZero())
		{
			Mesh->SetRelativeLocation(F.RelativeLocation);
			Frozen.RemoveAt(i);
		}
		else
		{
			Mesh->SetWorldLocation(SimWorld + Remaining * Cm);
		}
	}
}

void UBSHeroCombatComponent::UpdateFacing(float DeltaTime)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	const float TargetYaw = BSHitGeometry::YawFromDir(bSnapFacing ? SnapDir : Combat.Facing());
	FRotator Rot = Owner->GetActorRotation();
	if (bSnapFacing)
	{
		// Coup, percée, plongée : le corps se tourne net vers le coup qui part ; le reste du temps, rotation lissée
		bSnapFacing = false;
		Rot.Yaw = TargetYaw;
	}
	else
	{
		const float Alpha = 1.f - FMath::Exp(-Config.TurnSpeed * DeltaTime);
		Rot.Yaw = Rot.Yaw + FMath::FindDeltaAngleDegrees(Rot.Yaw, TargetYaw) * Alpha;
	}
	Owner->SetActorRotation(Rot);
}

FVector UBSHeroCombatComponent::GetCameraFeedback(FRotator CameraRotation) const
{
	LastCameraYaw = CameraRotation.Yaw;
	bHasCameraYaw = true;
	const double Now = NowSeconds();
	const FVector S = Shake.Offset(static_cast<float>(Now), ScreenShakeSetting);
	// Kick : sens à l'écran fixé au coup (KickScreenDir), X = droite, Y = haut
	const FVector2D KickOffset = Kick.Offset(static_cast<float>(Now), ScreenShakeSetting);
	return FVector((S.X + KickOffset.X) * Cm, (S.Y + KickOffset.Y) * Cm, S.Z);
}

void UBSHeroCombatComponent::UpdateBlink()
{
	if (!bBlinkOnHurt || !Character.IsValid() || !Character->GetMesh())
	{
		return;
	}
	// Clignotement pendant l'invulnérabilité après un coup reçu, toutes les 3 ticks (`hero_tick.gd`)
	const int32 Left = Combat.IsDead() ? 0 : Combat.HurtIframesLeft();
	const bool bHide = Left > 0 && (Left / 3) % 2 == 1;
	if (bHide != bBlinkHidden)
	{
		// Seul le clignotement touche à la visibilité : un masquage posé ailleurs (cinématique) n'est pas écrasé
		bBlinkHidden = bHide;
		Character->GetMesh()->SetHiddenInGame(bHide, true);
	}
}

void UBSHeroCombatComponent::ResetCombat(float HealthRatio, float InvulnerabilitySeconds)
{
	// Réapparition : rend les corps figés, efface gel, secousse et kick, puis remet le combat à zéro (PV pleins)
	for (const FFrozenMesh& F : Frozen)
	{
		if (USkeletalMeshComponent* Mesh = F.Mesh.Get())
		{
			Mesh->bPauseAnims = false;
			Mesh->SetRelativeLocationAndRotation(F.RelativeLocation, F.RelativeRotation);
		}
	}
	Frozen.Reset();
	Accumulator = 0.0;
	Motion.Reset();
	SubTickOffset = FVector::ZeroVector;
	bPendingAttack = bPendingDash = bPendingJump = bPendingSkill = bPendingUltimate = false;
	KitLanded.Reset();
	KitPulls.Reset();
	Kit.Reset(true); // la jauge d'ultime est gardée à la mort
	bDeathAnnounced = false;
	DashFov = 0.f;
	Shake = FBSShakeModel();
	Kick = FBSCameraKickModel();
	if (bConfigured)
	{
		ApplyConfig(Config); // nouveaux modèles de gel, secousse et kick ; Combat.Configure remet tout à zéro
	}
	Combat.Reset(HealthRatio, InvulnerabilitySeconds);
	UpdateBlink();
}
