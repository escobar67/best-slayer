#include "Hero/Breche/BSBrecheComponent.h"

#include "BestSlayer.h"
#include "Combat/BSCombatMath.h"
#include "Combat/BSHitGeometry.h"
#include "Combat/BSHittable.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Engine/DamageEvents.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Common/BSKitHitPacket.h"

namespace
{
	constexpr double SimStep = 1.0 / 60.0;
	/** Au-delà, l'image a trop traîné : on ne rattrape pas plus de 15 ticks. */
	constexpr double MaxCatchUp = 0.25;
	constexpr float Cm = 100.f;
	/** Hauteur des disques (`hit_query.gd > disc`) et bande des secteurs (`wedge`). */
	constexpr float DiscHeight = 2.4f;
	constexpr float WedgeMinZ = -0.4f;
	constexpr float WedgeMaxZ = 2.2f;
	/** `_clip_path` : on s'arrête 8 cm avant le mur ; `_floor_point` : de 0,5 m au-dessus à 6 m en dessous. */
	constexpr float ClipBackoff = 0.08f;
	constexpr float FloorUp = 0.5f;
	constexpr float FloorDown = 6.f;
	/** Gel d'image des cibles : dilatation du temps presque nulle (le corps tremble sur place, pas d'IA). */
	constexpr float FreezeDilation = 0.02f;
	/** Appui vers le bas du kick (`camera_kick_model.gd > screen_dir`). */
	constexpr float KickDepthFactor = 0.5f;

	FBSBrecheEventInfo ToInfo(const FBSBrecheEventData& E)
	{
		FBSBrecheEventInfo I;
		I.Kind = static_cast<EBSBrecheEventKind>(static_cast<uint8>(E.Type));
		I.Step = E.Step;
		I.Side = E.Side;
		I.Direction = E.Dir;
		I.From = E.From * Cm;
		I.To = E.To * Cm;
		I.RadiusCm = E.Radius * Cm;
		I.DurationS = E.Duration;
		I.Ratio = E.Ratio;
		I.bFlag = E.bFlag;
		I.Name = FName(*E.Name);
		return I;
	}
}

UBSBrecheComponent::UBSBrecheComponent()
	: Hitstop(160)
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UBSBrecheComponent::BeginPlay()
{
	Super::BeginPlay();
	Character = Cast<ACharacter>(GetOwner());
	Random.Initialize(RandomSeed);

	TArray<FString> Errors;
	FBSFlatJson HeroJson;
	FBSFlatJson ControllerJson;
	FBSFlatJson FeedbackJson;
	bool bOk = BSFlatJsonLoader::LoadDataFile(TEXT("heroes/breche.json"), HeroJson, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("hero_controller.json"), ControllerJson, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), FeedbackJson, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("stats.json"), StatsJson, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("loot_items.json"), LootJson, Errors);
	bOk = bOk && FBSBrecheConfig::Parse(HeroJson, ControllerJson, FeedbackJson, LootJson, Config, Errors);
	if (!bOk)
	{
		for (const FString& Error : Errors)
		{
			UE_LOG(LogBestSlayer, Error, TEXT("Breche : %s"), *Error);
		}
		return;
	}
	Kit.Configure(Config, StatsJson, this);
	Hitstop = FBSHitstopModel(FeedbackJson.IntOr(TEXT("hitstop_budget_ms_per_s"), 160));
	Shake.MaxOffset = FeedbackJson.NumberOr(TEXT("shake_max_offset"), Shake.MaxOffset);
	Shake.MaxRollDeg = FeedbackJson.NumberOr(TEXT("shake_max_roll_deg"), Shake.MaxRollDeg);
	Shake.Decay = FeedbackJson.NumberOr(TEXT("shake_decay_per_s"), Shake.Decay);
	Kick.InS = FeedbackJson.NumberOr(TEXT("shake.kick.in_s"), Kick.InS);
	Kick.OutS = FeedbackJson.NumberOr(TEXT("shake.kick.out_s"), Kick.OutS);
	MeleeSnapDeg = ControllerJson.NumberOr(TEXT("aim.assist.melee_snap_deg"), 0.f);
	MeleeSnapRangeM = ControllerJson.NumberOr(TEXT("aim.assist.melee_snap_range_m"), 0.f);
	ChainFree = StatsJson.NumberOr(TEXT("damage_chain.free_until"), ChainFree);
	ChainSoftCap = StatsJson.NumberOr(TEXT("damage_chain.soft_cap"), ChainSoftCap);
	bConfigured = true;

	if (Character.IsValid())
	{
		if (UCharacterMovementComponent* Cmc = Character->GetCharacterMovement())
		{
			if (bConfigureCharacterMovement)
			{
				// Le kit impose la vitesse à chaque tick : pas de freinage moteur, gravité du jeu Godot
				Cmc->GravityScale = Config.Body.GravityMultiplier;
				Cmc->BrakingDecelerationWalking = 0.f;
				Cmc->BrakingDecelerationFalling = 0.f;
				Cmc->BrakingFrictionFactor = 0.f;
				Cmc->GroundFriction = 0.f;
				Cmc->FallingLateralFriction = 0.f;
				Cmc->AirControl = 0.f;
				Cmc->MaxWalkSpeed = FMath::Max3(Config.RamSpeed, Config.LeapSpeed, Config.PlungeFallSpeed) * Cm * 1.5f;
				Cmc->bOrientRotationToMovement = false;
				Character->bUseControllerRotationYaw = false;
			}
			Cmc->PrimaryComponentTick.AddPrerequisite(this, PrimaryComponentTick);
		}
	}
}

