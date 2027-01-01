#include "Hero/Common/BSRosterKitComponent.h"

#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Combat/BSHitGeometry.h"
#include "Combat/BSHittable.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Common/BSKitHitPacket.h"

// Noms préfixés Roster : les espaces anonymes de plusieurs fichiers sont fusionnés par les compilations groupées.
namespace
{
	constexpr double RosterSimStep = 1.0 / 60.0;
	/** Au-delà, l'image a trop traîné : on ne rattrape pas plus de 15 ticks (évite la spirale). */
	constexpr double RosterMaxCatchUp = 0.25;
	constexpr double RosterCm = 100.0;
	/** Appui vers le bas du kick d'un coup droit devant (`camera_kick_model.gd > screen_dir`). */
	constexpr float RosterKickDepthFactor = 0.5f;
	/** Bande verticale des coups et hauteur des disques (`hit_query.gd`), marge du ramassage large (m). */
	constexpr float RosterBandMinZ = -0.4f;
	constexpr float RosterBandMaxZ = 2.2f;
	constexpr float RosterDiscHeight = 2.4f;
	constexpr float RosterGatherMargin = 2.f;
	/** `roster_kit.gd > _clip_path` : arrêt 8 cm avant le mur ; `_floor_point` : de +0,5 m à −6 m. */
	constexpr double RosterWallGap = 0.08;
	constexpr double RosterFloorUp = 0.5;
	constexpr double RosterFloorDown = 6.0;
	/** Hauteur du rayon qui suit l'avance des ticks groupés dans une même image (m, à mi-corps). */
	constexpr double RosterStepProbe = 0.9;

	/**
	 * Premier mur (ou sol) d'un segment en mètres. Comme le rayon de Godot, ignore la forme qui contient le départ : un
	 * croissant déjà dans un pilier repart, il ne se pose pas sur place.
	 */
	bool RosterFirstWall(const UWorld& World, const FVector& From, const FVector& To, const FCollisionQueryParams& Params, FVector& OutPoint)
	{
		TArray<FHitResult> Hits;
		World.LineTraceMultiByObjectType(Hits, From * RosterCm, To * RosterCm, FCollisionObjectQueryParams(ECC_WorldStatic), Params);
		const FHitResult* First = nullptr;
		for (const FHitResult& Hit : Hits)
		{
			if (!Hit.bStartPenetrating && (First == nullptr || Hit.Time < First->Time))
			{
				First = &Hit;
			}
		}
		if (First == nullptr)
		{
			return false;
		}
		OutPoint = First->ImpactPoint / RosterCm;
		return true;
	}

	/** Pieds, rayon et hauteur d'une cible (m) : sa capsule, sinon ses bornes (œuf, objet cassable). */
	void RosterTargetShape(const AActor& Target, FVector& OutFeet, float& OutRadius, float& OutHeight)
	{
		const ACharacter* TargetCharacter = Cast<ACharacter>(&Target);
		if (const UCapsuleComponent* Capsule = TargetCharacter ? TargetCharacter->GetCapsuleComponent() : nullptr)
		{
			const double Half = Capsule->GetScaledCapsuleHalfHeight();
			OutFeet = (Target.GetActorLocation() - FVector(0.0, 0.0, Half)) / RosterCm;
			OutRadius = Capsule->GetScaledCapsuleRadius() / static_cast<float>(RosterCm);
			OutHeight = static_cast<float>(2.0 * Half / RosterCm);
			return;
		}
		FVector Origin;
		FVector Extent;
		Target.GetActorBounds(true, Origin, Extent);
		OutFeet = (Origin - FVector(0.0, 0.0, Extent.Z)) / RosterCm;
		OutRadius = static_cast<float>(FMath::Max(Extent.X, Extent.Y) / RosterCm);
		OutHeight = static_cast<float>(2.0 * Extent.Z / RosterCm);
	}
}

void FBSRosterPresentationTick::ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread,
	const FGraphEventRef& MyCompletionGraphEvent)
{
	if (Target && IsValid(Target))
	{
		Target->UpdateFrozen();
	}
}

UBSRosterKitComponent::UBSRosterKitComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	PresentationTick.bCanEverTick = true;
	PresentationTick.bStartWithTickEnabled = true;
	PresentationTick.TickGroup = TG_PostUpdateWork;
}

const FBSHeroBody& UBSRosterKitComponent::KitBody() const
{
	static const FBSHeroBody Empty;
	return Empty;
}

void UBSRosterKitComponent::RegisterComponentTickFunctions(bool bRegister)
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

