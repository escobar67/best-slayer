#include "Enemies/BSEnemyBase.h"

#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Bosses/BSBossHitTag.h"
#include "Combat/BSCombatMath.h"
#include "Combat/BSEnemyHit.h"
#include "Combat/BSHitGeometry.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Data/BSGamePaths.h"
#include "Enemies/BSEnemyCrowd.h"
#include "Enemies/BSEnemyCues.h"
#include "Enemies/Elites/BSEliteComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Hero/Common/BSFlatJson.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/BSNetFixedZone.h"
#include "Vfx/BSVfxDanger.h"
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

	/** Data/plaques_armure.json, lu une fois pour toute la foule. */
	const FBSFlatJson& EnemyArmorPlates()
	{
		static const FBSFlatJson Json = []
		{
			FBSFlatJson Read;
			TArray<FString> Errors;
			BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/plaques_armure.json")), Read, Errors);
			for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("Plaques d'armure : %s"), *Error); }
			return Read;
		}();
		return Json;
	}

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
	{
		const auto Rule = [this](const TCHAR* Key, float Default) { return AI.GetReaction(FName(Key), Default); };
		const auto Own = [this](const TCHAR* Key, float Default) { return Data.GetNumber(FName(Key), Default); };
		Reaction = FBSHitReactionTuning::FromData(Rule);
		Reaction.HeavyTags = AI.FinalHitTags;
		Poise.Begin(FBSPoiseTuning::FromData(Rule, Data.GetNumber(TEXT("poise.max"), 0.f), IsElite()));
		Late.T = FBSLateTuning::FromData(LateKind, Own);
		if (const UBSEliteComponent* Elite = FindComponentByClass<UBSEliteComponent>(); Elite && Elite->IsPromoted())
		{
			Elite->TuneBrain(Late.T);
		}
		FBSStreamDice Dice(Rng);
		Late.Arm(bEarlyLesson ? FMath::Max(Wave, Late.T.Wave) : Wave, Dice);
	}
	LastYaw = GetActorRotation().Yaw;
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
	ShowLayer(TEXT("Late"), bLateShown, false, nullptr);
	ShowLayer(TEXT("Plates"), bPlatesShown, false, nullptr);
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
	if (bLeftArena) { StepGone(DeltaSeconds); }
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
		StepShown(DeltaSeconds);
	}
}

void ABSEnemyBase::BeginExit(const FBSSurvivorExit& Route)
{
	if (IsDead() || IsLeaving() || !Route.IsOn())
	{
		return;
	}
	Exit = Route;
	Exit.KeepPace(BSUnits::Meters(Data.Speed));
	StrideMax = Exit.Pace;
	ExitT = LastShiver = 0.f;
	bStandGuard = false;
	// L'étourdissement coupe tout ce qu'il préparait : bond, mèche, cône, fissures, deuxième attaque
	SetPhase(EBSEnemyPhase::Stunned);
	SetLateNow(false);
	DropOmens();
	DesiredVelocity = KnockbackVelocity = FVector::ZeroVector;
	SetPhase(EBSEnemyPhase::Move); // sur ses jambes : il tremble, recule ou court
}

void ABSEnemyBase::DropOmens()
{
	HideOmen();
	OnExitBegun();
}

void ABSEnemyBase::StepExit(float Dt)
{
	ExitT += Dt;
	const FVector Feet = GetFeet();
	const FVector Run = Exit.Run(ExitT, Feet);
	if (Exit.Leaves(ExitT, Feet))
	{
		Leave(Exit.Gone(Feet, Run));
		return;
	}
	const bool bRuns = Exit.Style == EBSExitStyle::Flee && ExitT >= Exit.StartS;
	Face(bRuns ? Run : Exit.Away * -1.0, Dt); // il recule en regardant ce qui arrive ; un fuyard lui tourne le dos
	if (const float Shiver = Exit.Shiver(ExitT) - LastShiver; Shiver != 0.f)
	{
		AddActorWorldRotation(FRotator(0.0, static_cast<double>(Shiver), 0.0));
		LastShiver += Shiver;
	}
	ApplyDesiredVelocity(bRuns ? SkirtObstacles(Separate(Run)) : Run, Dt);
	Contacts.Reset();
	bTouchedDecor = false;
	PrevLocation = GetActorLocation();
	OnStep(Dt); // son corps vit encore : le Fissureur ressort de terre, la lanterne du Soigneur retombe
}

