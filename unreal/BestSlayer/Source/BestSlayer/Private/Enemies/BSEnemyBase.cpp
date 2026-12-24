#include "Enemies/BSEnemyBase.h"

#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Combat/BSCombatMath.h"
#include "Combat/BSEnemyHit.h"
#include "Combat/BSHitGeometry.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyCues.h"
#include "Enemies/Elites/BSEliteComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/BSNetFixedZone.h"
#include "PvP/BSHeroRoster.h"
#include "Vfx/BSAaaWorld.h"
#include "Vfx/BSVfxWorld.h"

namespace
{
	constexpr float EnemyBaseStepSeconds = 1.f / BSEnemyRules::TicksPerSecond;
	/** Hauteur du buste pour les balayages (enemy_base.gd > sweep_heroes : 0,9 m). */
	constexpr float ChestLiftCm = 90.f;
	/** Pas d'IA rattrapés au plus par image (évite la spirale après un gel de l'image). */
	constexpr int32 EnemyBaseMaxStepsPerFrame = 8;

	/** Contacts gardés entre deux pas d'IA : un angle en donne deux ou trois. */
	constexpr int32 EnemyBaseMaxContacts = 4;

	/** Marge de recherche du cône du Tank (cm) : le corps d'un héros dépasse de sa position. */
	constexpr float WedgeSearchMarginCm = 250.f;

	FVector EnemyBaseFlat(const FVector& V) { return FVector(V.X, V.Y, 0.f); }
}

ABSEnemyBase::ABSEnemyBase()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
	Tags.Add(TEXT("Enemy"));

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = false;
	Move->bRequestedMoveUseAcceleration = false;
	// Pas d'AIController (60 ennemis) : le composant simule quand même le déplacement demandé par RequestDirectMove.
	Move->bRunPhysicsWithNoController = true;
	Move->bEnablePhysicsInteraction = false;
	Move->bUseRVOAvoidance = false;
	Move->MaxWalkSpeed = 5000.f; // la vitesse vient de l'IA (RequestDirectMove) : pas de bridage ici
	bUseControllerRotationYaw = false;
	// La caméra de jeu ne bute que sur le décor (player.tscn : bras limité au monde) : jamais sur un combattant
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
}

void ABSEnemyBase::BeginPlay()
{
	Super::BeginPlay();
	Rng.Initialize(AISeed);
	PrevLocation = GetActorLocation();

	const UBSGameDataSubsystem* GameData = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
	const FBSEnemyData* Found = GameData ? GameData->FindEnemy(EnemyId) : nullptr;
	if (!Found)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("%s : type d'ennemi « %s » absent de enemies.json"), *GetName(), *EnemyId.ToString());
		SetActorTickEnabled(false);
		return;
	}
	Data = *Found;
	AI = GameData->GetData().EnemyAI;
	if (const FLinearColor* Color = GameData->GetData().Feedback.TelegraphColors.Find(EnemyId))
	{
		TelegraphColor = *Color;
	}
	Data.Damage *= DamageScale;
	BSEnemyRules::ScaleAttackCooldown(Data, AttackCooldownScale);
	MaxHealth = Health = Data.Health * HealthScale;
	MoveSpeedCm = BSUnits::Meters(Data.Speed);
	GetCharacterMovement()->GravityScale = AI.GravityMultiplier;
	Skirt.MemoryTicks = AI.SkirtMemoryTicks;
	if (!bArenaSet)
	{
		ArenaOrigin = FVector(0.0, 0.0, GetFeet().Z);
	}
	SetupFromData(Data);
	if (GetMesh())
	{
		BaseMeshScale = GetMesh()->GetRelativeScale3D();
	}

	if (TelegraphOverlay && GetMesh())
	{
		OverlayInstance = UMaterialInstanceDynamic::Create(TelegraphOverlay, this);
		OverlayInstance->SetVectorParameterValue(TEXT("Color"), TelegraphColor);
		OverlayInstance->SetScalarParameterValue(TEXT("Intensity"), 0.f);
		GetMesh()->SetOverlayMaterial(OverlayInstance);
	}
}

void ABSEnemyBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	HideOmen();
	Super::EndPlay(EndPlayReason);
}

FName ABSEnemyBase::OmenKey() const
{
	return FName(*FString::Printf(TEXT("EnemyOmen_%u"), GetUniqueID()));
}