bool UBSRosterKitComponent::LoadData(TArray<FString>& OutErrors)
{
	FData Data;
	bool bOk = BSFlatJsonLoader::LoadDataFile(KitHeroFile(), Data.Hero, OutErrors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("hero_controller.json"), Data.Controller, OutErrors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Data.Feedback, OutErrors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("stats.json"), Data.Stats, OutErrors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("loot_items.json"), Data.Loot, OutErrors);
	if (!bOk)
	{
		return false;
	}
	const FBSFlatReader S(Data.Stats, TEXT("stats.json"), OutErrors);
	ChainFree = S.Num(TEXT("damage_chain.free_until"));
	ChainSoftCap = S.Num(TEXT("damage_chain.soft_cap"));

	FBSFlatJson EnemiesJson;
	if (!BSFlatJsonLoader::LoadDataFile(TEXT("enemies.json"), EnemiesJson, OutErrors))
	{
		return false;
	}
	const FBSFlatReader E(EnemiesJson, TEXT("enemies.json"), OutErrors);
	AreaCover.bEnabled = E.OptBool(TEXT("ai.area_cover.enabled"), true);
	AreaCover.OriginLift = E.Opt(TEXT("ai.area_cover.origin_lift_m"), 0.6f);
	AreaCover.TargetLift = E.Opt(TEXT("ai.area_cover.target_lift_m"), 0.9f);
	AreaCover.BossTargetLift = E.Opt(TEXT("ai.area_cover.boss_target_lift_m"), 2.f);
	AreaCover.MinDistance = E.Opt(TEXT("ai.area_cover.min_distance_m"), 0.5f);
	AreaCover.ExemptTags = EnemiesJson.Texts(TEXT("ai.area_cover.exempt_tags"));

	const FBSFlatReader F(Data.Feedback, TEXT("feedback.json"), OutErrors);
	Presentation.HitstopBudgetMs = F.Int(TEXT("hitstop_budget_ms_per_s"));
	Presentation.ShakeMaxOffset = F.Num(TEXT("shake_max_offset"));
	Presentation.ShakeMaxRollDeg = F.Num(TEXT("shake_max_roll_deg"));
	Presentation.ShakeDecayPerS = F.Num(TEXT("shake_decay_per_s"));
	Presentation.KickInS = F.Num(TEXT("shake.kick.in_s"));
	Presentation.KickOutS = F.Num(TEXT("shake.kick.out_s"));
	Presentation.DashFovKickDeg = F.Num(TEXT("dash_fov_kick"));
	Presentation.HitstopReturnS = F.Num(TEXT("hitstop_return.s"));
	Presentation.HitstopReturnMaxM = F.Num(TEXT("hitstop_return.max_m"));
	Presentation.FreezeShakeM = F.Num(TEXT("hitstop_freeze.shake_m"));
	Presentation.FreezeShakeHz = F.Num(TEXT("hitstop_freeze.shake_hz"));
	Presentation.Impact.Read([&F](const TCHAR* Path, float Default) { return F.Opt(Path, Default); });
	FeelValues.Reset();
	for (const FBSFlatJson::FEntry& Entry : Data.Feedback.Entries)
	{
		if (Entry.bIsNumber && (Entry.Key.StartsWith(TEXT("hitstop_ms.")) || Entry.Key.StartsWith(TEXT("shake."))))
		{
			FeelValues.Add(Entry.Key, Entry.Number);
		}
	}

	const FBSFlatReader C(Data.Controller, TEXT("hero_controller.json"), OutErrors);
	Presentation.DashFovLerpK = C.Num(TEXT("dash.fov_lerp_k"));
	Presentation.MeleeSnapDeg = C.Num(TEXT("aim.assist.melee_snap_deg"));
	Presentation.MeleeSnapRangeM = C.Opt(TEXT("aim.assist.melee_snap_range_m"), 4.5f);
	Presentation.bSuperArmor = C.OptBool(TEXT("super_armor.enabled"), false);
	Presentation.bBossesInterrupt = C.OptBool(TEXT("super_armor.bosses_interrupt"), true);
	Presentation.Interrupters = Data.Controller.Texts(TEXT("super_armor.interrupters"));
	return KitLoad(Data, OutErrors) && OutErrors.IsEmpty();
}

void UBSRosterKitComponent::BeginPlay()
{
	Super::BeginPlay();
	Character = Cast<ACharacter>(GetOwner());
	CritStream.Initialize(RandomSeed);
	KitStream.Initialize(RandomSeed + 1);
	TArray<FString> Errors;
	if (!LoadData(Errors))
	{
		for (const FString& Error : Errors)
		{
			UE_LOG(LogBestSlayer, Error, TEXT("%s : %s"), *GetClass()->GetName(), *Error);
		}
		return;
	}
	ResetFeedback();
	PreviousYaw = GetOwner() ? static_cast<float>(GetOwner()->GetActorRotation().Yaw) : 0.f;
	ConfigureMovement();
	bConfigured = true;
}

void UBSRosterKitComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ReleaseFrozen(); // un ennemi figé au moment où le héros disparaît ne doit pas le rester
	Super::EndPlay(EndPlayReason);
}

void UBSRosterKitComponent::ResetFeedback()
{
	Hitstop = FBSHitstopModel(Presentation.HitstopBudgetMs);
	Hitstop.Tiers = Presentation.Impact.Tiers;
	Shake = FBSShakeModel();
	Shake.MaxOffset = Presentation.ShakeMaxOffset;
	Shake.Along = Presentation.Impact.Along;
	Shake.MaxRollDeg = Presentation.ShakeMaxRollDeg;
	Shake.Decay = Presentation.ShakeDecayPerS;
	Kick = FBSCameraKickModel();
	Kick.InS = Presentation.KickInS;
	Kick.OutS = Presentation.KickOutS;
}

void UBSRosterKitComponent::ConfigureMovement()
{
	// Le héros ne bute que sur le décor, jamais sur un combattant (Godot : masque du décor seul). Les coups cherchent par
	// type d'objet : cette réponse ne les change pas
	if (Character.IsValid() && Character->GetCapsuleComponent())
	{
		Character->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}
	UCharacterMovementComponent* Cmc = Character.IsValid() ? Character->GetCharacterMovement() : nullptr;
	if (!Cmc)
	{
		return;
	}
	if (bConfigureCharacterMovement)
	{
		// Le kit impose la vitesse entière, hauteur comprise : ni gravité, ni freinage, ni frottement du moteur
		Cmc->GravityScale = 0.f;
		Cmc->BrakingDecelerationWalking = 0.f;
		Cmc->BrakingDecelerationFalling = 0.f;
		Cmc->BrakingFrictionFactor = 0.f;
		Cmc->GroundFriction = 0.f;
		Cmc->FallingLateralFriction = 0.f;
		Cmc->AirControl = 0.f;
		Cmc->MaxWalkSpeed = KitFastestSpeed() * static_cast<float>(RosterCm) * 1.5f;
		Cmc->bOrientRotationToMovement = false;
		Character->bUseControllerRotationYaw = false;
	}
	// Le mouvement du personnage lit la vitesse imposée par le kit dans la même image
	Cmc->PrimaryComponentTick.AddPrerequisite(this, PrimaryComponentTick);
}

double UBSRosterKitComponent::NowSeconds() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetRealTimeSeconds() : 0.0;
}

bool UBSRosterKitComponent::IsHitstopFrozen() const
{
	return Hitstop.IsFrozen(static_cast<int64>(NowSeconds() * 1000.0));
}