void ABSEnemyBase::ShowLeaving(const FBSSurvivorExit& Route)
{
	if (!IsDead() && Route.IsOn()) { Leave(Route); }
}

void ABSEnemyBase::Leave(const FBSSurvivorExit& Route)
{
	Exit = Route;
	ExitT = 0.f;
	bLeftArena = true; // hors des règles dès maintenant ; la phase ne passe jamais à « mort » : ni dépouille, ni cri, ni gerbe
	DropOmens();
	SetTelegraph(0.f);
	DesiredVelocity = KnockbackVelocity = FVector::ZeroVector;
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Route.Style == EBSExitStyle::Flee) { GetCharacterMovement()->Velocity = Route.Away * static_cast<double>(Route.SpeedCm); } // lue par l'animation
	GoneScale = GetActorScale3D();
	GoneFacing = FRotator(0.0, GetActorRotation().Yaw, 0.0);
	OnLeft.Broadcast(this);
	SetLifeSpan(Route.MoveS + 0.1f);
}

void ABSEnemyBase::StepGone(float Dt)
{
	ExitT += Dt;
	const float Size = Exit.Size(ExitT);
	const FVector At = Exit.FeetAt(ExitT) + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	SetActorScale3D(GoneScale * static_cast<double>(Size));
	SetActorLocationAndRotation(At, GoneFacing + FRotator(static_cast<double>(Exit.Tilt(ExitT)), 0.0, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
}

void ABSEnemyBase::StepAI(float Dt)
{
	++TicksAlive;
	PhaseTime += Dt;
	if (IsLeaving() && !IsDead())
	{
		StepExit(Dt);
		return;
	}
	if (IsDecisionTick() || !HasTarget())
	{
		AcquireTarget();
	}
	CheckWallSlam();
	KnockbackVelocity = FMath::VInterpConstantTo(KnockbackVelocity, FVector::ZeroVector, Dt, BSUnits::Meters(KnockbackDecayMS2));
	Flinch.Step(Reaction, Dt);
	Poise.Step(Dt);
	ShowPlates(Poise.LostPlates());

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
		if (Phase == EBSEnemyPhase::Move && Flinch.IsFlinching())
		{
			break; // il encaisse : ni pas, ni décision
		}
		if (bStandGuard)
		{
			Face(TargetOffset(), Dt);
			break;
		}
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
	SetLateNow(bLateNow && NewPhase != EBSEnemyPhase::Move && NewPhase != EBSEnemyPhase::Stunned && NewPhase != EBSEnemyPhase::Dead);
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
	FBSEnemyIntent Intent;
	if (!StepLate(Sense, Dt, Dice, Intent))
	{
		Intent = Brain.Step(Sense, Dt, Dice);
	}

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
		SetLateNow(Late.IsRunning());
	}
	const auto Act = [this, &Intent]()
	{
		if (Intent.Action == EBSEnemyAction::Late)
		{
			UBSEliteComponent* Elite = Intent.Enters(EBSEnemyPhase::Active) && !Intent.bDie ? FindComponentByClass<UBSEliteComponent>() : nullptr;
			if (Elite)
			{
				Elite->NotifyAttack(LateOrigin() + Forward() * FMath::Min(0.5f * (Late.T.Near + Late.T.Far), 400.f), DamageScale);
			}
			PerformLate(Intent);
		}
		else
		{
			PerformAction(Intent);
		}
	};
	bool bActed = Intent.Action == EBSEnemyAction::None;
	for (int32 i = 0; i < Intent.NumPhases && !IsDead(); ++i)
	{
		SetPhase(Intent.Phases[i]);
		if (!bActed)
		{
			bActed = true;
			Act();
		}
	}
	if (!bActed && !IsDead())
	{
		Act();
	}
	if (Intent.Enters(EBSEnemyPhase::Windup))
	{
		BP_OnWindupStart(WindupDuration, TelegraphColor);
	}
	if (!bLateNow)
	{
		OnIntent(Intent);
	}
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

FName BSEnemyWorld::IdOf(const AActor* Actor)
{
	if (const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Actor)) { return Enemy->EnemyId; }
	const ABSBossBase* Boss = Cast<ABSBossBase>(Actor);
	return Boss ? Boss->BossId : FName();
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
		UBSEnemyCrowd::Sense(*this, Crowd, BSUnits::Meters(AI.SeparationDistance), AI.SeparationLookahead);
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
	if (!Hero || IsLeaving())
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
				BlastEnemy(*Enemy, Damage, KnockbackMS, Center, Credit);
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

void ABSEnemyBase::BlastEnemy(ABSEnemyBase& Enemy, float Damage, float KnockbackMS, const FVector& Center, AActor* Credit)
{
	// Godot passe par Combat.hit : la résistance de la victime compte, son armure seulement si le coup est physique (F1)
	const bool bPhysical = Data.DamageType.IsNone() || Data.DamageType == TEXT("physique");
	const float Resolved = static_cast<float>(BSCombatMath::ResolveDamage(Damage / FMath::Max(DamageScale, 0.01f), 1.f, false, 2.f,
		Enemy.Data.GetResistance(Data.DamageType), Enemy.Data.Armor, bPhysical));
	Enemy.ApplyResolvedHit(Resolved, KnockbackMS, Center, true, Credit ? Credit : this);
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
		Packet.Source.Get(), BSBossHitTag::Of(Packet.TagName, Packet.Tag));
	return FMath::RoundToInt(Applied);
}

float ABSEnemyBase::ApplyResolvedHit(float Damage, float KnockbackMS, const FVector& From, bool bArea, AActor* Source, FName Tag)
{
	if (IsDead() || IsInvulnerableNow())
	{
		return 0.f;
	}
	const float Incoming = IncomingMultiplier(From, bArea); // lu une fois : un coup paré ne sonne qu'une fois (E07)
	UBSEliteComponent* Elite = FindComponentByClass<UBSEliteComponent>();
	const float Kept = Elite ? Elite->PassOn(Damage * Incoming, Source) : Damage * Incoming; // Parasite : un voisin prend le reste
	const float Applied = FMath::Min(Kept, Health);
	Health -= Applied;
	if (IsHero(Source))
	{
		bStandGuard = false;
		TargetPicker.Cfg = AI.Targeting;
		TargetPicker.RecordHit(Source->GetUniqueID(), AIClock(), Damage * Incoming);
	}

	const float KR = Data.KnockbackResist;
	const FVector Away = EnemyBaseFlat(GetActorLocation() - From).GetSafeNormal();
	LastBlow = Away;
	LastBlowAt = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const FVector Push = Away * BSUnits::Meters(KnockbackMS * (1.f - KR));
	const bool bPushed = BSEnemyRules::PushWins(KnockbackVelocity, Push, Reaction.bStrongestPush);
	if (bPushed)
	{
		KnockbackVelocity = Push;
	}

	BSEnemyRules::FWallSlam Slam;
	Slam.bEnabled = AI.bWallSlam;
	Slam.MinKnockback = AI.WallSlamMinKnockback;
	const bool bArms = CanBeStunned() && !Away.IsNearlyZero()
		&& BSEnemyRules::WallSlamArms(Slam, BSCombatMath::EffectiveKnockback(KnockbackMS, KR), IsHero(Source));
	// Un petit coup pendant le vol ne désarme plus le choc qu'un gros coup a armé (CheckWallSlam l'éteint quand il ralentit)
	bSlamArmed = bArms || (Reaction.bStrongestPush && bSlamArmed);

	if (IsHero(Source) && KnockbackMS > 0.f && bPushed)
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
	const EBSEnemyPhase Struck = Phase;
	const bool bSteadied = IsSteadied();
	if (!bSteadied)
	{
		TakeReaction(KnockbackMS, Reaction.IsFinal(Tag, KnockbackMS), Incoming < 1.f);
	}
	if (Phase == Struck && !bSteadied
		&& BSEnemyRules::Interrupts(Phase == EBSEnemyPhase::Windup, KnockbackMS, KR, false, IsWindupInterruptible(), AI.InterruptThreshold))
	{
		if (SetPhase(EBSEnemyPhase::Recover))
		{
			BP_OnInterrupted();
		}
	}
	if (Elite && IsHero(Source) && KnockbackMS >= Reaction.MinKnockback)
	{
		Elite->NotifyStruck(AIClock());
	}
	if (!IsDead())
	{
		OnStruck(Source, Tag, KnockbackMS, From, bArea);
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

void ABSEnemyBase::StunFromItem(float Seconds)
{
	static const FName Rest(TEXT("hit_reaction.item_stun_rest_s"));
	static const FName EliteMult(TEXT("hit_reaction.item_stun_elite_mult"));
	if (!IsDead()) { Stun(BSEnemyRules::ItemStun(Seconds, AI.GetReaction(Rest), AI.GetReaction(EliteMult, 1.f), IsElite(), AIClock(), ItemStunReadyAt)); }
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
	FBSEnemyCue Cue;
	Cue.Kind = EBSEnemyCue::Died;
	Cue.At = GetGroundPoint();
	SendCue(Cue);
	OnDied.Broadcast(this, bCreditHero);
	// Le corps disparaît peu après (enemy_base.gd > _die) ; il n'entre plus dans la séparation ni les requêtes
	SetLifeSpan(FMath::Max(DeathLingerSeconds, 0.05f));
}

// ---------------------------------------------------------------- Prise de coup

void ABSEnemyBase::TakeReaction(float KnockbackMS, bool bFinal, bool bGuarded)
{
	if (Poise.IsOn())
	{
		// Une mèche allumée ne se laisse pas arrêter : sa jauge ne s'use pas
		if (!CanBeStunned() || !Poise.Take(KnockbackMS, bFinal, bGuarded))
		{
			ShowPlates(Poise.LostPlates());
			return;
		}
		ShowPlates(FBSPoise::Plates);
		Stun(Poise.GetBreakS());
		FBSEnemyCue Cue;
		Cue.Kind = EBSEnemyCue::PoiseBreak;
		Cue.At = GetActorLocation();
		Cue.Seconds = Poise.GetBreakS();
		SendCue(Cue);
		return;
	}
	if (bGuarded || !Reaction.IsOn())
	{
		return;
	}
	if (Phase == EBSEnemyPhase::Move || Phase == EBSEnemyPhase::Recover)
	{
		Flinch.Take(Reaction, KnockbackMS, bFinal);
		return;
	}
	// Un coup final casse la préparation d'un petit corps ; il s'y habitue comme aux sursauts. Un coup lancé va au bout.
	if (Phase == EBSEnemyPhase::Windup && Reaction.bHeavyInterrupts && bFinal && IsWindupInterruptible()
		&& Flinch.Take(Reaction, KnockbackMS, bFinal) > 0.f && SetPhase(EBSEnemyPhase::Recover))
	{
		BP_OnInterrupted();
	}
}

bool ABSEnemyBase::IsSteadied() const
{
	return Reaction.IsOn() && UBSEliteComponent::IsHardened(*this);
}

void ABSEnemyBase::ShowPlates(int32 Lost)
{
	if (Lost > ShownPlates)
	{
		PlateAge = 0.f;
		const bool bBroke = Lost >= FBSPoise::Plates;
		const FVector At = GetActorLocation() + FVector(0.0, 0.0, bBroke ? 20.0 : 50.0);
		if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
		{
			Vfx->Play(At, 0.9f, [&At, bBroke](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::PlateBurst(Sim, Cfg, At, bBroke); });
		}
		UBSAudioSubsystem::Cue(this, bBroke ? TEXT("enemy.poise_break") : TEXT("enemy.poise_plate"), At, EnemyId.ToString());
		if (bBroke)
		{
			BSEnemyCues::ShakeNear(this, TEXT("wall_slam"), At);
		}
	}
	ShownPlates = Lost;
}

bool ABSEnemyBase::FindRestJoint(const USkeletalMeshComponent& Body, const FString& Bone, FName& OutName, FTransform& OutJoint)
{
	const USkeletalMesh* Model = Body.GetSkeletalMeshAsset();
	int32 Index = Body.GetBoneIndex(FName(*Bone));
	if (Index == INDEX_NONE)
	{
		Index = Body.GetBoneIndex(FName(*Bone.Replace(TEXT("mixamorig:"), TEXT("mixamorig_"))));
	}
	if (!Model || Index == INDEX_NONE)
	{
		return false;
	}
	const FReferenceSkeleton& Rest = Model->GetRefSkeleton();
	OutName = Body.GetBoneName(Index);
	OutJoint = Rest.GetRefBonePose()[Index];
	for (int32 Up = Rest.GetParentIndex(Index); Up >= 0; Up = Rest.GetParentIndex(Up))
	{
		OutJoint = OutJoint * Rest.GetRefBonePose()[Up];
	}
	return true;
}

void ABSEnemyBase::FitPlates()
{
	const USkeletalMeshComponent* Body = GetMesh();
	if (bArmorSought || !Body || !Body->GetSkeletalMeshAsset())
	{
		return;
	}
	bArmorSought = true;
	FTransform Joint;
	if (!Armor.Load(EnemyArmorPlates(), EnemyId.ToString()) || !FindRestJoint(*Body, Armor.Bone, ArmorBone, Joint))
	{
		Armor.Rest.Reset();
		UE_LOG(LogBestSlayer, Warning, TEXT("%s : plaques d'armure non posées (type ou os absent)"), *EnemyId.ToString());
		return;
	}
	const double BodyScale = FMath::Max(Body->GetRelativeScale3D().Z, 1.0e-3);
	for (FBSArmorPlate& Plate : Armor.Rest)
	{
		Plate.At = Joint.InverseTransformPosition(Plate.At / BodyScale);
		Plate.Out = Joint.InverseTransformVectorNoScale(Plate.Out);
	}
}

void ABSEnemyBase::DrawPlates(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const
{
	const BSEnemyFx::FView View{Camera, AIClock(), EnergyRef};
	const FTransform Bone = GetMesh()->GetSocketTransform(ArmorBone);
	TArray<FBSArmorPlate> Worn;
	for (const FBSArmorPlate& Plate : Armor.Rest)
	{
		FBSArmorPlate& Now = Worn.AddDefaulted_GetRef();
		Now.At = Bone.TransformPosition(Plate.At);
		Now.Out = Bone.TransformVectorNoScale(Plate.Out).GetSafeNormal();
	}
	BSEnemyFx::PoisePlates(Glow, Dust, Worn, ShownPlates, PlateAge, static_cast<double>(Armor.SizeCm) * GetActorScale3D().Z, View);
}

void ABSEnemyBase::StepShown(float Dt)
{
	PlateAge += Dt;
	if (ShownPlates > 0) { FitPlates(); }
	ShowLayer(TEXT("Plates"), bPlatesShown, ShownPlates > 0 && !IsDead() && !IsInvulnerableNow(), &ABSEnemyBase::DrawPlates);

	const float Yaw = GetActorRotation().Yaw;
	const float Rate = FMath::FindDeltaAngleDegrees(LastYaw, Yaw) / FMath::Max(Dt, 0.001f);
	LastYaw = Yaw;
	YawRate += (Rate - YawRate) * FMath::Min(Dt * 12.f, 1.f);
	Gait = BSEnemyRules::GaitOf(GetVelocity() - KnockbackVelocity, Forward(), YawRate, Gait);
}

FVector2D ABSEnemyBase::GetMoveAxes() const
{
	const FVector Walk = EnemyBaseFlat(GetVelocity() - KnockbackVelocity) / FMath::Max(MoveSpeedCm, 1.f);
	const FVector Fwd = Forward();
	const FVector2D Axes(Walk.Y * Fwd.X - Walk.X * Fwd.Y, Walk.X * Fwd.X + Walk.Y * Fwd.Y);
	return Axes.Size() > 1.0 ? Axes.GetSafeNormal() : Axes;
}

void ABSEnemyBase::ShowLayer(const TCHAR* Layer, bool& bShown, bool bShow, void (ABSEnemyBase::*Draw)(const FVector&, float, FBSVfxMesh&, FBSVfxMesh&) const)
{
	ABSVfxWorld* Vfx = bShown != bShow ? ABSVfxWorld::Find(this) : nullptr;
	if (!Vfx)
	{
		return;
	}
	bShown = bShow;
	const FName Key(*FString::Printf(TEXT("Enemy%s_%u"), Layer, GetUniqueID()));
	if (!bShow)
	{
		Vfx->SetOverlay(Key, nullptr);
		return;
	}
	Vfx->SetOverlay(Key, [WeakThis = TWeakObjectPtr<ABSEnemyBase>(this), Draw, EnergyRef = Vfx->GetEnergyRef()](const FVector& Camera, FBSVfxMesh& Glow, FBSVfxMesh& Dust)
	{
		if (const ABSEnemyBase* Enemy = WeakThis.Get())
		{
			(Enemy->*Draw)(Camera, EnergyRef, Glow, Dust);
		}
	});
}

void ABSEnemyBase::Shove(const FVector& PushCmS)
{
	const FVector Push = EnemyBaseFlat(PushCmS);
	if (!IsDead() && BSEnemyRules::PushWins(KnockbackVelocity, Push, true))
	{
		KnockbackVelocity = Push;
	}
}

bool ABSEnemyBase::HasRoomAt(const FVector& Feet) const
{
	// Relevé de quelques centimètres : une pente douce n'est pas un mur
	constexpr double Lift = 8.0;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSEnemyRoom), false, this);
	for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
	{
		Params.AddIgnoredActor(*It);
	}
	const FCollisionShape Body = GetCapsuleComponent()->GetCollisionShape();
	return !GetWorld()->OverlapBlockingTestByChannel(Feet + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + Lift), FQuat::Identity, ECC_Pawn, Body, Params);
}

void ABSEnemyBase::JumpTo(const FVector& Feet)
{
	SetActorLocation(Feet + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), false, nullptr, ETeleportType::TeleportPhysics);
	PrevLocation = GetActorLocation();
	KnockbackVelocity = FVector::ZeroVector;
	bSlamArmed = false;
	Contacts.Reset();
	Skirt.Drop();
	bCrowdKnown = false;
}