void ABSEnemyBase::ShowOmen()
{
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(this);
	if (bOmenShown || !Vfx)
	{
		return;
	}
	bOmenShown = true;
	const float EnergyRef = Vfx->GetEnergyRef();
	Vfx->SetOverlay(OmenKey(), [WeakThis = TWeakObjectPtr<ABSEnemyBase>(this), EnergyRef](const FVector& Camera, FBSVfxMesh& Glow, FBSVfxMesh& Dust)
	{
		if (const ABSEnemyBase* Enemy = WeakThis.Get())
		{
			Enemy->DrawOmen(Camera, EnergyRef, Glow, Dust);
		}
	});
}

FBSFloorPatch::FProbe ABSEnemyBase::FloorProbe() const
{
	return [WeakThis = TWeakObjectPtr<const ABSEnemyBase>(this)](const FVector& At, float& OutZ)
	{
		const ABSEnemyBase* Enemy = WeakThis.Get();
		if (!Enemy || !Enemy->GetWorld())
		{
			return false;
		}
		FHitResult Hit;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSEnemyFloor), false, Enemy);
		// Parti de l'intérieur d'un mur ou d'une machine : aucun sol à dessiner là, la hauteur des pieds suffit
		if (!Enemy->GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0.0, 0.0, BSEnemyFx::FloorProbeUpCm),
			At - FVector(0.0, 0.0, BSEnemyFx::FloorProbeDownCm), FCollisionObjectQueryParams(ECC_WorldStatic), Params) || Hit.bStartPenetrating)
		{
			return false;
		}
		OutZ = static_cast<float>(Hit.ImpactPoint.Z);
		return true;
	};
}

void ABSEnemyBase::HideOmen()
{
	if (!bOmenShown)
	{
		return;
	}
	bOmenShown = false;
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
	{
		Vfx->SetOverlay(OmenKey(), nullptr);
	}
}

TArray<AActor*> ABSEnemyBase::HeroesNear(const FVector& Center, float RadiusCm) const
{
	TArray<AActor*> Out;
	TArray<FOverlapResult> Overlaps;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSEnemyHeroesNear), false, this);
	GetWorld()->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(RadiusCm), Params);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Actor = Overlap.GetActor();
		if (Actor && !Actor->ActorHasTag(TEXT("Enemy")))
		{
			Out.AddUnique(Actor);
		}
	}
	return Out;
}

void ABSEnemyBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsDead())
	{
		return;
	}
	StepAccumulator += DeltaSeconds;
	int32 Steps = 0;
	while (StepAccumulator >= EnemyBaseStepSeconds && Steps < EnemyBaseMaxStepsPerFrame)
	{
		StepAccumulator -= EnemyBaseStepSeconds;
		StepAI(EnemyBaseStepSeconds);
		++Steps;
	}
	if (Steps == EnemyBaseMaxStepsPerFrame)
	{
		StepAccumulator = 0.f;
	}
	if (!IsDead())
	{
		GetCharacterMovement()->RequestDirectMove(DesiredVelocity + KnockbackVelocity + FVector(0.f, 0.f, VerticalSpeedCm()), false);
	}
}

void ABSEnemyBase::StepAI(float Dt)
{
	++TicksAlive;
	PhaseTime += Dt;
	if (IsDecisionTick() || !HasTarget())
	{
		AcquireTarget();
	}
	CheckWallSlam();
	KnockbackVelocity = FMath::VInterpConstantTo(KnockbackVelocity, FVector::ZeroVector, Dt, BSUnits::Meters(KnockbackDecayMS2));

	FVector Desired = FVector::ZeroVector;
	switch (Phase)
	{
	case EBSEnemyPhase::Spawn:
		if (BSEnemyRules::Reached(PhaseTime, AI.SpawnTime))
		{
			SetPhase(EBSEnemyPhase::Move);
		}
		break;
	case EBSEnemyPhase::Stunned:
		StunLeft -= Dt;
		if (StunLeft <= 0.f)
		{
			SetPhase(EBSEnemyPhase::Move);
		}
		break;
	case EBSEnemyPhase::Dead:
		return;
	default:
		Desired = HasTarget() ? Think(Dt) : NoTarget(Dt);
		break;
	}
	Desired = Separate(Desired);
	if (Phase == EBSEnemyPhase::Move)
	{
		Desired = SkirtObstacles(Desired);
	}
	else
	{
		Skirt.Drop(); // un bond ou une charge suit l'axe annoncé
	}
	Contacts.Reset();
	bTouchedDecor = false;
	ApplyDesiredVelocity(Desired, Dt);
	PrevLocation = GetActorLocation();
	CheckOutOfArena(Dt);
	if (!IsDead())
	{
		OnStep(Dt);
	}
}