FVector UBSRosterKitComponent::FeetMeters() const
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
	return Feet / RosterCm;
}

void UBSRosterKitComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bConfigured)
	{
		return;
	}
	FollowController();
	// Simulation à pas fixe de 60 Hz, comme le jeu Godot (les durées des JSON sont en ticks)
	Accumulator = FMath::Min(Accumulator + DeltaTime, RosterMaxCatchUp);
	SubTickOffset = FVector::ZeroVector;
	FrameVelocitySum = FVector::ZeroVector;
	FrameTicks = 0;
	while (Accumulator >= RosterSimStep)
	{
		PreviousYaw = KitBodyYaw();
		StepSimulation();
		Accumulator -= RosterSimStep;
	}
	SubTickOffset = FVector::ZeroVector;
	UCharacterMovementComponent* Cmc = Character.IsValid() ? Character->GetCharacterMovement() : nullptr;
	if (Cmc && FrameTicks > 1)
	{
		// Sous 60 images/s, le déplacement de l'image est celui de tous ses ticks, pas du dernier seulement
		LastTickVelocity = Cmc->Velocity;
		SentVelocity = FrameVelocitySum / static_cast<double>(FrameTicks);
		Cmc->Velocity = SentVelocity;
		bSentAverage = true;
	}
	Shake.Step(DeltaTime);
	if (AActor* Owner = GetOwner())
	{
		FRotator Rotation = Owner->GetActorRotation();
		Rotation.Yaw = PreviousYaw + FMath::FindDeltaAngleDegrees(PreviousYaw, KitBodyYaw()) * TickAlpha();
		Owner->SetActorRotation(Rotation);
	}
	UpdateBlink();
	const float FovTarget = IsDashing() ? Presentation.DashFovKickDeg * FMath::Clamp(ScreenShakeSetting, 0.f, 1.f) : 0.f;
	DashFov += (FovTarget - DashFov) * (1.f - FMath::Exp(-Presentation.DashFovLerpK * DeltaTime));
}

void UBSRosterKitComponent::StepSimulation()
{
	if (!bConfigured || bInKitTick)
	{
		return;
	}
	for (auto It = KnownTargets.CreateIterator(); It; ++It)
	{
		if (!It.Value().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	UCharacterMovementComponent* Cmc = Character.IsValid() ? Character->GetCharacterMovement() : nullptr;
	FTickInput In;
	In.bAttackPressed = bPendingAttack;
	In.bAttackHeld = bAttackHeldInput;
	In.bDashPressed = bPendingDash;
	In.bJumpPressed = bPendingJump;
	In.bSkillPressed = bPendingSkill;
	In.bUltimatePressed = bPendingUltimate;
	bPendingAttack = bPendingDash = bPendingJump = bPendingSkill = bPendingUltimate = false;
	In.MoveDir = FVector(MoveInput.X, MoveInput.Y, 0.0).GetClampedToMaxSize(1.0);
	In.AimYawDeg = AimYaw;
	In.AimPitchDeg = AimPitch;
	In.SwingYawDeg = AssistedAimYaw();
	In.Position = FeetMeters() + SubTickOffset;
	In.bGrounded = Cmc ? Cmc->IsMovingOnGround() : true;
	In.Velocity = Cmc ? Cmc->Velocity / RosterCm : FVector::ZeroVector;
	if (bSentAverage)
	{
		bSentAverage = false;
		if (Cmc && (Cmc->Velocity - SentVelocity).SizeSquared() < 1.0)
		{
			In.Velocity = LastTickVelocity / RosterCm; // rien n'a freiné le héros : le kit repart de sa propre vitesse
		}
	}

	bInKitTick = true;
	const FVector Velocity = KitTick(In);
	bInKitTick = false;

	if (Cmc)
	{
		Cmc->Velocity = Velocity * RosterCm;
		FrameVelocitySum += Cmc->Velocity;
		++FrameTicks;
		if (Velocity.Z > 0.0 && Cmc->IsMovingOnGround())
		{
			Cmc->SetMovementMode(MOVE_Falling); // envol, recul : le personnage quitte le sol
		}
	}
	// Deux ticks dans la même image : le second part de là où le premier a mené le héros
	const bool bAirborne = Cmc && !Cmc->IsMovingOnGround();
	// et jamais à travers un mur (ruée pendant une image longue)
	const FVector Step = FVector(Velocity.X, Velocity.Y, bAirborne ? Velocity.Z : 0.0) * RosterSimStep;
	const FVector Chest = FeetMeters() + SubTickOffset + FVector(0.0, 0.0, RosterStepProbe);
	const FVector Reached = ClipPath(Chest, Chest + Step) - Chest;
	SubTickOffset += FVector::DotProduct(Reached, Step) > 0.0 ? Reached : FVector::ZeroVector;
	FlushAfterTick();
}

void UBSRosterKitComponent::FlushAfterTick()
{
	// Copies : un abonné Blueprint peut provoquer un coup reçu ou une réapparition, qui réécrivent ces listes
	const TArray<FBSRosterHitInfo> Hits = MoveTemp(PendingHits);
	PendingHits.Reset();
	const TArray<FBSEnemyHitPacket> Received = MoveTemp(DeferredHits);
	DeferredHits.Reset();
	// Un abonné qui fait réapparaître le héros périme le reste du lot (ResetCount)
	const int32 ResetBefore = ResetCount;
	if (FBSHeroBody* Body = KitMutableBody())
	{
		for (const FBSHeroReflexEvent& Reflex : Body->Reflex.TakeEvents())
		{
			OnHeroReflex.Broadcast(Reflex);
		}
	}
	for (const FBSRosterHitInfo& Info : Hits)
	{
		if (ResetCount == ResetBefore)
		{
			OnRosterHitBP.Broadcast(Info);
		}
	}
	if (ResetCount == ResetBefore)
	{
		KitFlushEvents();
	}
	for (const FBSEnemyHitPacket& Packet : Received)
	{
		if (ResetCount == ResetBefore)
		{
			ReceiveEnemyHit(Packet);
		}
	}
	const TArray<TFunction<void()>> Changes = MoveTemp(DeferredChanges);
	DeferredChanges.Reset();
	for (const TFunction<void()>& Change : Changes)
	{
		Change();
	}
	if (IsDead() && !bDeathAnnounced)
	{
		bDeathAnnounced = true;
		OnHeroDiedBP.Broadcast();
	}
}

float UBSRosterKitComponent::AssistedAimYaw() const
{
	if (!bMeleeAimAssist || Presentation.MeleeSnapDeg <= 0.f)
	{
		return AimYaw;
	}
	const FVector Feet = FeetMeters() + SubTickOffset;
	TArray<FCandidate> Near;
	Gather(Feet, Presentation.MeleeSnapRangeM, false, Near);
	TArray<BSHitGeometry::FAimCandidate> Candidates;
	for (const FCandidate& Candidate : Near)
	{
		BSHitGeometry::FAimCandidate& Aim = Candidates.AddDefaulted_GetRef();
		Aim.Feet = Candidate.Feet;
		Aim.bEnemyProjectile = false;
	}
	return BSHitGeometry::MeleeSnapYaw(Feet, AimYaw, BSHitGeometry::AimAssistPoints(Candidates), Presentation.MeleeSnapDeg,
		Presentation.MeleeSnapRangeM);
}

// ---------------------------------------------------------------- Monde vu par le kit (IBSHeroWorld)

AActor* UBSRosterKitComponent::FindActor(uint64 Key) const
{
	const TWeakObjectPtr<AActor>* Found = KnownTargets.Find(Key);
	return Found ? Found->Get() : nullptr;
}

void UBSRosterKitComponent::Gather(const FVector& CenterMeters, float RadiusMeters, bool bProjectiles,
	TArray<FCandidate>& OutCandidates) const
{
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (!World || !Owner || RadiusMeters <= 0.f)
	{
		return;
	}
	// On ramasse large, la forme exacte du coup est jugée ensuite (BSHitGeometry)
	TArray<FOverlapResult> Overlaps;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSRosterKit), false, Owner);
	// Par type d'objet et non par canal : un boss qui charge ignore le canal Pawn, il doit rester touchable
	FCollisionObjectQueryParams Types(ECC_Pawn);
	Types.AddObjectTypesToQuery(ECC_WorldDynamic);
	World->OverlapMultiByObjectType(Overlaps, CenterMeters * RosterCm, FQuat::Identity, Types,
		FCollisionShape::MakeSphere((RadiusMeters + RosterGatherMargin) * static_cast<float>(RosterCm)), Params);
	TSet<const AActor*> Seen;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* A = Overlap.GetActor();
		if (!IsValid(A) || A == Owner || Seen.Contains(A))
		{
			continue;
		}
		Seen.Add(A);
		const IBSHittable* Hittable = Cast<IBSHittable>(A);
		if (!Hittable || !Hittable->CanReceiveHitFrom(*Owner) || A->ActorHasTag(EnemyProjectileTag) != bProjectiles)
		{
			continue;
		}
		const uint64 Key = static_cast<uint64>(A->GetUniqueID());
		KnownTargets.Add(Key, A);
		FCandidate& Candidate = OutCandidates.AddDefaulted_GetRef();
		Candidate.Key = Key;
		RosterTargetShape(*A, Candidate.Feet, Candidate.Radius, Candidate.Height);
	}
}