void UBSBrecheComponent::ResetBreche()
{
	Kit.Reset();
	bDeathAnnounced = false;
	Hitstop.Reset();
	Shake.Trauma = 0.f;
	UpdateFreeze();
}

bool UBSBrecheComponent::ApplyLootItem(FName ItemId)
{
	const FString Id = ItemId.ToString();
	const int32 Count = LootJson.ArrayNum(TEXT("items"));
	for (int32 I = 0; I < Count; ++I)
	{
		const FString Prefix = FBSFlatJson::Key(TEXT("items"), I);
		if (LootJson.TextOr(FBSFlatJson::Key(Prefix, TEXT("id")), FString()) != Id)
		{
			continue;
		}
		const FString StatsPrefix = FBSFlatJson::Key(Prefix, TEXT("stats")) + TEXT(".");
		TArray<FString> Keys;
		TArray<float> Values;
		for (const FBSFlatJson::FEntry& Entry : LootJson.Entries)
		{
			if (Entry.bIsNumber && Entry.Key.StartsWith(StatsPrefix))
			{
				Keys.Add(Entry.Key.RightChop(StatsPrefix.Len()));
				Values.Add(Entry.Number);
			}
		}
		Kit.ApplyItemStats(StatsJson, Keys, Values, Id);
		const FString Special = LootJson.TextOr(FBSFlatJson::Key(Prefix, TEXT("special")), FString());
		if (!Special.IsEmpty())
		{
			Kit.SetSpecial(Special, Kit.SpecialCount(Special) + 1);
		}
		return true;
	}
	UE_LOG(LogBestSlayer, Warning, TEXT("Breche : objet %s absent de loot_items.json"), *Id);
	return false;
}