bool ABSEnemyBase::SetPhase(EBSEnemyPhase NewPhase)
{
	if (!BSEnemyRules::CanTransition(Phase, NewPhase))
	{
		return false;
	}
	Phase = NewPhase;
	PhaseTime = 0.f;
	if (NewPhase != EBSEnemyPhase::Windup && NewPhase != EBSEnemyPhase::Active)
	{
		SetTelegraph(0.f);
	}
	ApplySwell();
	OnPhaseEntered(NewPhase);
	OnPhaseChanged.Broadcast(this, NewPhase);
	return true;
}

FVector ABSEnemyBase::RunBrain(FBSEnemyBrain& Brain, float Dt)
{
	Brain.AI.PrepJitter = AI.PrepJitter;
	Brain.AI.MinTelegraph = AI.MinTelegraph;

	FBSEnemySense Sense;
	Sense.Phase = Phase;
	Sense.PhaseTime = PhaseTime;
	Sense.bHasTarget = HasTarget();
	Sense.ToTarget = TargetOffset();
	Sense.Forward = Forward();
	Sense.bDecisionTick = IsDecisionTick();
	Sense.bLineOfSight = Sense.bHasTarget ? SenseLineOfSight(Sense.bDecisionTick) : true;
	Sense.MoveSpeed = MoveSpeedCm;
	Sense.Recover = Data.Recover;
	Sense.bTouched = bTouchedDecor;
	FillSense(Sense);

	FBSStreamDice Dice(Rng);
	const FBSEnemyIntent Intent = Brain.Step(Sense, Dt, Dice);

	if (!Intent.FaceDir.IsNearlyZero())
	{
		Face(Intent.FaceDir, Dt * Intent.FaceRate);
	}
	if (Intent.bSetTelegraph)
	{
		SetTelegraph(Intent.Telegraph);
	}
	// Ordre du jeu Godot : première phase, action, phases suivantes (Tireur : Active → tir → Récupération).
	if (Intent.Enters(EBSEnemyPhase::Windup))
	{
		WindupDuration = Intent.WindupDuration; // connue avant les annonces de OnPhaseEntered
	}
	bool bActed = Intent.Action == EBSEnemyAction::None;
	for (int32 i = 0; i < Intent.NumPhases && !IsDead(); ++i)
	{
		SetPhase(Intent.Phases[i]);
		if (!bActed)
		{
			bActed = true;
			PerformAction(Intent);
		}
	}
	if (!bActed && !IsDead())
	{
		PerformAction(Intent);
	}
	if (Intent.Enters(EBSEnemyPhase::Windup))
	{
		BP_OnWindupStart(WindupDuration, TelegraphColor);
	}
	OnIntent(Intent);
	if (Intent.bDie)
	{
		Die(false, false);
	}
	ApplySwell();
	return Intent.Velocity;
}

void ABSEnemyBase::ApplySwell()
{
	if (WindupSwell <= 0.f || !GetMesh())
	{
		return;
	}
	const float Progress = Phase == EBSEnemyPhase::Windup && WindupDuration > 0.f ? FMath::Clamp(PhaseTime / WindupDuration, 0.f, 1.f) : 0.f;
	GetMesh()->SetRelativeScale3D(BaseMeshScale * (1.f + WindupSwell * Progress));
}

bool ABSEnemyBase::IsHero(const AActor* Actor)
{
	return Actor && Actor->GetClass()->ImplementsInterface(UBSHeroDamageable::StaticClass());
}

bool BSEnemyWorld::DecorBlocks(const UWorld* World, const FVector& From, const FVector& To, const AActor* Ignore, FHitResult* OutHit,
	ECollisionChannel Channel)
{
	if (!World)
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSDecorTrace), false, Ignore);
	// Premier blocage du canal ; un personnage qui bloque est écarté et le rayon repart (quelques passes au plus)
	for (int32 Pass = 0; Pass < 6; ++Pass)
	{
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, From, To, Channel, Params))
		{
			return false;
		}
		AActor* Actor = Hit.GetActor();
		if (Actor && (Actor->ActorHasTag(TEXT("Enemy")) || Actor->ActorHasTag(TEXT("EnemyProjectile")) || ABSEnemyBase::IsHero(Actor) || Actor->IsA<APawn>()))
		{
			Params.AddIgnoredActor(Actor);
			continue;
		}
		if (OutHit)
		{
			*OutHit = Hit;
		}
		return true;
	}
	return false;
}

float ABSEnemyBase::PrepTime(float Base)
{
	const float U = Rng.FRandRange(-AI.PrepJitter, AI.PrepJitter);
	return BSEnemyRules::PrepDuration(Base, 1.f, U, AI.MinTelegraph);
}