template <typename TTest>
void UBSRosterKitComponent::Collect(const FVector& Ref, float RadiusMeters, bool bProjectiles, TTest Test, TArray<uint64>& Out) const
{
	TArray<FCandidate> Candidates;
	Gather(Ref, RadiusMeters, bProjectiles, Candidates);
	// Contrat de IBSHeroWorld : distance croissante, puis identifiant (parties déterministes)
	Candidates.Sort([&Ref](const FCandidate& A, const FCandidate& B)
	{
		const double DistA = (A.Feet - Ref).SizeSquared();
		const double DistB = (B.Feet - Ref).SizeSquared();
		return DistA != DistB ? DistA < DistB : A.Key < B.Key;
	});
	Out.Reset();
	for (const FCandidate& Candidate : Candidates)
	{
		if (Test(Candidate))
		{
			Out.Add(Candidate.Key);
		}
	}
}

FVector UBSRosterKitComponent::ClipPath(const FVector& From, const FVector& To) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return To;
	}
	FVector Wall;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSRosterClip), false, GetOwner());
	if (!RosterFirstWall(*World, From, To, Params, Wall))
	{
		return To;
	}
	return Wall - (To - From).GetSafeNormal() * RosterWallGap;
}

FVector UBSRosterKitComponent::FloorPoint(const FVector& P) const
{
	return FloorPointWithin(P, static_cast<float>(RosterFloorDown));
}

FVector UBSRosterKitComponent::FloorPointWithin(const FVector& P, float Depth) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return P;
	}
	FVector Floor;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSRosterFloor), false, GetOwner());
	const bool bFound = RosterFirstWall(*World, P + FVector(0.0, 0.0, RosterFloorUp), P - FVector(0.0, 0.0, Depth), Params, Floor);
	return bFound ? Floor : P;
}

void UBSRosterKitComponent::QueryDisc(const FVector& CenterFeet, float Radius, TArray<uint64>& Out) const
{
	Collect(CenterFeet, Radius, false, [&](const FCandidate& T)
	{
		return BSHitGeometry::DiscHits(CenterFeet, Radius, RosterDiscHeight, T.Feet, T.Radius, T.Height);
	}, Out);
}

void UBSRosterKitComponent::QuerySweep(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const
{
	Collect(From, static_cast<float>((To - From).Size()) + Radius, false, [&](const FCandidate& T)
	{
		return BSHitGeometry::SweepHits(From, To, Radius, T.Feet, T.Radius, T.Height);
	}, Out);
}

void UBSRosterKitComponent::QueryWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg,
	TArray<uint64>& Out) const
{
	Collect(OriginFeet, Reach, false, [&](const FCandidate& T)
	{
		return BSHitGeometry::WedgeHits(OriginFeet, Dir, Reach, HalfAngleDeg, RosterBandMinZ, RosterBandMaxZ, T.Feet, T.Radius, T.Height);
	}, Out);
}