void UBSBrecheComponent::RemoveLootItem(FName ItemId)
{
	const FString Id = ItemId.ToString();
	Kit.RemoveItem(Id);
	const int32 Count = LootJson.ArrayNum(TEXT("items"));
	for (int32 I = 0; I < Count; ++I)
	{
		const FString Prefix = FBSFlatJson::Key(TEXT("items"), I);
		if (LootJson.TextOr(FBSFlatJson::Key(Prefix, TEXT("id")), FString()) == Id)
		{
			const FString Special = LootJson.TextOr(FBSFlatJson::Key(Prefix, TEXT("special")), FString());
			if (!Special.IsEmpty())
			{
				Kit.SetSpecial(Special, FMath::Max(Kit.SpecialCount(Special) - 1, 0));
			}
			return;
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Tick

void UBSBrecheComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bConfigured)
	{
		return;
	}
	Accumulator = FMath::Min(Accumulator + DeltaTime, MaxCatchUp);
	while (Accumulator >= SimStep)
	{
		StepSimulation();
		Accumulator -= SimStep;
	}
	Shake.Step(DeltaTime);
	UpdateFacing(DeltaTime);
	UpdateFreeze();
}

FVector UBSBrecheComponent::FeetMeters() const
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

void UBSBrecheComponent::StepSimulation()
{
	UCharacterMovementComponent* Cmc = Character.IsValid() ? Character->GetCharacterMovement() : nullptr;
	FBSBrecheTickInput In;
	In.bAttackPressed = bPendingAttack;
	In.bAttackHeld = bAttackHeldInput || bPendingAttack;
	In.bDashPressed = bPendingDash;
	In.bJumpPressed = bPendingJump;
	In.bSkillPressed = bPendingSkill;
	In.bUltimatePressed = bPendingUltimate;
	bPendingAttack = bPendingDash = bPendingJump = bPendingSkill = bPendingUltimate = false;
	In.MoveDir = FVector(MoveInput.X, MoveInput.Y, 0.f).GetClampedToMaxSize(1.f);
	In.AimYawDeg = AimYaw;
	In.SwingYawDeg = (In.bAttackPressed || Kit.IsAttacking()) ? AssistedAimYaw() : AimYaw;
	In.bHasSwingYaw = true;
	In.Position = FeetMeters();
	In.bGrounded = Cmc ? Cmc->IsMovingOnGround() : true;
	In.Velocity = Cmc ? Cmc->Velocity / Cm : FVector::ZeroVector;
	// Le bélier s'arrête net contre un mur : le mouvement a été bloqué au tick précédent
	In.bOnWall = bWasBlocked;

	Kit.Tick(In);

	if (Cmc)
	{
		const FBSCombatMoveOutput& Move = Kit.GetMove();
		FVector V = Move.Velocity * Cm;
		if (!Move.bOverrideZ)
		{
			V.Z = Cmc->Velocity.Z;
		}
		Cmc->Velocity = V;
		if (Move.bOverrideZ && Move.Velocity.Z > 0.f && Cmc->IsMovingOnGround())
		{
			Cmc->SetMovementMode(MOVE_Falling);
		}
		// Mur devant pendant le bélier : un rayon court dans l'axe (ce que Godot lit par is_on_wall)
		bWasBlocked = false;
		if (Kit.IsRamming())
		{
			const FVector Flat(V.X, V.Y, 0.f);
			const FVector Chest = GetOwner()->GetActorLocation();
			const FVector Ahead = Chest + Flat * SimStep + Flat.GetSafeNormal() * (Character->GetCapsuleComponent()
				? Character->GetCapsuleComponent()->GetScaledCapsuleRadius() : 40.f);
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(BSBrecheWall), false, GetOwner());
			bWasBlocked = GetWorld() && GetWorld()->LineTraceSingleByChannel(Hit, Chest, Ahead, WallChannel, Params);
		}
	}

	for (const FBSBrecheEventData& Event : Kit.GetEvents())
	{
		Broadcast(Event);
	}
	ApplyFeedback(Kit.GetFeedback());
	if (Kit.GetBody().IsDead() && !bDeathAnnounced)
	{
		bDeathAnnounced = true;
		OnHeroDiedBP.Broadcast();
	}
}

void UBSBrecheComponent::Broadcast(const FBSBrecheEventData& E)
{
	switch (E.Type)
	{
	case EBSBrecheEvent::SwingStart:
	case EBSBrecheEvent::RamStart:
	case EBSBrecheEvent::Push:
	case EBSBrecheEvent::PlungeStart:
	case EBSBrecheEvent::SkillThrow:
		bSnapFacing = true;
		KickWorldDir = E.Dir;
		break;
	default:
		break;
	}
	OnBrecheEventBP.Broadcast(ToInfo(E));
}

float UBSBrecheComponent::AssistedAimYaw() const
{
	if (!bMeleeAimAssist || MeleeSnapDeg <= 0.f)
	{
		return AimYaw;
	}
	TArray<FCandidate> Found;
	const FVector Feet = FeetMeters();
	Gather(Feet, MeleeSnapRangeM, Found);
	TArray<BSHitGeometry::FAimCandidate> Candidates;
	for (const FCandidate& C : Found)
	{
		const AActor* A = C.Actor.Get();
		BSHitGeometry::FAimCandidate& Aim = Candidates.AddDefaulted_GetRef();
		Aim.Feet = C.Feet;
		Aim.bEnemyProjectile = A && A->ActorHasTag(EnemyProjectileTag);
	}
	return BSHitGeometry::MeleeSnapYaw(Feet, AimYaw, BSHitGeometry::AimAssistPoints(Candidates), MeleeSnapDeg, MeleeSnapRangeM);
}