// ---------------------------------------------------------------- Deuxième attaque

bool ABSEnemyBase::StepLate(const FBSEnemySense& Sense, float Dt, IBSEnemyDice& Dice, FBSEnemyIntent& Out)
{
	if (!Late.IsArmed())
	{
		return false;
	}
	bool bAllowed = false;
	if (Late.WantsNow(Sense) && Sense.bLineOfSight)
	{
		bAllowed = true;
		if (LateKind == EBSLateKind::PearlWire)
		{
			TArray<FBSLateAlly> Allies;
			TArray<ABSEnemyBase*> Actors;
			GatherLateAllies(Allies, Actors);
			const int32 Chosen = BSLateRules::WireAlly(Late.T, GetFeet(), GetFeet() + TargetOffset(), Allies);
			LateAlly = Chosen == INDEX_NONE ? nullptr : Actors[Chosen];
			bAllowed = LateAlly.IsValid();
		}
	}
	if (LateKind == EBSLateKind::PearlWire && Late.IsRunning() && Phase != EBSEnemyPhase::Recover)
	{
		// Le fil casse : allié mort ou parti trop loin. En préparation, il se dissipe sans frapper.
		const ABSEnemyBase* Ally = LateAlly.Get();
		if (!Ally || Ally->IsDead() || Ally->IsInvulnerableNow() || (Ally->GetFeet() - GetFeet()).Size2D() > Late.T.SnapLength)
		{
			LateAlly = nullptr;
			Late.CutShort();
			if (Phase == EBSEnemyPhase::Windup)
			{
				Out.Go(EBSEnemyPhase::Recover);
				return true;
			}
		}
	}
	return Late.Step(Sense, Dt, Dice, bAllowed, Out);
}