void ABSEnemyBase::Face(const FVector& Dir, float Dt)
{
	const FVector D = EnemyBaseFlat(Dir);
	if (D.SizeSquared() < 1.f)
	{
		return;
	}
	const float TargetYaw = D.Rotation().Yaw;
	const float Alpha = 1.f - FMath::Exp(-TurnSpeed * Dt);
	FRotator R = GetActorRotation();
	R.Yaw = R.Yaw + FMath::FindDeltaAngleDegrees(R.Yaw, TargetYaw) * Alpha;
	SetActorRotation(R);
}

FVector ABSEnemyBase::Forward() const
{
	return EnemyBaseFlat(GetActorForwardVector()).GetSafeNormal();
}

FVector ABSEnemyBase::TargetOffset() const
{
	return HasTarget() ? EnemyBaseFlat(Target->GetActorLocation() - GetActorLocation()) : FVector::ZeroVector;
}

bool ABSEnemyBase::HasTarget() const
{
	if (!Target.IsValid())
	{
		return false;
	}
	const IBSHeroDamageable* Hero = Cast<IBSHeroDamageable>(Target.Get());
	return !Hero || Hero->IsTargetable();
}

bool ABSEnemyBase::IsDecisionTick() const
{
	return BSEnemyRules::IsDecisionTick(TicksAlive, AI.DecisionInterval);
}

void ABSEnemyBase::AcquireTarget()
{
	TArray<AActor*> Heroes;
	TArray<FBSTargetCandidate> Candidates;
	BSEnemyWorld::GatherTargets(*this, Heroes, Candidates);
	TargetPicker.Cfg = AI.Targeting;
	const int64 Chosen = TargetPicker.Pick(Candidates, AIClock());
	const int32 Index = Candidates.IndexOfByPredicate([Chosen](const FBSTargetCandidate& Candidate) { return Candidate.Key == Chosen; });
	Target = Index == INDEX_NONE ? nullptr : Heroes[Index];
}

void BSEnemyWorld::GatherTargets(const AActor& Seeker, TArray<AActor*>& OutHeroes, TArray<FBSTargetCandidate>& OutCandidates)
{
	OutHeroes.Reset();
	OutCandidates.Reset();
	BSHeroRoster::ForEach(Seeker, [&](APawn& Pawn)
	{
		const IBSHeroDamageable* Hero = Cast<IBSHeroDamageable>(&Pawn);
		FBSTargetCandidate& Candidate = OutCandidates.AddDefaulted_GetRef();
		Candidate.Key = Pawn.GetUniqueID();
		Candidate.Slot = OutHeroes.Num();
		Candidate.DistanceM = EnemyBaseFlat(Pawn.GetActorLocation() - Seeker.GetActorLocation()).Size() / BSUnits::CmPerMeter;
		Candidate.bGuarding = Hero && Hero->IsHoldingGuard();
		OutHeroes.Add(&Pawn);
	});
}

bool BSEnemyWorld::CoveredFromArea(const UWorld* World, const FBSAreaCoverData& Cover, FName Tag, const FVector& Origin, const FVector& Feet)
{
	if (!World || !Cover.bEnabled || Cover.ExemptTags.Contains(Tag))
	{
		return false;
	}
	const FVector From = Origin + FVector(0.0, 0.0, BSUnits::Meters(Cover.OriginLift));
	const FVector To = Feet + FVector(0.0, 0.0, BSUnits::Meters(Cover.TargetLift));
	if (FVector::Dist2D(From, To) < BSUnits::Meters(Cover.MinDistance))
	{
		return false;
	}
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSAreaCover), false);
	return World->LineTraceSingleByObjectType(Hit, From, To, FCollisionObjectQueryParams(ECC_WorldStatic), Params) && !Hit.bStartPenetrating;
}

FVector ABSEnemyBase::Separate(const FVector& Desired)
{
	if (IsFlying() && Phase == EBSEnemyPhase::Active)
	{
		return Desired; // le piqué suit l'axe annoncé
	}
	if (IsDecisionTick() || !bCrowdKnown)
	{
		TArray<FVector> Neighbours;
		for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
		{
			if (*It != this && !It->IsDead() && It->IsFlying() == IsFlying())
			{
				Neighbours.Add(It->GetActorLocation());
			}
		}
		Crowd.Sense(GetActorLocation(), Neighbours, BSUnits::Meters(AI.SeparationDistance), AI.SeparationLookahead);
		bCrowdKnown = true;
	}
	return Crowd.Apply(Desired, AI.SeparationGain);
}

void ABSEnemyBase::ApplyDesiredVelocity(const FVector& Desired, float Dt)
{
	DesiredVelocity = EnemyBaseFlat(Desired);
}