void UBSBrecheComponent::UpdateFacing(float DeltaTime)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	const float TargetYaw = BSHitGeometry::YawFromDir(Kit.Facing());
	FRotator Rot = Owner->GetActorRotation();
	if (bSnapFacing)
	{
		bSnapFacing = false;
		Rot.Yaw = TargetYaw;
	}
	else
	{
		const float Alpha = 1.f - FMath::Exp(-Config.TurnSpeed * DeltaTime);
		Rot.Yaw = Rot.Yaw + FMath::FindDeltaAngleDegrees(static_cast<float>(Rot.Yaw), TargetYaw) * Alpha;
	}
	Owner->SetActorRotation(Rot);
}

// ---------------------------------------------------------------------------------------------------------------------
// Ressenti

void UBSBrecheComponent::ApplyFeedback(const FBSHitFeedback& Fb)
{
	const double Now = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
	if (Fb.HitstopMs > 0)
	{
		Hitstop.Request(static_cast<int64>(Now * 1000.0), Fb.HitstopMs);
	}
	if (Fb.Trauma > 0.f)
	{
		Shake.Add(Fb.Trauma);
	}
	if (Fb.KickM > 0.f)
	{
		const FVector Flat(KickWorldDir.X, KickWorldDir.Y, 0.f);
		const FRotationMatrix CamM(FRotator(0.f, LastCameraYaw, 0.f));
		FVector2D Dir = FVector2D::ZeroVector;
		if (Flat.SizeSquared() > 1e-6f)
		{
			const FVector F = Flat.GetSafeNormal();
			Dir = FVector2D(static_cast<float>(FVector::DotProduct(F, CamM.GetUnitAxis(EAxis::Y))),
				-KickDepthFactor * FMath::Abs(static_cast<float>(FVector::DotProduct(F, CamM.GetUnitAxis(EAxis::X)))));
			Dir = Dir.SizeSquared() > 1e-6f ? Dir.GetSafeNormal() : FVector2D::ZeroVector;
		}
		Kick.Kick(static_cast<float>(Now), Fb.KickM, Dir);
	}
}

bool UBSBrecheComponent::IsHitstopFrozen() const
{
	const double Now = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
	return Hitstop.IsFrozen(static_cast<int64>(Now * 1000.0));
}

void UBSBrecheComponent::UpdateFreeze()
{
	// Le héros garde la main (la simulation n'est jamais gelée, comme Godot depuis l'audit du 2026-12-04, point 33) :
	// seul son squelette s'arrête ; les cibles touchées ralentissent presque à l'arrêt
	const bool bFrozen = IsHitstopFrozen();
	if (Character.IsValid() && Character->GetMesh())
	{
		Character->GetMesh()->bPauseAnims = bFrozen;
	}
	if (!bFrozen)
	{
		for (const TWeakObjectPtr<AActor>& Weak : FrozenActors)
		{
			if (AActor* A = Weak.Get())
			{
				A->CustomTimeDilation = 1.f;
			}
		}
		FrozenActors.Reset();
	}
}

FVector UBSBrecheComponent::GetCameraFeedback(FRotator CameraRotation) const
{
	LastCameraYaw = static_cast<float>(CameraRotation.Yaw);
	const double Now = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
	const FVector S = Shake.Offset(static_cast<float>(Now), ScreenShakeSetting);
	const FVector2D K = Kick.Offset(static_cast<float>(Now), ScreenShakeSetting);
	return FVector((S.X + K.X) * Cm, (S.Y + K.Y) * Cm, S.Z);
}

float UBSBrecheComponent::GetStockRatio() const
{
	const float Cap = Kit.StockCap();
	return Cap > 0.f ? Kit.StoredImpact() / Cap : 0.f;
}

FVector UBSBrecheComponent::GetRempartPose(int32 Side, float& OutSpinDeg, bool& bOutInFlight) const
{
	const FBSRempartPose Pose = Kit.RempartPose(Side, FeetMeters());
	OutSpinDeg = Pose.SpinDeg;
	bOutInFlight = Pose.bInFlight;
	return Pose.Position * Cm;
}