void ABSEnemyBase::SetLateNow(bool bNow)
{
	const bool bOpens = bNow && !bLateNow;
	if (OverlayInstance && bNow != bLateNow)
	{
		OverlayInstance->SetVectorParameterValue(TEXT("Color"), BSVfxDanger::Seen(bNow ? LateColor() : TelegraphColor));
	}
	bLateNow = bNow;
	if (bOpens)
	{
		LateFloor.Close();
		UBSAudioSubsystem::Cue(this, TEXT("enemy.late_warn"), LateOrigin(), EnemyId.ToString());
		FBSEnemyCue Cue;
		Cue.Kind = EBSEnemyCue::LateOpen;
		Cue.At = LateOrigin();
		Cue.Dir = Forward();
		Cue.Seconds = WindupDuration;
		Cue.Other = LateAlly;
		SendCue(Cue);
	}
	const bool bWire = LateKind == EBSLateKind::PearlWire;
	const bool bDrawn = bNow && (bOpens || Phase == EBSEnemyPhase::Windup || (bWire && Phase == EBSEnemyPhase::Active));
	ShowLayer(TEXT("Late"), bLateShown, bDrawn, &ABSEnemyBase::DrawLate);
}

TArray<FBSAttackZone> ABSEnemyBase::LateZones() const
{
	const FVector From = LateOrigin();
	if (LateKind == EBSLateKind::PearlWire)
	{
		const ABSEnemyBase* Ally = LateAlly.Get();
		const FVector Along = Ally ? EnemyBaseFlat(Ally->GetFeet() - From) : FVector::ZeroVector;
		return Along.IsNearlyZero() ? TArray<FBSAttackZone>() : BSLateRules::Zones(Late.T, From, Along, static_cast<float>(Along.Size()));
	}
	return BSLateRules::BodyZones(Late.T, From, Forward());
}