void ABSEnemyBase::SetTelegraph(float Amount)
{
	const float New = FMath::Clamp(Amount, 0.f, 1.f);
	// 60 ennemis à 60 Hz : on ne réveille le matériau et le Blueprint que si la valeur bouge vraiment (ou s'éteint).
	const bool bChanged = FMath::Abs(New - TelegraphAmount) >= 0.01f || (New != TelegraphAmount && (New == 0.f || New == 1.f));
	TelegraphAmount = New;
	if (!bChanged)
	{
		return;
	}
	if (OverlayInstance)
	{
		OverlayInstance->SetScalarParameterValue(TEXT("Intensity"), TelegraphAmount);
	}
	BP_OnTelegraph(TelegraphAmount, TelegraphColor);
}

float ABSEnemyBase::HitHero(AActor* Hero, float Damage, float KnockbackMS, const FVector& From, bool bArea, bool bSoft, FName Tag)
{
	if (!Hero)
	{
		return 0.f;
	}
	if (IBSHeroDamageable* Damageable = Cast<IBSHeroDamageable>(Hero))
	{
		FBSEnemyHitPacket Packet;
		Packet.Damage = Damage;
		Packet.Knockback = BSUnits::Meters(KnockbackMS);
		Packet.From = From;
		Packet.DamageType = Data.DamageType;
		Packet.bArea = bArea;
		Packet.bSoft = bSoft;
		Packet.Tag = Tag;
		Packet.Source = this;
		return Damageable->ReceiveEnemyHit(Packet);
	}
	// Le héros doit implémenter IBSHeroDamageable en C++ (ABSHeroCharacter, branche du combat) : pas de repli
	// silencieux par ApplyDamage (ni recul, ni esquive, ni mort propre). Signalé une fois par partie.
	static TWeakObjectPtr<UWorld> ReportedWorld;
	if (ReportedWorld.Get() != GetWorld())
	{
		ReportedWorld = GetWorld();
		UE_LOG(LogBestSlayer, Error, TEXT("%s : %s n'implémente pas IBSHeroDamageable, coups ignorés"), *GetName(), *GetNameSafe(Hero));
	}
	return 0.f;
}

int32 ABSEnemyBase::SweepHeroes(const FVector& From, const FVector& To, float RadiusCm, float Damage, float KnockbackMS)
{
	TArray<FHitResult> Hits;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSEnemySweep), false, this);
	const FVector Lift(0.f, 0.f, ChestLiftCm - GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	GetWorld()->SweepMultiByObjectType(Hits, From + Lift, To + Lift, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(RadiusCm), Params);
	TSet<AActor*> Done;
	for (const FHitResult& Hit : Hits)
	{
		AActor* Actor = Hit.GetActor();
		// Ni les autres ennemis ni le boss (étiquette « Enemy ») : les ennemis ne frappent que les héros.
		if (Actor && !Done.Contains(Actor) && !Actor->ActorHasTag(TEXT("Enemy")))
		{
			Done.Add(Actor);
			if (HitHero(Actor, Damage, KnockbackMS, GetActorLocation(), false) > 0.f)
			{
				return 1; // un bond ne frappe qu'un héros ; un coup esquivé laisse sa chance au suivant
			}
		}
	}
	return 0;
}

int32 ABSEnemyBase::WedgeHeroes(float ReachCm, float HalfAngleDeg, float Damage, float KnockbackMS)
{
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSEnemyWedge), false, this);
	const FVector Center = GetActorLocation();
	// Recherche large (le corps d'un héros au bord du cône compte), puis chaque héros est jugé sur la forme exacte
	GetWorld()->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(ReachCm + WedgeSearchMarginCm), Params);
	const FVector FeetM = GetFeet() / BSUnits::CmPerMeter;
	const FVector Fwd = Forward();
	TSet<AActor*> Done;
	int32 Count = 0;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Actor = Overlap.GetActor();
		if (!Actor || Done.Contains(Actor) || Actor->ActorHasTag(TEXT("Enemy")))
		{
			continue;
		}
		Done.Add(Actor);
		float HeroRadiusCm = 0.f;
		float HeroHalfCm = 0.f;
		Actor->GetSimpleCollisionCylinder(HeroRadiusCm, HeroHalfCm);
		const FVector HeroFeetM = (Actor->GetActorLocation() - FVector(0.0, 0.0, HeroHalfCm)) / BSUnits::CmPerMeter;
		if (BSHitGeometry::WedgeHits(FeetM, Fwd, ReachCm / BSUnits::CmPerMeter, HalfAngleDeg, BSEnemyRules::WedgeMinZM, BSEnemyRules::WedgeMaxZM, HeroFeetM,
			HeroRadiusCm / BSUnits::CmPerMeter, 2.f * HeroHalfCm / BSUnits::CmPerMeter))
		{
			Count += HitHero(Actor, Damage, KnockbackMS, Center, false) > 0.f ? 1 : 0;
		}
	}
	return Count;
}