// ---------------------------------------------------------------------------------------------------------------------
// Coups reçus

float UBSBrecheComponent::ReceiveEnemyHit(const FBSEnemyHitPacket& Packet)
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
	FBSHeroIncomingHit Hit;
	Hit.Damage = Packet.Damage;
	Hit.Knockback = Packet.Knockback / Cm;
	Hit.From = Packet.From / Cm;
	Hit.HeroPosition = FeetMeters();
	Hit.bPhysical = Packet.DamageType.IsNone() || Packet.DamageType == FName(TEXT("physique"));
	// Super-armure (`hero_hurt.gd > keeps_attack`) : boss toujours, ennemis de la liste, source inconnue
	const bool bBoss = Source && Source->ActorHasTag(TEXT("Boss"));
	Hit.bInterrupts = !Config.bSuperArmor || EnemyId.IsEmpty() || (bBoss && Config.bBossesInterrupt)
		|| Config.SuperArmorInterrupters.Contains(EnemyId);
	Hit.bSoft = Packet.bSoft;
	// Orbe du Tireur (`BSEnemyProjectile.cpp`) : étiquette « projectile », Source = le tireur ; le kit en décide
	Hit.bFromProjectile = Packet.Tag == FName(TEXT("projectile")) || Cast<ABSEnemyProjectile>(Source) != nullptr;
	if (Source)
	{
		Hit.SourceId = static_cast<uint64>(Source->GetUniqueID());
		FCandidate C;
		C.Actor = Source;
		C.Id = Hit.SourceId;
		Known.Add(C.Id, C);
	}
	const FBSHeroHurtResult R = Kit.ReceiveHit(Hit);
	if (R.HitstopMs > 0 && GetWorld())
	{
		Hitstop.Request(static_cast<int64>(GetWorld()->GetRealTimeSeconds() * 1000.0), R.HitstopMs);
	}
	if (R.Trauma > 0.f)
	{
		Shake.Add(R.Trauma);
	}
	if (R.Taken > 0 || R.bReadDodge || R.bAbsorbed || R.bEvaded)
	{
		FBSBrecheHurtInfo Info;
		Info.Taken = R.Taken;
		Info.bEvaded = R.bEvaded;
		Info.bReadDodge = R.bReadDodge;
		Info.bAbsorbed = R.bAbsorbed;
		Info.bStaggered = R.bStaggered;
		Info.bDied = R.bDied;
		Info.bSoft = R.bSoft;
		Info.Tag = Packet.Tag;
		Info.Health = Kit.GetBody().GetHealth();
		Info.MaxHealth = Kit.GetBody().GetMaxHealth();
		Info.Source = Packet.Source.Get();
		OnHeroHurtBP.Broadcast(Info);
	}
	// Encaissé en garde sans perte de PV : l'orbe doit quand même éclater sur le rempart (elle n'éclate que si > 0)
	return R.bAbsorbed && R.Taken <= 0 ? KINDA_SMALL_NUMBER : static_cast<float>(R.Taken);
}

// ---------------------------------------------------------------------------------------------------------------------
// IBSHeroWorld

FVector UBSBrecheComponent::ClipPath(const FVector& From, const FVector& To) const
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return To;
	}
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSBrecheClip), false, GetOwner());
	if (!W->LineTraceSingleByChannel(Hit, From * Cm, To * Cm, WallChannel, Params))
	{
		return To;
	}
	return Hit.ImpactPoint / Cm - (To - From).GetSafeNormal() * ClipBackoff;
}

FVector UBSBrecheComponent::FloorPoint(const FVector& P) const
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return P;
	}
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSBrecheFloor), false, GetOwner());
	const FVector Start = (P + FVector(0, 0, FloorUp)) * Cm;
	const FVector End = (P - FVector(0, 0, FloorDown)) * Cm;
	return W->LineTraceSingleByChannel(Hit, Start, End, WallChannel, Params) ? Hit.ImpactPoint / Cm : P;
}