TArray<FBSAttackZone> ABSEnemyBase::DangerZones() const
{
	return bLateNow && !IsDead() && BSDangerRules::IsLive(Phase) ? LateZones() : TArray<FBSAttackZone>();
}

void ABSEnemyBase::GatherLateAllies(TArray<FBSLateAlly>& OutAllies, TArray<ABSEnemyBase*>& OutActors) const
{
	for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
	{
		ABSEnemyBase* Other = *It;
		if (Other == this || Other->IsDead() || Other->IsInvulnerableNow() || Other->ActorHasTag(TEXT("Boss")))
		{
			continue;
		}
		FBSLateAlly Ally;
		Ally.Index = OutActors.Num();
		Ally.Feet = Other->GetFeet();
		Ally.bFlying = Other->IsFlying();
		Ally.bShooter = Other->LateKind == EBSLateKind::GuardOrb || Other->LateKind == EBSLateKind::Recall;
		OutAllies.Add(Ally);
		OutActors.Add(Other);
	}
}

int32 ABSEnemyBase::StrikeZones(const TArray<FBSAttackZone>& Zones, float Damage, float KnockbackMS, bool bPull, FName Tag, TMap<TWeakObjectPtr<AActor>, float>* Burns)
{
	TSet<AActor*> Done;
	int32 Count = 0;
	for (const FBSAttackZone& Zone : Zones)
	{
		for (AActor* Hero : HeroesNear(Zone.Middle(), Zone.ReachCm() + 200.f))
		{
			const FVector Feet = Hero->GetActorLocation() - FVector(0.0, 0.0, Hero->GetSimpleCollisionHalfHeight());
			if (Done.Contains(Hero) || !Zone.Contains(Feet) || BSEnemyWorld::CoveredFromArea(GetWorld(), AI.AreaCover, Tag, Zone.Origin, Feet))
			{
				continue;
			}
			Done.Add(Hero);
			const float* Ready = Burns ? Burns->Find(Hero) : nullptr;
			if (Ready && AIClock() < *Ready)
			{
				continue;
			}
			const FVector Out = EnemyBaseFlat(Hero->GetActorLocation() - Zone.Origin).GetSafeNormal();
			const FVector From = bPull ? Hero->GetActorLocation() + Out * 100.0 : Hero->GetActorLocation() - Out * 100.0;
			// Coop : un invité sorti à temps sur son écran n'est pas touché
			const FBSNetFixedZone Fixed([Zones](const AActor& Who)
			{
				const FVector Stands = Who.GetActorLocation() - FVector(0.0, 0.0, Who.GetSimpleCollisionHalfHeight());
				return Zones.ContainsByPredicate([&Stands](const FBSAttackZone& Z) { return Z.Contains(Stands); });
			});
			if (HitHero(Hero, Damage, KnockbackMS, From, true, false, Tag) > 0.f)
			{
				++Count;
				if (Burns)
				{
					Burns->Add(Hero, AIClock() + Late.T.RehitS);
				}
			}
			if (IsDead())
			{
				return Count; // une riposte l'a tué
			}
		}
	}
	return Count;
}