void UBSRosterKitComponent::QueryWedgePitched(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg,
	float PitchDeg, float PivotHeight, TArray<uint64>& Out) const
{
	Collect(OriginFeet, Reach, false, [&](const FCandidate& T)
	{
		return BSHitGeometry::PitchedWedgeHits(OriginFeet, Dir, Reach, HalfAngleDeg, RosterBandMinZ, RosterBandMaxZ, PitchDeg,
			PivotHeight, T.Feet, T.Radius, T.Height);
	}, Out);
}

void UBSRosterKitComponent::QueryBox(const FVector& OriginFeet, const FVector& Dir, float Length, float HalfWidth,
	TArray<uint64>& Out) const
{
	const FVector Forward = Dir.GetSafeNormal2D();
	Collect(OriginFeet, Length + HalfWidth, false, [&](const FCandidate& T)
	{
		const FVector Rel = T.Feet - OriginFeet;
		const double Along = Rel.X * Forward.X + Rel.Y * Forward.Y;
		const double Side = FMath::Abs(Rel.Y * Forward.X - Rel.X * Forward.Y);
		return Along >= -T.Radius && Along <= Length + T.Radius && Side <= HalfWidth + T.Radius
			&& BSHitGeometry::InVerticalBand(OriginFeet, RosterBandMinZ, RosterBandMaxZ, T.Feet, T.Height);
	}, Out);
}

bool UBSRosterKitComponent::TargetFeet(uint64 Id, FVector& OutFeet) const
{
	const AActor* A = FindActor(Id);
	if (!A)
	{
		return false;
	}
	float Radius = 0.f;
	float Height = 0.f;
	RosterTargetShape(*A, OutFeet, Radius, Height);
	return true;
}

bool UBSRosterKitComponent::TargetCenter(uint64 Id, FVector& OutCenter) const
{
	const AActor* A = FindActor(Id);
	if (!A)
	{
		return false;
	}
	float Radius = 0.f;
	float Height = 0.f;
	RosterTargetShape(*A, OutCenter, Radius, Height);
	OutCenter.Z += 0.5 * Height;
	return true;
}

bool UBSRosterKitComponent::IsAlive(uint64 Id) const
{
	const AActor* A = FindActor(Id);
	if (!A)
	{
		return false;
	}
	if (const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(A))
	{
		return !Enemy->IsDead();
	}
	if (const ABSBossBase* Boss = Cast<ABSBossBase>(A))
	{
		return !Boss->IsDead(); // un boss invulnérable un instant (entrée, changement de phase) garde ses braises
	}
	const IBSHittable* Hittable = Cast<IBSHittable>(A);
	return Hittable && Hittable->CanReceiveHeroHit();
}

bool UBSRosterKitComponent::IsWindingUp(uint64 Id) const
{
	const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(FindActor(Id));
	return Enemy && Enemy->IsWindingUp();
}

bool UBSRosterKitComponent::InterruptWindup(uint64 Id)
{
	ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(FindActor(Id));
	return Enemy && Enemy->InterruptWindup(GetOwner());
}

FBSKitHitResult UBSRosterKitComponent::ApplyHit(uint64 Id, const FBSKitHit& Hit)
{
	FBSKitHitResult Result;
	AActor* A = FindActor(Id);
	IBSHittable* Hittable = Cast<IBSHittable>(A);
	FVector Feet;
	if (!Hittable || !Hittable->CanReceiveHeroHit() || !TargetFeet(Id, Feet))
	{
		return Result;
	}
	if (Hit.bArea && IsBehindCover(*A, Feet, Hit))
	{
		return Result;
	}
	// Tiré à chaque coup critiquable, même sans chance de critique : la suite des tirages ne dépend pas des objets portés
	const bool bCrit = Hit.bCanCrit && CritStream.FRand() < KitCritChance();
	const FBSHitPacket Packet = BSKitHitPacket::Make(Hit, Feet, bCrit, KitCritDamage(), KitDamageStat(), ChainFree, ChainSoftCap,
		GetOwner());
	const bool bWasWindingUp = IsWindingUp(Id);
	Result.Final = Hittable->ReceiveHeroHit(Packet);
	Result.bCrit = Packet.bCrit && Result.Final > 0;
	Result.bKilled = Result.Final > 0 && !IsAlive(Id);
	Result.bInterrupted = Result.Final > 0 && bWasWindingUp && !Result.bKilled && !IsWindingUp(Id);
	if (Hit.StunSeconds > 0.f && Result.Final > 0)
	{
		Stun(Id, Hit.StunSeconds);
	}
	if (Result.Final > 0)
	{
		FBSRosterHitInfo& Info = PendingHits.AddDefaulted_GetRef();
		Info.Target = A;
		Info.FinalDamage = Result.Final;
		Info.bCrit = Result.bCrit;
		Info.bKilled = Result.bKilled;
		Info.bArea = Hit.bArea;
		Info.Blow = Hit.Blow;
		Info.Tag = Packet.TagName;
		Info.DamageType = Packet.DamageType;
		Info.Location = Feet * RosterCm;
		Info.Direction = Packet.Direction;
	}
	return Result;
}

bool UBSRosterKitComponent::IsBehindCover(const AActor& TargetActor, const FVector& TargetFeetMeters, const FBSKitHit& Hit) const
{
	if (!AreaCover.bEnabled || AreaCover.ExemptTags.Contains(Hit.Tag)
		|| (TargetFeetMeters - Hit.From).SizeSquared2D() < static_cast<double>(AreaCover.MinDistance) * AreaCover.MinDistance)
	{
		return false;
	}
	const float TopLift = TargetActor.ActorHasTag(TEXT("Boss")) ? AreaCover.BossTargetLift : AreaCover.TargetLift;
	return !HasClearLine(Hit.From + FVector(0.0, 0.0, AreaCover.OriginLift), TargetFeetMeters + FVector(0.0, 0.0, TopLift));
}

