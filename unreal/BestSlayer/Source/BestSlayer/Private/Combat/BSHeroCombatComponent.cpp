#include "Combat/BSHeroCombatComponent.h"

#include "BestSlayer.h"
#include "Combat/BSCombatDataLoader.h"
#include "Combat/BSCombatMath.h"
#include "Combat/BSHitGeometry.h"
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
}

void UBSHeroCombatComponent::ApplyConfig(const FBSCombatConfig& InConfig)
{
	Config = InConfig;
	Combat.Configure(Config);
	Hitstop = FBSHitstopModel(Config.HitstopBudgetMsPerS);
	Shake.MaxOffset = Config.ShakeMaxOffset;
	Shake.MaxRollDeg = Config.ShakeMaxRollDeg;
	Shake.Decay = Config.ShakeDecayPerS;
	Kick.InS = Config.KickInS;
	Kick.OutS = Config.KickOutS;
	bConfigured = true;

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
			Cmc->MaxWalkSpeed = FMath::Max(Config.DashSpeed, Config.DashAttackStrikeSpeed) * Cm * 1.5f;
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
	while (Accumulator >= SimStep)
	{
		StepSimulation();
		Accumulator -= SimStep;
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
	bPendingAttack = bPendingDash = bPendingJump = false;
	In.MoveDir = FVector(MoveInput.X, MoveInput.Y, 0.f).GetClampedToMaxSize(1.f);
	In.AimYawDeg = AimYaw;
	// L'aimant (requête physique) ne sert qu'aux ticks où un coup du combo peut partir : clic ou coup en cours
	In.SwingYawDeg = (In.bAttackPressed || Combat.IsAttacking()) ? AssistedAimYaw() : AimYaw;
	In.bHasSwingYaw = true;
	In.AimPitchDeg = AimPitch;
	In.Position = FeetMeters() + SubTickOffset;
	TickFeet = In.Position; // les coups de ce tick partent d'ici (avant le déplacement, comme Godot)

	UCharacterMovementComponent* Cmc = Character.IsValid() ? Character->GetCharacterMovement() : nullptr;
	In.bGrounded = Cmc ? Cmc->IsMovingOnGround() : true;
	In.Velocity = Cmc ? Cmc->Velocity / Cm : FVector::ZeroVector;

	Combat.Tick(In);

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
	SubTickOffset += FVector(Combat.GetMove().Velocity.X, Combat.GetMove().Velocity.Y, 0.f) * SimStep;

	// Les touches d'un tick sont rendues en une fois (`hero_attack.gd > deal_hits`) : un seul gel, une secousse, un kick
	Pending = FPendingHits();
	for (const FBSCombatEventData& Event : Combat.GetEvents())
	{
		HandleCombatEvent(Event);
		OnCombatEvent.Broadcast(Event);
		OnCombatEventBP.Broadcast(ToInfo(Event));
		if (Event.Type == EBSCombatEvent::SwingStart || Event.Type == EBSCombatEvent::LungeStart || Event.Type == EBSCombatEvent::PlungeStart)
		{
			bSnapFacing = true; // le corps se tourne d'un coup vers le coup qui part
		}
	}
	if (Pending.Swing.Count > 0)
	{
		Feedback(EBSHitSource::Swing, Pending.Swing.Count, Pending.Swing.bAnyCrit, Pending.Swing.Actors);
	}
	if (Pending.Lunge.Count > 0)
	{
		Feedback(EBSHitSource::Lunge, Pending.Lunge.Count, Pending.Lunge.bAnyCrit, Pending.Lunge.Actors);
	}
	if (Pending.bPlungeLanded)
	{
		// La réception ne fige que le héros (`hero_plunge.gd > land`)
		Feedback(EBSHitSource::Plunge, Pending.Plunge.Count, false, TArray<AActor*>());
	}
	// Orbes renvoyées (`hero_attack.gd > deal_hits`) : son « reflect » ; gel et secousse seulement si rien d'autre n'a porté
	const int32 Reflected = Pending.Swing.Reflected + Pending.Lunge.Reflected + Pending.Plunge.Reflected;
	if (Reflected > 0)
	{
		if (Pending.Swing.Count == 0 && Pending.Lunge.Count == 0 && !Pending.bPlungeLanded)
		{
			ApplyFeedback(Combat.ReflectFeedback(), TArray<AActor*>());
		}
		OnOrbsReflectedBP.Broadcast(Reflected, FName(TEXT("reflect")));
	}
	if (Combat.IsDead() && !bDeathAnnounced)
	{
		bDeathAnnounced = true;
		OnHeroDiedBP.Broadcast();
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
		const IBSHittable* Hittable = Cast<IBSHittable>(A);
		if (Hittable ? !Hittable->CanReceiveHeroHit() : !A->ActorHasTag(EnemyTag))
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

void UBSHeroCombatComponent::HandleCombatEvent(const FBSCombatEventData& Event)
{
	const FVector Feet = TickFeet;
	FPendingHits::FGroup* Group = Event.Type == EBSCombatEvent::SwingActive ? &Pending.Swing
		: Event.Type == EBSCombatEvent::LungeSweep ? &Pending.Lunge : &Pending.Plunge;

	auto TryHit = [&](const FCandidate& C, const FBSHitSpec& Spec, const FVector& From)
	{
		AActor* A = C.Actor.Get();
		if (!A || !Combat.RegisterTarget(static_cast<uint64>(A->GetUniqueID())))
		{
			return;
		}
		bool bCrit = false;
		if (ApplyHit(C, Spec, From, bCrit) > 0)
		{
			++Group->Count;
			Group->bAnyCrit |= bCrit;
			Group->Actors.Add(A);
		}
		else if (A->ActorHasTag(EnemyProjectileTag))
		{
			// L'orbe absorbe le coup (0 dégât) ; elle ne se laisse plus frapper une fois renvoyée
			const IBSHittable* Orb = Cast<IBSHittable>(A);
			if (Orb && !Orb->CanReceiveHeroHit())
			{
				++Group->Reflected;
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
				TryHit(C, Stab, Event.From);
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
	case EBSCombatEvent::SwingStart:
	case EBSCombatEvent::LungeStart:
	case EBSCombatEvent::DashStart:
		KickWorldDir = Event.Dir;
		break;
	default:
		break;
	}
}

int32 UBSHeroCombatComponent::ApplyHit(const FCandidate& Target, const FBSHitSpec& Spec, const FVector& FromMeters, bool& bOutCrit)
{
	AActor* A = Target.Actor.Get();
	if (!A)
	{
		return 0;
	}
	bOutCrit = Spec.bCanCrit && Config.CritChance > 0.f && CritStream.FRand() < Config.CritChance;
	const bool bEmpowered = Combat.IsEmpowered();
	const bool bFirstEmpowered = Combat.IsEmpoweredUnspent();

	FBSHitPacket Packet;
	Packet.BaseDamage = Spec.Damage;
	Packet.Knockback = Spec.Knockback;
	Packet.From = FromMeters;
	const FVector Away(Target.Feet.X - FromMeters.X, Target.Feet.Y - FromMeters.Y, 0.f);
	Packet.Direction = Away.SizeSquared() > 1e-6f ? Away.GetSafeNormal() : Combat.AttackDir();
	Packet.Tag = Spec.Tag;
	Packet.bCrit = bOutCrit;
	Packet.CritDamage = Config.CritDamage;
	// Coup renforcé par une esquive lue : bonus de dégâts (`player.gd > _hero_opts`)
	Packet.DamageStat = Config.DamageMult * Combat.EmpoweredDamageFactor();
	Packet.bArea = Spec.bArea;
	Packet.Source = GetOwner();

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
		OnHitLanded.Broadcast(A, Packet, Final);
		FBSHitLandedInfo Info;
		Info.Target = A;
		Info.FinalDamage = Final;
		Info.bCrit = Packet.bCrit;
		Info.Kind = static_cast<EBSHitKind>(static_cast<uint8>(Packet.Tag));
		Info.Direction = Packet.Direction;
		Info.bArea = Packet.bArea;
		Info.bEmpowered = bFirstEmpowered; // étincelles or sur la première cible du coup renforcé
		OnHitLandedBP.Broadcast(Info);
		if (bEmpowered)
		{
			Combat.SpendEmpowered(); // étincelles or sur la première cible, puis le bonus tombe
		}
	}
	return Final;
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
	FBSHookedHit Hook;
	const FBSHurtResult R = Combat.ReceiveHitFrom(Hit, Source ? static_cast<uint64>(Source->GetUniqueID()) : 0,
		Packet.Tag == FName(TEXT("projectile")), &Hook);

	if (Hook.bLanded)
	{
		StartHitstop(R.HitstopMs, TArray<AActor*>());
		if (R.Trauma > 0.f)
		{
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
		Info.Knockback = R.Knockback;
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
		if (bFrozenNow && !F.bReleased)
		{
			// La cible encaisse : elle tremble dans l'axe du coup (feedback.json > hitstop_freeze)
			FVector Offset = FVector::ZeroVector;
			if (F.bShake && Config.FreezeShakeHz > 0.f)
			{
				Offset = F.ShakeDir * FMath::Sin(static_cast<float>(Now) * 2.f * PI * Config.FreezeShakeHz) * Config.FreezeShakeM * Cm;
			}
			// Position ET orientation figées : un coup enchaîné qui tourne l'acteur ne fait pas pivoter le corps gelé
			Mesh->SetWorldLocationAndRotation(F.FrozenWorld + Offset, F.FrozenRotation);
			continue;
		}
		if (!F.bReleased)
		{
			F.bReleased = true;
			F.ReleasedAt = Now;
			F.GapAtRelease = (F.FrozenWorld - SimWorld) / Cm;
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
	const float TargetYaw = BSHitGeometry::YawFromDir(Combat.Facing());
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
	SubTickOffset = FVector::ZeroVector;
	bPendingAttack = bPendingDash = bPendingJump = false;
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