void UBSBrecheComponent::Gather(const FVector& CenterMeters, float RadiusMeters, TArray<FCandidate>& Out) const
{
	UWorld* W = GetWorld();
	AActor* Owner = GetOwner();
	if (!W || !Owner || RadiusMeters <= 0.f)
	{
		return;
	}
	// Ramassage large (+2 m), la forme exacte est jugée ensuite par BSHitGeometry
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSBrecheTargets), false, Owner);
	W->OverlapMultiByChannel(Overlaps, CenterMeters * Cm, FQuat::Identity, TargetChannel,
		FCollisionShape::MakeSphere((RadiusMeters + 2.f) * Cm), Params);
	TSet<AActor*> Seen;
	for (const FOverlapResult& O : Overlaps)
	{
		AActor* A = O.GetActor();
		if (!A || A == Owner || Seen.Contains(A) || !IsValid(A) || A->ActorHasTag(EnemyProjectileTag))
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
		C.Id = static_cast<uint64>(A->GetUniqueID());
		if (const ACharacter* Ch = Cast<ACharacter>(A); Ch && Ch->GetCapsuleComponent())
		{
			const float Half = Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			C.Feet = (A->GetActorLocation() - FVector(0.f, 0.f, Half)) / Cm;
			C.Radius = Ch->GetCapsuleComponent()->GetScaledCapsuleRadius() / Cm;
			C.Height = 2.f * Half / Cm;
		}
		else
		{
			FVector Origin;
			FVector Extent;
			A->GetActorBounds(true, Origin, Extent);
			C.Feet = (Origin - FVector(0.f, 0.f, Extent.Z)) / Cm;
			C.Radius = static_cast<float>(FMath::Max(Extent.X, Extent.Y) / Cm);
			C.Height = static_cast<float>(2.0 * Extent.Z / Cm);
		}
		Known.Add(C.Id, C);
		Out.Add(C);
	}
	// Déterminisme : par distance au centre, puis par identifiant
	Out.Sort([&CenterMeters](const FCandidate& L, const FCandidate& R)
	{
		const double DL = FVector::DistSquared(L.Feet, CenterMeters);
		const double DR = FVector::DistSquared(R.Feet, CenterMeters);
		return DL == DR ? L.Id < R.Id : DL < DR;
	});
}

const UBSBrecheComponent::FCandidate* UBSBrecheComponent::FindCandidate(uint64 Id) const
{
	const FCandidate* C = Known.Find(Id);
	return C && C->Actor.IsValid() ? C : nullptr;
}

AActor* UBSBrecheComponent::ActorOf(uint64 Id) const
{
	const FCandidate* C = FindCandidate(Id);
	return C ? C->Actor.Get() : nullptr;
}

void UBSBrecheComponent::QueryDisc(const FVector& CenterFeet, float Radius, TArray<uint64>& Out) const
{
	TArray<FCandidate> Found;
	Gather(CenterFeet, Radius, Found);
	for (const FCandidate& C : Found)
	{
		if (BSHitGeometry::DiscHits(CenterFeet, Radius, DiscHeight, C.Feet, C.Radius, C.Height))
		{
			Out.Add(C.Id);
		}
	}
}

void UBSBrecheComponent::QuerySweep(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const
{
	TArray<FCandidate> Found;
	Gather((From + To) * 0.5f, (To - From).Size() * 0.5f + Radius, Found);
	for (const FCandidate& C : Found)
	{
		if (BSHitGeometry::SweepHits(From, To, Radius, C.Feet, C.Radius, C.Height))
		{
			Out.Add(C.Id);
		}
	}
}

void UBSBrecheComponent::QueryWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, TArray<uint64>& Out) const
{
	TArray<FCandidate> Found;
	Gather(OriginFeet, Reach, Found);
	for (const FCandidate& C : Found)
	{
		if (BSHitGeometry::WedgeHits(OriginFeet, Dir, Reach, HalfAngleDeg, WedgeMinZ, WedgeMaxZ, C.Feet, C.Radius, C.Height))
		{
			Out.Add(C.Id);
		}
	}
}