void UBSRosterKitComponent::FollowController()
{
	AController* Current = Character.IsValid() ? Character->GetController() : nullptr;
	if (Current == FollowedController.Get())
	{
		return;
	}
	if (AController* Old = FollowedController.Get())
	{
		RemoveTickPrerequisiteActor(Old);
	}
	if (Current)
	{
		AddTickPrerequisiteActor(Current);
	}
	FollowedController = Current;
}

void UBSRosterKitComponent::Stun(uint64 Id, float Seconds)
{
	if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(FindActor(Id)))
	{
		Enemy->Stun(Seconds);
	}
}

void UBSRosterKitComponent::QueryProjectiles(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const
{
	Collect(From, static_cast<float>((To - From).Size()) + Radius, true, [&](const FCandidate& T)
	{
		return BSHitGeometry::SweepHits(From, To, Radius, T.Feet, T.Radius, T.Height);
	}, Out);
}

void UBSRosterKitComponent::QueryProjectilesWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg,
	TArray<uint64>& Out) const
{
	Collect(OriginFeet, Reach, true, [&](const FCandidate& T)
	{
		return BSHitGeometry::WedgeHits(OriginFeet, Dir, Reach, HalfAngleDeg, RosterBandMinZ, RosterBandMaxZ, T.Feet, T.Radius, T.Height);
	}, Out);
}

bool UBSRosterKitComponent::ReflectProjectile(uint64 Id, const FVector& Dir)
{
	ABSEnemyProjectile* Orb = Cast<ABSEnemyProjectile>(FindActor(Id));
	AActor* Owner = GetOwner();
	if (!Orb || !Owner || !Orb->CanReceiveHeroHit())
	{
		return false;
	}
	// L'orbe repart dans l'axe du corps du héros (ABSEnemyProjectile::ReceiveHeroHit) : on l'aligne le temps du renvoi,
	// puis on rend au corps son orientation (l'arme qui renvoie peut voler loin de lui)
	const FRotator Before = Owner->GetActorRotation();
	Owner->SetActorRotation(FRotator(0.0, BSHitGeometry::YawFromDir(Dir), 0.0));
	FBSHitPacket Packet;
	Packet.From = FeetMeters();
	Packet.Direction = Dir;
	Packet.DamageStat = KitDamageStat();
	Packet.Source = Owner;
	Orb->ReceiveHeroHit(Packet);
	Owner->SetActorRotation(Before);
	return Orb->IsReflected();
}

FVector UBSRosterKitComponent::MoveHero(const FVector& Delta)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FVector::ZeroVector;
	}
	// Les murs arrêtent le pas, pas les ennemis. L'avance des sous-ticks (SubTickOffset) reste à faire par
	// CharacterMovement : elle compte dans le point rendu au kit, pas dans ce déplacement
	Owner->SetActorLocation(Owner->GetActorLocation() + Delta * RosterCm, true);
	return FeetMeters() + SubTickOffset;
}

// ---------------------------------------------------------------- Coups reçus

float UBSRosterKitComponent::ReceiveEnemyHit(const FBSEnemyHitPacket& Packet)
{
	if (!bConfigured)
	{
		return 0.f;
	}
	if (bInKitTick)
	{
		// Riposte immédiate d'une cible pendant que le kit la frappe : résolue juste après le tick
		DeferredHits.Add(Packet);
		return 0.f;
	}
	AActor* Source = Packet.Source.Get();
	const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Source);
	const FString EnemyId = Enemy ? Enemy->EnemyId.ToString() : FString();
	const bool bBoss = Source && Source->ActorHasTag(TEXT("Boss"));

	FBSHeroIncomingHit Incoming;
	Incoming.Damage = Packet.Damage;
	Incoming.Knockback = Packet.Knockback / static_cast<float>(RosterCm);
	Incoming.From = Packet.From / RosterCm;
	Incoming.HeroPosition = FeetMeters();
	Incoming.bPhysical = Packet.DamageType.IsNone() || Packet.DamageType == FName(TEXT("physique"));
	// Même règle que FBSHeroCombat::Interrupts : source inconnue = le coup coupe
	Incoming.bInterrupts = !Presentation.bSuperArmor
		|| (bBoss ? Presentation.bBossesInterrupt : EnemyId.IsEmpty() || Presentation.Interrupters.Contains(EnemyId));
	Incoming.bSoft = Packet.bSoft;
	Incoming.bDuel = Packet.bDuel;
	Incoming.DuelBase = Packet.DuelBase;
	Incoming.DuelStaggerTicks = Packet.DuelStaggerTicks;
	Incoming.SourceId = Source ? static_cast<uint64>(Source->GetUniqueID()) : 0;
	Incoming.bFromProjectile = Packet.Tag == FName(TEXT("projectile"));
	if (Source)
	{
		KnownTargets.Add(Incoming.SourceId, Source); // les épines visent cet ennemi, même si aucune requête ne l'a encore vu
	}
	// Un modificateur (épines, onde) peut frapper ici : la riposte ou la réapparition qu'il provoque attend la fin du tick
	bInKitTick = true;
	const FBSHeroHurtResult R = KitReceiveHit(Incoming);
	bInKitTick = false;
	if (R.bLanded)
	{
		StartHitstop(R.HitstopMs, nullptr);
		if (R.Trauma > 0.f)
		{
			Shake.Axis = KickScreenDir(GetOwner()->GetActorLocation() - Packet.From);
			Shake.Add(R.Trauma);
		}
	}
	const int32 ResetBefore = ResetCount;
	KitFlushEvents();
	if (ResetCount == ResetBefore && R.bDeathPrevented)
	{
		OnHeroDeathPreventedBP.Broadcast(GetHealth(), GetMaxHealth(), Source);
	}
	else if (ResetCount == ResetBefore && R.bLanded && R.Damage < static_cast<float>(R.AfterArmor))
	{
		OnHeroHitAbsorbedBP.Broadcast(static_cast<float>(R.AfterArmor) - R.Damage, R.Damage);
	}
	// Réapparue pendant la diffusion (mort suivie d'un retour immédiat) : ce coup appartient à la vie d'avant
	if (ResetCount == ResetBefore && !R.bDeathPrevented && (R.bLanded || R.bReadDodge))
	{
		FBSHeroHurtInfo Info;
		Info.Taken = R.Taken;
		Info.bLanded = R.bLanded;
		Info.bEvaded = R.bEvaded;
		Info.bReadDodge = R.bReadDodge;
		Info.bKeptAttack = R.bKeptAttack;
		Info.bStaggered = R.bStaggered;
		Info.bDied = R.bDied;
		Info.bSoft = R.bSoft;
		Info.Knockback = R.Knockback;
		Info.Tag = Packet.Tag;
		Info.Health = GetHealth();
		Info.MaxHealth = GetMaxHealth();
		Info.Source = Source;
		Info.SourceId = Packet.SourceId;
		Info.Trauma = R.Trauma;
		OnHeroHurtBP.Broadcast(Info);
	}
	return static_cast<float>(R.AfterArmor);
}