float ABSEnemyBase::LateDamage() const
{
	return Late.T.OwnDamage > 0.f ? Late.T.OwnDamage * DamageScale : Data.Damage * Late.T.DamageMult;
}

void ABSEnemyBase::PerformLate(const FBSEnemyIntent& Intent)
{
	if (Intent.Enters(EBSEnemyPhase::Active))
	{
		ShowLateRelease();
	}
	StrikeZones(LateZones(), LateDamage(), Late.T.KnockbackMS, LateKind == EBSLateKind::Recall, TEXT("late"));
}

FLinearColor ABSEnemyBase::LateColor() const
{
	const FLinearColor* Own = Data.Colors.Find(TEXT("late_attack.color"));
	return Own ? *Own : TelegraphColor;
}

void ABSEnemyBase::ShowLateRelease()
{
	const FVector At = LateOrigin();
	const FLinearColor Color = BSVfxDanger::Seen(LateColor());
	const TArray<FBSAttackZone> Zones = LateZones();
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
	{
		FBSFloorPatch Floor;
		Floor.Open(At, Late.T.Far + 60.f, FloorProbe());
		Vfx->Play(At, 1.2f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::ZoneBurst(Sim, Cfg, Zones, Floor, LateKind, Color); });
	}
	UBSAudioSubsystem::Cue(this, FString::Printf(TEXT("late.%s"), *EnemyId.ToString()), At, EnemyId.ToString());
	BSEnemyCues::ShakeNear(this, LateKind == EBSLateKind::FourFuses ? TEXT("petard_explosion") : TEXT("wall_slam"), At);
}

void ABSEnemyBase::DrawLate(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const
{
	const FVector From = LateOrigin();
	const BSEnemyFx::FView View{Camera, AIClock(), EnergyRef};
	const FLinearColor Color = BSVfxDanger::Seen(LateColor());
	const float Share = Phase == EBSEnemyPhase::Windup ? FMath::Clamp(PhaseTime / FMath::Max(WindupDuration, 0.01f), 0.f, 1.f) : 1.f;
	const TArray<FBSAttackZone> Zones = LateZones();
	if (Zones.Num() == 0)
	{
		return;
	}
	if (!LateFloor.IsAround(From))
	{
		LateFloor.Open(From, Late.T.Far + 60.f, FloorProbe());
	}
	for (const FBSAttackZone& Zone : Zones)
	{
		BSEnemyFx::AttackZone(Glow, Zone, LateFloor, Share, LateKind, View, Color);
	}
}