void UBSBrecheComponent::QueryBox(const FVector& OriginFeet, const FVector& Dir, float Length, float HalfWidth, TArray<uint64>& Out) const
{
	const FVector F = FVector(Dir.X, Dir.Y, 0.f).GetSafeNormal();
	const FVector S(-F.Y, F.X, 0.f);
	TArray<FCandidate> Found;
	Gather(OriginFeet + F * (Length * 0.5f), Length * 0.5f + HalfWidth, Found);
	for (const FCandidate& C : Found)
	{
		const FVector Rel(C.Feet.X - OriginFeet.X, C.Feet.Y - OriginFeet.Y, 0.f);
		const double Along = FVector::DotProduct(Rel, F);
		const double Across = FVector::DotProduct(Rel, S);
		const bool bBand = C.Feet.Z + C.Height >= OriginFeet.Z + WedgeMinZ && C.Feet.Z <= OriginFeet.Z + WedgeMaxZ;
		if (bBand && Along >= -C.Radius && Along <= Length + C.Radius && FMath::Abs(Across) <= HalfWidth + C.Radius)
		{
			Out.Add(C.Id);
		}
	}
}

bool UBSBrecheComponent::TargetFeet(uint64 Id, FVector& OutFeet) const
{
	const FCandidate* C = FindCandidate(Id);
	if (!C)
	{
		return false;
	}
	OutFeet = C->Feet;
	return true;
}

bool UBSBrecheComponent::TargetCenter(uint64 Id, FVector& OutCenter) const
{
	const FCandidate* C = FindCandidate(Id);
	if (!C)
	{
		return false;
	}
	OutCenter = C->Feet + FVector(0, 0, C->Height * 0.5f);
	return true;
}

bool UBSBrecheComponent::IsAlive(uint64 Id) const
{
	const AActor* A = ActorOf(Id);
	const IBSHittable* H = Cast<IBSHittable>(A);
	return A && (!H || H->CanReceiveHeroHit());
}

bool UBSBrecheComponent::IsWindingUp(uint64 Id) const
{
	const ABSEnemyBase* E = Cast<ABSEnemyBase>(ActorOf(Id));
	return E && E->GetPhase() == EBSEnemyPhase::Windup;
}

bool UBSBrecheComponent::InterruptWindup(uint64 /*Id*/)
{
	// Brèche n'interrompt rien de lui-même (le recul des remparts le fait déjà côté ennemi)
	return false;
}

FBSKitHitResult UBSBrecheComponent::ApplyHit(uint64 Id, const FBSKitHit& Hit)
{
	FBSKitHitResult R;
	const FCandidate* C = FindCandidate(Id);
	AActor* A = C ? C->Actor.Get() : nullptr;
	if (!A)
	{
		return R;
	}
	const FBSHeroStats& Stats = Kit.GetStats();
	const float CritChance = Stats.GetOr(TEXT("crit_chance"), 0.f);
	const float CritDamage = Stats.GetOr(TEXT("crit_damage"), 2.f);
	R.bCrit = Hit.bCanCrit && CritChance > 0.f && Random.FRand() < CritChance;
	const FBSHitPacket Packet = BSKitHitPacket::Make(Hit, C->Feet, R.bCrit, CritDamage, Kit.DamageStat(), ChainFree,
		ChainSoftCap, GetOwner());
	if (IBSHittable* Hittable = Cast<IBSHittable>(A))
	{
		R.Final = Hittable->ReceiveHeroHit(Packet);
	}
	else
	{
		// Repli : dégâts sans armure par TakeDamage, recul par LaunchCharacter
		R.Final = BSCombatMath::ResolveDamage(Packet.BaseDamage, Packet.DamageStat, Packet.bCrit, Packet.CritDamage, 0.f, 0.f, Packet.bPhysical);
		if (R.Final > 0)
		{
			FHitResult HitResult;
			HitResult.ImpactPoint = C->Feet * Cm;
			HitResult.ImpactNormal = -Packet.Direction;
			const FPointDamageEvent DamageEvent(static_cast<float>(R.Final), HitResult, Packet.Direction, nullptr);
			APawn* Instigator = Cast<APawn>(GetOwner());
			A->TakeDamage(static_cast<float>(R.Final), DamageEvent, Instigator ? Instigator->GetController() : nullptr, GetOwner());
			if (ACharacter* Ch = Cast<ACharacter>(A))
			{
				Ch->LaunchCharacter(Packet.Direction * BSCombatMath::EffectiveKnockback(Packet.Knockback, 0.f) * Cm, true, false);
			}
		}
	}
	if (R.Final > 0)
	{
		const IBSHittable* After = Cast<IBSHittable>(A);
		const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(A);
		R.bKilled = (Enemy && Enemy->IsDead()) || (!Enemy && After && !After->CanReceiveHeroHit());
		// Gelée avec l'image ; UpdateFreeze la libère en fin d'image si aucun arrêt n'est en cours
		A->CustomTimeDilation = FreezeDilation;
		FrozenActors.AddUnique(A);
		FBSBrecheHitInfo Info;
		Info.Target = A;
		Info.FinalDamage = R.Final;
		Info.bCrit = R.bCrit;
		Info.Tag = FName(*Hit.Tag);
		Info.Direction = Packet.Direction;
		Info.bArea = Hit.bArea;
		Info.bKilled = R.bKilled;
		OnHitLandedBP.Broadcast(Info);
	}
	return R;
}