void ABSEnemyBase::Blast(const FVector& Center, float RadiusCm, float Damage, bool bHurtEnemies, float KnockbackMS, AActor* Credit)
{
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSEnemyBlast), false, this);
	GetWorld()->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(RadiusCm), Params);
	const FVector Ground = Center - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	TSet<AActor*> Done;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Actor = Overlap.GetActor();
		if (!Actor || Done.Contains(Actor))
		{
			continue;
		}
		Done.Add(Actor);
		float BodyRadiusCm = 0.f;
		float BodyHalfCm = 0.f;
		Actor->GetSimpleCollisionCylinder(BodyRadiusCm, BodyHalfCm);
		if (BSEnemyWorld::CoveredFromArea(GetWorld(), AI.AreaCover, NAME_None, Ground, Actor->GetActorLocation() - FVector(0.0, 0.0, BodyHalfCm)))
		{
			continue;
		}
		if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Actor))
		{
			if (bHurtEnemies && !Enemy->IsDead() && !Enemy->IsInvulnerableNow())
			{
				// Godot passe par Combat.hit : la résistance de la victime compte, son armure seulement si le coup est physique (F1)
				const bool bPhysical = Data.DamageType.IsNone() || Data.DamageType == TEXT("physique");
				const float Resolved = static_cast<float>(BSCombatMath::ResolveDamage(Damage / FMath::Max(DamageScale, 0.01f), 1.f, false, 2.f,
					Enemy->Data.GetResistance(Data.DamageType), Enemy->Data.Armor, bPhysical));
				Enemy->ApplyResolvedHit(Resolved, KnockbackMS, Center, true, Credit ? Credit : this);
			}
		}
		// Ni le boss, ni l'équipe qui a envoyé ce monstre (Débordement) ne sont touchés
		else if (!Actor->ActorHasTag(TEXT("Enemy")) && !(SparesFromBlast && SparesFromBlast(*Actor)))
		{
			const FBSNetFixedZone Zone(Center, RadiusCm); // coop : un invité sorti à temps n'est pas blessé
			HitHero(Actor, Damage, KnockbackMS, Center, true);
		}
	}
}

int32 ABSEnemyBase::ReceiveHeroHit(const FBSHitPacket& Packet)
{
	if (!CanReceiveHeroHit())
	{
		return 0;
	}
	// F1 (combat_math.gd) : résistance au type de dégât, armure de l'ennemi, critique tiré par le héros. From est en m dans le monde Unreal.
	const int32 Final = BSCombatMath::ResolveDamage(Packet.BaseDamage, Packet.DamageStat, Packet.bCrit, Packet.CritDamage,
		Data.GetResistance(Packet.DamageType), Data.Armor, Packet.bPhysical);
	const float Applied = ApplyResolvedHit(static_cast<float>(Final), Packet.Knockback, Packet.From * BSUnits::CmPerMeter, Packet.bArea,
		Packet.Source.Get());
	return FMath::RoundToInt(Applied);
}

float ABSEnemyBase::ApplyResolvedHit(float Damage, float KnockbackMS, const FVector& From, bool bArea, AActor* Source)
{
	if (IsDead() || IsInvulnerableNow())
	{
		return 0.f;
	}
	const float Incoming = IncomingMultiplier(From, bArea); // lu une fois : un coup paré ne sonne qu'une fois (E07)
	const float Applied = FMath::Min(Damage * Incoming, Health);
	Health -= Applied;
	if (IsHero(Source))
	{
		TargetPicker.Cfg = AI.Targeting;
		TargetPicker.RecordHit(Source->GetUniqueID(), AIClock(), Damage * Incoming);
	}

	const float KR = Data.KnockbackResist;
	const FVector Away = EnemyBaseFlat(GetActorLocation() - From).GetSafeNormal();
	KnockbackVelocity = Away * BSUnits::Meters(KnockbackMS * (1.f - KR));

	BSEnemyRules::FWallSlam Slam;
	Slam.bEnabled = AI.bWallSlam;
	Slam.MinKnockback = AI.WallSlamMinKnockback;
	bSlamArmed = CanBeStunned() && !Away.IsNearlyZero()
		&& BSEnemyRules::WallSlamArms(Slam, BSCombatMath::EffectiveKnockback(KnockbackMS, KR), IsHero(Source));

	if (IsHero(Source) && KnockbackMS > 0.f)
	{
		LastPusher = Source;
		LastPushAt = AIClock();
	}
	const bool bKilled = Health <= 0.f;
	BP_OnDamaged(Applied, From, Incoming < 1.f, bKilled);
	ABSAaaWorld::EnemyHit(this, From, Applied, Incoming < 1.f, Source);
	if (bKilled)
	{
		Killer = Source;
		// Mort par dégâts (Godot : _take_damage → _die(true)), créditée au héros seulement s'il en est la source
		// (coup, orbe renvoyé, explosion qu'il a provoquée).
		Die(true, IsHero(Source));
		return Applied;
	}
	if (BSEnemyRules::Interrupts(Phase == EBSEnemyPhase::Windup, KnockbackMS, KR, false, IsWindupInterruptible(), AI.InterruptThreshold))
	{
		if (SetPhase(EBSEnemyPhase::Recover))
		{
			BP_OnInterrupted();
		}
	}
	return Applied;
}