bool UBSRosterKitComponent::AddHurtHook(IBSHeroHurtHook* Hook, int32 Order)
{
	FBSHeroBody* Body = KitMutableBody();
	if (!Body || !Hook)
	{
		return false;
	}
	Body->AddHurtHook(Hook, Order);
	return true;
}

void UBSRosterKitComponent::RemoveHurtHook(IBSHeroHurtHook* Hook)
{
	if (FBSHeroBody* Body = KitMutableBody())
	{
		Body->RemoveHurtHook(Hook);
	}
}

void UBSRosterKitComponent::SurviveLethalHit(float HealthLeft, float InvulnerabilitySeconds)
{
	if (FBSHeroBody* Body = KitMutableBody())
	{
		Body->SurviveLethalHit(HealthLeft, InvulnerabilitySeconds);
	}
}

void UBSRosterKitComponent::RunOrDefer(TFunction<void()> Change)
{
	if (bInKitTick)
	{
		DeferredChanges.Add(MoveTemp(Change));
		return;
	}
	Change();
}

void UBSRosterKitComponent::RespawnHero(FVector ActorLocationCm, float InvulnerabilitySeconds, float HealthRatio)
{
	if (!bConfigured)
	{
		return;
	}
	RunOrDefer([this, ActorLocationCm, InvulnerabilitySeconds, HealthRatio]()
	{
		ApplyRespawn(ActorLocationCm, InvulnerabilitySeconds, HealthRatio);
	});
}