void UBSBrecheComponent::Stun(uint64 Id, float Seconds)
{
	if (ABSEnemyBase* E = Cast<ABSEnemyBase>(ActorOf(Id)))
	{
		E->Stun(Seconds);
	}
}

void UBSBrecheComponent::PullToward(uint64 Id, const FVector& Center, float Strength)
{
	// `enemy_base.gd > pull_toward` : vitesse vers le centre ; ici un élan du personnage (écart noté dans la PR)
	ACharacter* Ch = Cast<ACharacter>(ActorOf(Id));
	FVector Feet;
	if (!Ch || !TargetFeet(Id, Feet))
	{
		return;
	}
	const FVector Flat(Center.X - Feet.X, Center.Y - Feet.Y, 0.f);
	if (Flat.SizeSquared() > 1e-4f)
	{
		Ch->LaunchCharacter(Flat.GetSafeNormal() * Strength * Cm, true, false);
	}
}

void UBSBrecheComponent::QueryProjectiles(const FVector& /*From*/, const FVector& /*To*/, float /*Radius*/, TArray<uint64>& /*Out*/) const
{
	// Brèche ne renvoie pas les orbes (seul le Bastion les détruit)
}

bool UBSBrecheComponent::ReflectProjectile(uint64 /*Id*/, const FVector& /*Dir*/)
{
	return false;
}

int32 UBSBrecheComponent::BlockProjectilesInBox(const FVector& OriginFeet, const FVector& Dir, float Width, float HalfThickness)
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return 0;
	}
	// Boîte de `HitQuery.box` : de OriginFeet le long de Dir sur Width, épaisseur 2 × HalfThickness, hauteur 2,6 m
	const FVector F = FVector(Dir.X, Dir.Y, 0.f).GetSafeNormal();
	const FVector Center = (OriginFeet + F * (Width * 0.5f) + FVector(0, 0, (WedgeMaxZ + WedgeMinZ) * 0.5f)) * Cm;
	const FVector Extent(Width * 0.5f * Cm, HalfThickness * Cm, (WedgeMaxZ - WedgeMinZ) * 0.5f * Cm);
	const FQuat Rot = FRotator(0.f, BSHitGeometry::YawFromDir(F), 0.f).Quaternion();
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSBrecheBastion), false, GetOwner());
	W->OverlapMultiByChannel(Overlaps, Center, Rot, TargetChannel, FCollisionShape::MakeBox(Extent), Params);
	int32 Count = 0;
	for (const FOverlapResult& O : Overlaps)
	{
		ABSEnemyProjectile* Orb = Cast<ABSEnemyProjectile>(O.GetActor());
		if (Orb && !Orb->IsReflected() && Orb->CanReceiveHeroHit() && IsValid(Orb))
		{
			// Pas d'API « bloquer » sur l'orbe (Enemies/ n'est pas à ce fil) : elle disparaît, l'éclat passe par l'événement
			OnProjectileBlockedBP.Broadcast(Orb->GetActorLocation());
			Orb->Destroy();
			++Count;
		}
	}
	return Count;
}

FVector UBSBrecheComponent::MoveHero(const FVector& Delta)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FVector::ZeroVector;
	}
	FHitResult Hit;
	Owner->AddActorWorldOffset(Delta * Cm, true, &Hit);
	return FeetMeters();
}

float UBSBrecheComponent::RandomUnit()
{
	return Random.FRand();
}