bool ABSEnemyBase::InterruptWindup(AActor* Source)
{
	if (!BSEnemyRules::CanInterruptWindup(IsWindingUp(), false, ActorHasTag(TEXT("Boss")), IsWindupInterruptible()))
	{
		return false;
	}
	if (!SetPhase(EBSEnemyPhase::Recover))
	{
		return false;
	}
	BP_OnInterrupted();
	return true;
}

void ABSEnemyBase::Stun(float Seconds)
{
	if (IsDead() || Seconds <= 0.f)
	{
		return;
	}
	const bool bAlready = Phase == EBSEnemyPhase::Stunned;
	if (SetPhase(EBSEnemyPhase::Stunned))
	{
		StunLeft = BSEnemyRules::StunAfter(bAlready, StunLeft, Seconds);
	}
}

bool ABSEnemyBase::IsElite() const
{
	const UBSEliteComponent* Elite = FindComponentByClass<UBSEliteComponent>();
	return Elite && Elite->IsPromoted();
}

float ABSEnemyBase::ReceiveHeal(float Amount)
{
	const float Given = IsDead() ? 0.f : FMath::Clamp(Amount, 0.f, FMath::Max(MaxHealth - Health, 0.f));
	Health += Given;
	HealedTotal += Given;
	return Given;
}

void ABSEnemyBase::SetArena(const FVector& Origin)
{
	ArenaOrigin = Origin;
	bArenaSet = true;
}

FVector ABSEnemyBase::ArenaCentre() const
{
	return ArenaOrigin + BSUnits::GodotXZToUE(AI.ArenaCenter.X, AI.ArenaCenter.Y);
}

FVector ABSEnemyBase::GetFeet() const
{
	return GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

void ABSEnemyBase::SendCue(FBSEnemyCue Cue)
{
	Cue.Enemy = this;
	BSEnemyCues::OnCue().Broadcast(Cue);
}

FVector ABSEnemyBase::NoTarget(float Dt)
{
	switch (Phase)
	{
	case EBSEnemyPhase::Windup:
		SetPhase(EBSEnemyPhase::Recover);
		return FVector::ZeroVector;
	case EBSEnemyPhase::Recover:
		if (BSEnemyRules::Reached(PhaseTime, Data.Recover))
		{
			SetPhase(EBSEnemyPhase::Move);
		}
		return FVector::ZeroVector;
	case EBSEnemyPhase::Move:
	{
		const FVector Home = EnemyBaseFlat(ArenaCentre() - GetActorLocation());
		if (Home.Size() <= BSUnits::Meters(AI.HomeStopDistance))
		{
			return FVector::ZeroVector;
		}
		Face(Home, Dt);
		return Home.GetSafeNormal() * MoveSpeedCm;
	}
	default:
		return Think(Dt); // l'attaque lancée finit, sans viser personne
	}
}

void ABSEnemyBase::MoveBlockedBy(const FHitResult& Impact)
{
	Super::MoveBlockedBy(Impact);
	const UPrimitiveComponent* Wall = Impact.GetComponent();
	if (IsDead() || !Wall || Wall->GetCollisionObjectType() != ECC_WorldStatic)
	{
		return;
	}
	bTouchedDecor = true;
	if (Contacts.Num() < EnemyBaseMaxContacts)
	{
		FContact Contact;
		Contact.At = Impact.ImpactPoint;
		Contact.Normal = Impact.Normal;
		Contact.Speed = BSEnemyRules::WallImpactSpeed(KnockbackVelocity / BSUnits::CmPerMeter, Impact.Normal, AI.WallSlamMaxNormalZ);
		Contacts.Add(Contact);
	}
}

float ABSEnemyBase::ObstacleTop(const FContact& Contact, float LimitCm) const
{
	// Rayon vertical 10 cm derrière la face ; parti de l'intérieur d'un mur, l'obstacle est plus haut que la limite
	const FVector Feet = GetFeet();
	const FVector Behind = Contact.At - EnemyBaseFlat(Contact.Normal).GetSafeNormal() * 10.f;
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSEnemyObstacleTop), false, this);
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, FVector(Behind.X, Behind.Y, Feet.Z + LimitCm + 50.f), FVector(Behind.X, Behind.Y, Feet.Z - 20.f),
		FCollisionObjectQueryParams(ECC_WorldStatic), Params) || Hit.bStartPenetrating)
	{
		return -1.f;
	}
	const float Top = static_cast<float>(Hit.ImpactPoint.Z - Feet.Z);
	return Top < LimitCm ? Top : -1.f;
}