void UBSRosterKitComponent::ApplyRespawn(const FVector& ActorLocationCm, float InvulnerabilitySeconds, float HealthRatio)
{
	++ResetCount;
	bSentAverage = false;
	FrameVelocitySum = FVector::ZeroVector;
	FrameTicks = 0;
	ReleaseFrozen();
	if (AActor* Owner = GetOwner())
	{
		Owner->SetActorLocation(ActorLocationCm, false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (UCharacterMovementComponent* Cmc = Character.IsValid() ? Character->GetCharacterMovement() : nullptr)
	{
		Cmc->StopMovementImmediately(); // une chute en cours à la mort ne continue pas
	}
	Accumulator = 0.0;
	SubTickOffset = FVector::ZeroVector;
	bPendingAttack = bPendingDash = bPendingJump = bPendingSkill = bPendingUltimate = false;
	bDeathAnnounced = false;
	DashFov = 0.f;
	PendingHits.Reset();
	DeferredHits.Reset();
	KitRespawn(InvulnerabilitySeconds, HealthRatio);
	PreviousYaw = KitBodyYaw();
	KitFlushEvents();
	KnownTargets.Reset();
	ResetFeedback();
	UpdateBlink();
	OnHeroRespawnedBP.Broadcast();
}

// ---------------------------------------------------------------- Ressenti (gel, secousse, kick)

void UBSRosterKitComponent::PlayFeel(const FString& HitstopKey, const FString& ShakeKey, const FString& KickKey, uint64 TargetId,
	const FVector& Dir)
{
	const float* const Tuned = HitstopKey.IsEmpty() ? nullptr : FeelValues.Find(TEXT("hitstop_ms.") + HitstopKey);
	// « heavy_crit » n'existe que dans les réglages : sans lui, le critique ordinaire
	const float FreezeMs = Tuned ? *Tuned : HitstopKey == TEXT("heavy_crit") ? FeelValues.FindRef(TEXT("hitstop_ms.crit")) : 0.f;
	const float Trauma = ShakeKey.IsEmpty() ? 0.f : FeelValues.FindRef(TEXT("shake.") + ShakeKey);
	const float KickM = KickKey.IsEmpty() ? 0.f : FeelValues.FindRef(TEXT("shake.kick.") + KickKey + TEXT("_m"));
	StartHitstop(FMath::RoundToInt(FreezeMs), FindActor(TargetId));
	if (Trauma > 0.f)
	{
		Shake.Axis = KickScreenDir(Dir);
		Shake.Add(Trauma);
	}
	if (KickM > 0.f)
	{
		// Sens à l'écran fixé au moment du coup (un dash lancé pendant le kick ne le retourne pas)
		Kick.Kick(static_cast<float>(NowSeconds()), KickM, KickScreenDir(Dir));
	}
	FBSHitFeedbackInfo Info;
	Info.HitstopMs = FMath::RoundToInt(FreezeMs);
	Info.Trauma = Trauma;
	Info.KickCm = KickM * static_cast<float>(RosterCm);
	OnHitFeedbackBP.Broadcast(Info);
}

void UBSRosterKitComponent::StartHitstop(int32 Ms, AActor* TargetActor)
{
	AActor* Owner = GetOwner();
	if (Ms <= 0 || !Owner)
	{
		return;
	}
	const int64 NowMs = static_cast<int64>(NowSeconds() * 1000.0);
	Hitstop.Request(NowMs, Ms);
	if (!Hitstop.IsFrozen(NowMs))
	{
		return; // budget par seconde épuisé
	}
	FreezeActor(Owner, false, FVector::ZeroVector);
	if (IsValid(TargetActor))
	{
		FreezeActor(TargetActor, true, (TargetActor->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D());
	}
}

void UBSRosterKitComponent::FreezeActor(AActor* Actor, bool bShakeTarget, const FVector& ShakeDir)
{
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
		// Regelé pendant son retour : on fige la pose affichée, sans garder le décalage résiduel comme repos
		Entry.RelativeLocation = Existing ? Existing->RelativeLocation : Mesh->GetRelativeLocation();
		Entry.RelativeRotation = Existing ? Existing->RelativeRotation : Mesh->GetRelativeRotation();
		Entry.Mesh = Mesh;
		Entry.FrozenWorld = Mesh->GetComponentLocation();
		Entry.FrozenRotation = Mesh->GetComponentQuat();
		Entry.bShake = bShakeTarget;
		Entry.ShakeDir = ShakeDir;
		Entry.FrozenAt = NowSeconds();
		Mesh->bPauseAnims = true;
		if (Existing)
		{
			*Existing = Entry;
		}
		else
		{
			Frozen.Add(Entry);
		}
	}
}

void UBSRosterKitComponent::UpdateFrozen()
{
	const double Now = NowSeconds();
	const bool bFrozenNow = Hitstop.IsFrozen(static_cast<int64>(Now * 1000.0));
	for (int32 Index = Frozen.Num() - 1; Index >= 0; --Index)
	{
		FFrozenMesh& F = Frozen[Index];
		USkeletalMeshComponent* Mesh = F.Mesh.Get();
		if (!Mesh || !Mesh->GetAttachParent())
		{
			Frozen.RemoveAt(Index);
			continue;
		}
		const FVector SimWorld = Mesh->GetAttachParent()->GetComponentTransform().TransformPosition(F.RelativeLocation);
		const FVector HeldAt = BSHitstopReturn::Held(F.FrozenWorld, SimWorld, Mesh->GetOwner() == GetOwner());
		if (bFrozenNow && !F.bReleased)
		{
			// La cible encaisse : elle tremble dans l'axe du coup (feedback.json > hitstop_freeze)
			FVector Tremble = FVector::ZeroVector;
			if (F.bShake)
			{
				Tremble = F.ShakeDir * (BSHitstopReturn::Recoil(Now, Now - F.FrozenAt, Presentation.Impact.PunchM, Presentation.FreezeShakeM, Presentation.FreezeShakeHz) * RosterCm);
			}
			Mesh->SetWorldLocationAndRotation(HeldAt + Tremble, F.FrozenRotation);
			continue;
		}
		if (!F.bReleased)
		{
			F.bReleased = true;
			F.ReleasedAt = Now;
			F.GapAtRelease = (HeldAt - SimWorld) / RosterCm;
			Mesh->bPauseAnims = false;
			Mesh->SetRelativeRotation(F.RelativeRotation); // l'orientation reprend tout de suite, le corps glisse en place
		}
		const FVector Remaining = BSHitstopReturn::Remaining(F.GapAtRelease, static_cast<float>(Now - F.ReleasedAt),
			Presentation.HitstopReturnS, Presentation.HitstopReturnMaxM);
		if (Remaining.IsNearlyZero())
		{
			Mesh->SetRelativeLocation(F.RelativeLocation);
			Frozen.RemoveAt(Index);
		}
		else
		{
			Mesh->SetWorldLocation(SimWorld + Remaining * RosterCm);
		}
	}
}

void UBSRosterKitComponent::ReleaseFrozen()
{
	for (const FFrozenMesh& F : Frozen)
	{
		if (USkeletalMeshComponent* Mesh = F.Mesh.Get())
		{
			Mesh->bPauseAnims = false;
			Mesh->SetRelativeLocationAndRotation(F.RelativeLocation, F.RelativeRotation);
		}
	}
	Frozen.Reset();
}

FVector2D UBSRosterKitComponent::KickScreenDir(const FVector& WorldDir) const
{
	// `camera_kick_model.gd > screen_dir` : composante latérale, léger appui vers le bas pour la profondeur
	const FVector Flat = WorldDir.GetSafeNormal2D();
	if (!bHasCameraYaw || Flat.IsNearlyZero())
	{
		return FVector2D::ZeroVector;
	}
	const FRotationMatrix Cam(FRotator(0.0, LastCameraYaw, 0.0));
	const FVector2D V(FVector::DotProduct(Flat, Cam.GetUnitAxis(EAxis::Y)),
		-RosterKickDepthFactor * FMath::Abs(FVector::DotProduct(Flat, Cam.GetUnitAxis(EAxis::X))));
	return V.GetSafeNormal();
}

FVector UBSRosterKitComponent::GetCameraFeedback(FRotator CameraRotation) const
{
	LastCameraYaw = static_cast<float>(CameraRotation.Yaw);
	bHasCameraYaw = true;
	const float Now = static_cast<float>(NowSeconds());
	const FVector S = Shake.Offset(Now, ScreenShakeSetting);
	const FVector2D K = Kick.Offset(Now, ScreenShakeSetting);
	return FVector((S.X + K.X) * RosterCm, (S.Y + K.Y) * RosterCm, S.Z);
}

void UBSRosterKitComponent::UpdateBlink()
{
	if (!bBlinkOnHurt || !Character.IsValid() || !Character->GetMesh())
	{
		return;
	}
	// Clignotement pendant l'invulnérabilité après un coup reçu, tous les 3 ticks (`hero_tick.gd`)
	const int32 Left = IsDead() ? 0 : KitBody().HurtIframesLeft();
	const bool bHide = Left > 0 && (Left / 3) % 2 == 1;
	if (bHide != bBlinkHidden)
	{
		bBlinkHidden = bHide;
		Character->GetMesh()->SetHiddenInGame(bHide, true);
	}
}