void ABSEnemyBase::CheckWallSlam()
{
	if (!bSlamArmed)
	{
		return;
	}
	if (!CanBeStunned())
	{
		bSlamArmed = false;
		return;
	}
	BSEnemyRules::FWallSlam Slam;
	Slam.bEnabled = AI.bWallSlam;
	Slam.MinSpeed = AI.WallSlamMinSpeed;
	Slam.Stun = AI.WallSlamStun;
	Slam.EliteStun = AI.WallSlamEliteStun;
	for (const FContact& Contact : Contacts)
	{
		const float Seconds = BSEnemyRules::WallSlamStun(Slam, Contact.Speed, IsElite());
		if (Seconds <= 0.f)
		{
			continue;
		}
		bSlamArmed = false;
		KnockbackVelocity = FVector::ZeroVector;
		Stun(Seconds);
		UBSAudioSubsystem::Cue(this, TEXT("enemy.wall_slam"), Contact.At, EnemyId.ToString());
		BSEnemyCues::ShakeNear(this, TEXT("wall_slam"), Contact.At);
		FBSEnemyCue Cue;
		Cue.Kind = EBSEnemyCue::WallSlam;
		Cue.Source = LastPusher;
		Cue.At = Contact.At;
		Cue.Dir = Contact.Normal;
		Cue.Speed = Contact.Speed;
		Cue.Seconds = Seconds;
		Cue.TopCm = FMath::Max(ObstacleTop(Contact, 300.f), 0.f); // au-dessus de 3 m, c'est un mur (enemy_base.gd > _obstacle_top)
		SendCue(Cue);
		return;
	}
	if (KnockbackVelocity.Size2D() < BSUnits::Meters(AI.WallSlamMinSpeed))
	{
		bSlamArmed = false;
	}
}

FVector ABSEnemyBase::SkirtObstacles(const FVector& Desired)
{
	const float LimitCm = BSUnits::Meters(AI.SkirtMaxHeight);
	for (const FContact& Contact : Contacts)
	{
		const FVector Flat = EnemyBaseFlat(Contact.Normal);
		if (Contact.Normal.Z > 0.5 || Flat.SizeSquared() < 0.01 || FVector::DotProduct(Desired, Flat) >= 0.0
			|| ObstacleTop(Contact, LimitCm) <= 20.f)
		{
			continue;
		}
		Skirt.Touch(Desired, Contact.Normal, GetActorLocation());
		break;
	}
	return Skirt.Step(Desired);
}

void ABSEnemyBase::CheckOutOfArena(float Dt)
{
	if (IsDead() || GetFeet().Z >= ArenaOrigin.Z + BSUnits::Meters(AI.OutOfArenaY))
	{
		BelowArenaTime = 0.f;
		return;
	}
	BelowArenaTime += Dt;
	if (BSEnemyRules::Reached(BelowArenaTime, AI.OutOfArenaDelay))
	{
		Die(false, false); // la vague le décompte, sans récompense
	}
}

void ABSEnemyBase::FellOutOfWorld(const UDamageType& DmgType)
{
	if (IsDead())
	{
		Super::FellOutOfWorld(DmgType);
		return;
	}
	Die(false, false);
}

void ABSEnemyBase::Die(bool bByDamage, bool bCreditHero)
{
	if (IsDead())
	{
		return;
	}
	SetPhase(EBSEnemyPhase::Dead);
	HideOmen();
	DesiredVelocity = FVector::ZeroVector;
	KnockbackVelocity = FVector::ZeroVector;
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OnDeath(bByDamage);
	OnDied.Broadcast(this, bCreditHero);
	// Le corps disparaît peu après (enemy_base.gd > _die) ; il n'entre plus dans la séparation ni les requêtes
	SetLifeSpan(FMath::Max(DeathLingerSeconds, 0.05f));
}
