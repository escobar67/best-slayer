#include "Hero/Breche/BSBrecheComponent.h"

#include "Hero/Common/BSHeroStepProbe.h"
#include "BestSlayer.h"
#include "Bosses/BSRecycleurProps.h"
#include "Combat/BSCombatMath.h"
#include "Combat/BSHitGeometry.h"
#include "Combat/BSHittable.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Engine/DamageEvents.h"
#include "Engine/OverlapResult.h"
#include "Data/BSGameDataSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Common/BSKitHitPacket.h"

namespace
{
	constexpr double BrecheSimStep = 1.0 / 60.0;
	/** Au-delà, l'image a trop traîné : on ne rattrape pas plus de 15 ticks. */
	constexpr double BrecheMaxCatchUp = 0.25;
	constexpr float BrecheCm = 100.f;
	/** Hauteur des disques (`hit_query.gd > disc`) et bande des secteurs (`wedge`). */
	constexpr float BrecheDiscHeight = 2.4f;
	constexpr float BrecheBandMinZ = -0.4f;
	constexpr float BrecheBandMaxZ = 2.2f;
	/** `_clip_path` : on s'arrête 8 cm avant le mur ; `_floor_point` : de 0,5 m au-dessus à 6 m en dessous. */
	constexpr float BrecheClipBackoff = 0.08f;
	constexpr float BrecheFloorUp = 0.5f;
	constexpr float BrecheFloorDown = 6.f;
	/** `enemy_base.gd > _knockback.move_toward` : freinage du recul et de l'attraction (m/s²). */
	constexpr float BrechePullDecay = 30.f;
	/** Bélier contre un mur : marche franchissable ignorée (cm), pente encore marchable. */
	constexpr float BrecheRamStep = 45.f;
	constexpr float BrecheWalkableZ = 0.7f;
	/** Appui vers le bas du kick (`camera_kick_model.gd > screen_dir`). */
	constexpr float BrecheKickDepth = 0.5f;

	FString BrecheCopySource(const FString& Id, int32 Copy)
	{
		return Id + TEXT("#") + FString::FromInt(Copy);
	}

	/** Types où chercher le décor : les cubes du Grand Recycleur sont mobiles mais font mur (`boss_egg.gd`, couche du décor). */
	FCollisionObjectQueryParams BrecheDecorTypes()
	{
		FCollisionObjectQueryParams Types;
		Types.AddObjectTypesToQuery(ECC_WorldStatic);
		Types.AddObjectTypesToQuery(ECC_WorldDynamic);
		return Types;
	}

	/** Ennemis et boss (capsules) ; orbes, œufs et cubes. */
	FCollisionObjectQueryParams BrecheTargetTypes()
	{
		FCollisionObjectQueryParams Types;
		Types.AddObjectTypesToQuery(ECC_Pawn);
		Types.AddObjectTypesToQuery(ECC_WorldDynamic);
		return Types;
	}

	/** Décor fixe qui bloque les corps, ou cube ; ni œuf, ni orbe, ni volume de déclenchement. */
	bool BrecheIsDecor(const FHitResult& Hit)
	{
		if (Cast<ABSRecycleurCube>(Hit.GetActor()))
		{
			return true;
		}
		const UPrimitiveComponent* Part = Hit.GetComponent();
		return Part && Part->GetCollisionObjectType() == ECC_WorldStatic && Part->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block;
	}

	/** Premier mur entre deux points (cm). Un rayon parti de l'intérieur d'un mur l'ignore, comme Godot (hit_from_inside). */
	bool BrecheFirstWall(const UWorld& World, const FVector& From, const FVector& To, const AActor* Ignored, FVector& OutPoint,
		const AActor* Target = nullptr)
	{
		TArray<FHitResult> Hits;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSBrecheClip), false, Ignored);
		World.LineTraceMultiByObjectType(Hits, From, To, BrecheDecorTypes(), Params);
		float Nearest = 2.f;
		for (const FHitResult& Hit : Hits)
		{
			if (!Hit.bStartPenetrating && Hit.Time < Nearest && (!Target || Hit.GetActor() != Target) && BrecheIsDecor(Hit))
			{
				Nearest = Hit.Time;
				OutPoint = Hit.ImpactPoint;
			}
		}
		return Nearest <= 1.f;
	}

	FBSBrecheEventInfo BrecheToInfo(const FBSBrecheEventData& E)
	{
		FBSBrecheEventInfo I;
		I.Kind = static_cast<EBSBrecheEventKind>(static_cast<uint8>(E.Type));
		I.Step = E.Step;
		I.Side = E.Side;
		I.Direction = E.Dir;
		I.From = E.From * BrecheCm;
		I.To = E.To * BrecheCm;
		I.RadiusCm = E.Radius * BrecheCm;
		I.DurationS = E.Duration;
		I.Ratio = E.Ratio;
		I.WidthCm = E.Width * BrecheCm;
		I.HalfAngleDeg = E.HalfAngleDeg;
		I.bFlag = E.bFlag;
		I.Name = FName(*E.Name);
		return I;
	}
}

void FBSBrechePresentationTick::ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread,
	const FGraphEventRef& MyCompletionGraphEvent)
{
	if (Target && IsValid(Target))
	{
		Target->UpdateFrozen();
	}
}

UBSBrecheComponent::UBSBrecheComponent()
	: Hitstop(160)
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	PresentationTick.bCanEverTick = true;
	PresentationTick.bStartWithTickEnabled = true;
	PresentationTick.TickGroup = TG_PostUpdateWork;
}

void UBSBrecheComponent::RegisterComponentTickFunctions(bool bRegister)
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

void UBSBrecheComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Un ennemi figé au moment où le héros disparaît ne doit pas rester en pause
	ReleaseFrozen();
	Super::EndPlay(EndPlayReason);
}

double UBSBrecheComponent::NowSeconds() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetRealTimeSeconds() : 0.0;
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
	Kit.SetFacing(GetOwner()->GetActorForwardVector());
	AimYaw = static_cast<float>(GetOwner()->GetActorRotation().Yaw);
	Hitstop = FBSHitstopModel(FeedbackJson.IntOr(TEXT("hitstop_budget_ms_per_s"), 160));
	Impact.Read([&FeedbackJson](const TCHAR* Path, float Default) { return FeedbackJson.NumberOr(Path, Default); });
	Hitstop.Tiers = Impact.Tiers;
	Shake.Along = Impact.Along;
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
		if (bPassThroughPawns && Character->GetCapsuleComponent())
		{
			// Les coups des ennemis cherchent le héros par type d'objet : ils ne passent pas par cette réponse
			Character->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		}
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
				Cmc->MaxWalkSpeed = FMath::Max3(Config.RamSpeed, Config.LeapSpeed, Config.PlungeFallSpeed) * BrecheCm * 1.5f;
				Cmc->bOrientRotationToMovement = false;
				Character->bUseControllerRotationYaw = false;
			}
			Cmc->PrimaryComponentTick.AddPrerequisite(this, PrimaryComponentTick);
		}
	}
}

void UBSBrecheComponent::ResetBreche(float InvulnerabilityS, float HealthRatio)
{
	if (bInStep)
	{
		PendingInvulnerabilityS = InvulnerabilityS;
		PendingHealthRatio = HealthRatio;
		bResetPending = true; // demandée par un abonné pendant la simulation : faite à la fin du tick
		return;
	}
	bResetPending = false;
	++ResetCount;
	DeferredHits.Reset();
	// Réapparition : corps figés rendus, appuis et effets d'image effacés ; jauge et objets gardés par le kit
	ReleaseFrozen();
	Kit.Reset(InvulnerabilityS, HealthRatio);
	if (GetOwner())
	{
		Kit.SetFacing(GetOwner()->GetActorForwardVector());
	}
	Accumulator = 0.0;
	SubTickOffset = FVector::ZeroVector;
	bPendingAttack = bPendingDash = bPendingJump = bPendingSkill = bPendingUltimate = false;
	bWasBlocked = false;
	bSnapFacing = false;
	bDeathAnnounced = false;
	Known.Reset();
	TickHits.Reset();
	Pulls.Reset();
	Hitstop.Reset();
	Shake.Trauma = 0.f;
	const float KickIn = Kick.InS;
	const float KickOut = Kick.OutS;
	Kick = FBSCameraKickModel();
	Kick.InS = KickIn;
	Kick.OutS = KickOut;
	DashFov = 0.f;
	FrameMove = FVector::ZeroVector;
	bMeanApplied = false;
	if (Character.IsValid() && Character->GetCharacterMovement())
	{
		Character->GetCharacterMovement()->StopMovementImmediately();
	}
	UpdateBlink();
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
		const FString Owner = LootJson.TextOr(FBSFlatJson::Key(Prefix, TEXT("hero")), FString());
		const int32 MaxStacks = LootJson.IntOr(FBSFlatJson::Key(Prefix, TEXT("max_stacks")), 0);
		const int32 Owned = LootOwned.FindRef(Id);
		if ((!Owner.IsEmpty() && Owner != TEXT("breche")) || (MaxStacks > 0 && Owned >= MaxStacks))
		{
			return false;
		}
		LootOwned.Add(Id, Owned + 1);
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
		Kit.ApplyItemStats(StatsJson, Keys, Values, BrecheCopySource(Id, Owned + 1)); // une source par exemplaire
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
	const int32 Owned = LootOwned.FindRef(Id);
	if (Owned <= 0)
	{
		return;
	}
	Kit.RemoveItem(BrecheCopySource(Id, Owned));
	LootOwned.Add(Id, Owned - 1);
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
	Accumulator = FMath::Min(Accumulator + DeltaTime, BrecheMaxCatchUp);
	SubTickOffset = FVector::ZeroVector;
	FrameMove = FVector::ZeroVector;
	int32 Steps = 0;
	while (Accumulator >= BrecheSimStep)
	{
		Accumulator -= BrecheSimStep;
		StepSimulation();
		++Steps;
	}
	SubTickOffset = FVector::ZeroVector;
	UCharacterMovementComponent* Mover = Character.IsValid() ? Character->GetCharacterMovement() : nullptr;
	if (Steps > 1 && Mover)
	{
		// Plusieurs ticks dans l'image : le moteur ne connaît qu'une vitesse, on lui donne celle qui mène au bout de tous les
		// pas (un bélier entier tient dans un à-coup de 100 ms) ; le kit reprend la sienne au tick suivant
		KitVelocity = FVector(Mover->Velocity.X, Mover->Velocity.Y, 0.f);
		const FVector Mean = FrameMove * (BrecheCm / FMath::Max(Steps * BrecheSimStep, static_cast<double>(DeltaTime)));
		AppliedMean = FVector(Mean.X, Mean.Y, 0.f);
		Mover->Velocity = FVector(Mean.X, Mean.Y, Mover->Velocity.Z);
		bMeanApplied = true;
	}
	Shake.Step(DeltaTime);
	UpdateFacing(DeltaTime);
	UpdateBlink();
	const float FovTarget = Kit.IsRamming() ? Config.DashFovKickDeg * FMath::Clamp(ScreenShakeSetting, 0.f, 1.f) : 0.f;
	DashFov += (FovTarget - DashFov) * (1.f - FMath::Exp(-Config.DashFovLerpK * DeltaTime));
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
	return Feet / BrecheCm;
}

void UBSBrecheComponent::StepPulls()
{
	for (int32 I = Pulls.Num() - 1; I >= 0; --I)
	{
		FPull& Pull = Pulls[I];
		AActor* A = Pull.Actor.Get();
		if (!A || Pull.Speed <= 0.f || (Cast<IBSHittable>(A) && !Cast<IBSHittable>(A)->CanReceiveHeroHit()))
		{
			Pulls.RemoveAt(I);
			continue;
		}
		A->AddActorWorldOffset(Pull.Direction * (Pull.Speed * BrecheSimStep * BrecheCm), true);
		Pull.Speed -= BrechePullDecay * static_cast<float>(BrecheSimStep);
	}
}

void UBSBrecheComponent::StepSimulation()
{
	// Les cibles sont recherchées à chaque tick : rien ne garde un acteur disparu
	Known.Reset();
	bEmpoweredShown = false;
	StepPulls();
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
	const bool bAims = In.bAttackPressed || Kit.WantsSwingAim();
	In.SwingYawDeg = bAims ? AssistedAimYaw() : AimYaw;
	In.bHasSwingYaw = true;
	In.StepRoomM = bAims ? StepRoomMeters(true) : -1.f;
	In.AimPitchDeg = AimPitch;
	In.BodyDir = GetOwner()->GetActorForwardVector().GetSafeNormal2D();
	In.bHasBodyDir = !In.BodyDir.IsNearlyZero();
	In.Position = FeetMeters() + SubTickOffset;
	In.bGrounded = Cmc ? Cmc->IsMovingOnGround() : true;
	In.Velocity = Cmc ? Cmc->Velocity / BrecheCm : FVector::ZeroVector;
	if (bMeanApplied)
	{
		// Rien n'a bloqué le corps depuis la vitesse moyenne : le kit repart de sa propre vitesse
		bMeanApplied = false;
		if (Cmc && FVector(Cmc->Velocity.X, Cmc->Velocity.Y, 0.f).Equals(AppliedMean, 1.f))
		{
			In.Velocity = FVector(KitVelocity.X / BrecheCm, KitVelocity.Y / BrecheCm, In.Velocity.Z);
		}
	}
	// Le bélier s'arrête net contre un mur : le mouvement a été bloqué au tick précédent
	In.bOnWall = bWasBlocked;

	bInStep = true;
	Kit.Tick(In);
	bInStep = false;

	if (Cmc)
	{
		if (bConfigureCharacterMovement)
		{
			Cmc->GravityScale = Config.Body.GravityMultiplier * Kit.GetStats().GetOr(TEXT("gravity_mult"), 1.f);
		}
		const FBSCombatMoveOutput& Move = Kit.GetMove();
		FVector V = Move.Velocity * BrecheCm;
		if (!Move.bOverrideZ)
		{
			V.Z = Cmc->Velocity.Z;
		}
		Cmc->Velocity = V;
		if (Move.bOverrideZ && Move.Velocity.Z > 0.f && Cmc->IsMovingOnGround())
		{
			Cmc->SetMovementMode(MOVE_Falling);
		}
		bWasBlocked = Kit.IsRamming() && RamWallAhead(V);
	}

	// Deux ticks dans la même image : le second part de là où le premier a mené le héros
	// (jamais au-delà d'un mur : ses coups et son onde naîtraient derrière)
	const FVector StepMove = FVector(Kit.GetMove().Velocity.X, Kit.GetMove().Velocity.Y, 0.f) * BrecheSimStep;
	FrameMove += StepMove;
	SubTickOffset += StepMove * DecorFraction(StepMove * BrecheCm);

	// Copies : un abonné peut réinitialiser le héros (mort, réapparition) pendant l'annonce
	const TArray<FBSBrecheEventData> TickEvents = Kit.GetEvents();
	const FBSHitFeedback TickFeedback = Kit.GetFeedback();
	TArray<TWeakObjectPtr<AActor>> FreezeActors;
	for (const uint64 Id : Kit.GetFreezeTargets())
	{
		FreezeActors.Add(ActorOf(Id));
	}
	ApplyFeedback(TickFeedback, FreezeActors);
	for (const FBSHeroReflexEvent& Reflex : Kit.GetBody().Reflex.TakeEvents())
	{
		OnHeroReflex.Broadcast(Reflex);
	}
	// Un abonné qui fait réapparaître le héros périme le reste (ResetCount)
	const int32 ResetBefore = ResetCount;
	for (const FBSBrecheEventData& Event : TickEvents)
	{
		if (ResetCount == ResetBefore)
		{
			Broadcast(Event);
		}
	}
	FlushHits();
	// Ripostes reçues pendant que le kit frappait, jugées avec l'état de fin de tick ; périmées si une réapparition attend
	const TArray<FBSEnemyHitPacket> Received = DeferredHits;
	DeferredHits.Reset();
	for (const FBSEnemyHitPacket& Packet : Received)
	{
		if (ResetCount == ResetBefore && !bResetPending)
		{
			ReceiveEnemyHit(Packet);
		}
	}
	ApplyDeferredChanges();
	AnnounceDeath();
	if (bResetPending)
	{
		// Demandée pendant la simulation : tout ce que ce tick a produit est annoncé d'abord
		ResetBreche(PendingInvulnerabilityS, PendingHealthRatio);
	}
}

void UBSBrecheComponent::FlushHits()
{
	const TArray<FBSBrecheHitInfo> Landed = TickHits;
	TickHits.Reset();
	const int32 ResetBefore = ResetCount;
	for (const FBSBrecheHitInfo& Info : Landed)
	{
		if (ResetCount == ResetBefore)
		{
			OnHitLanded.Broadcast(Info);
			OnHitLandedBP.Broadcast(Info);
		}
	}
}

void UBSBrecheComponent::RunOrDefer(TFunction<void()> Change)
{
	if (bInStep)
	{
		DeferredChanges.Add(MoveTemp(Change));
		return;
	}
	Change();
}

void UBSBrecheComponent::ApplyDeferredChanges()
{
	const TArray<TFunction<void()>> Changes = MoveTemp(DeferredChanges);
	DeferredChanges.Reset();
	for (const TFunction<void()>& Change : Changes)
	{
		Change();
	}
}

bool UBSBrecheComponent::AddStatModifier(const FString& Stat, EBSStatLayer Layer, float Value, const FString& SourceName)
{
	const bool bKnown = Kit.GetStats().CanModify(Stat, SourceName);
	RunOrDefer([this, Stat, Layer, Value, SourceName]() { Kit.AddStatModifier(Stat, Layer, Value, SourceName); });
	return bKnown;
}

void UBSBrecheComponent::RemoveStatSource(const FString& SourceName)
{
	RunOrDefer([this, SourceName]() { Kit.RemoveItem(SourceName); });
}

void UBSBrecheComponent::AnnounceDeath()
{
	if (Kit.GetBody().IsDead() && !bDeathAnnounced)
	{
		bDeathAnnounced = true;
		OnHeroDiedBP.Broadcast();
	}
}

float UBSBrecheComponent::DecorFraction(const FVector& DeltaCm) const
{
	const UCapsuleComponent* Capsule = Character.IsValid() ? Character->GetCapsuleComponent() : nullptr;
	const FVector Flat(DeltaCm.X, DeltaCm.Y, 0.f);
	if (!Capsule || !GetWorld() || Flat.IsNearlyZero())
	{
		return 1.f;
	}
	// Corps sans la marche franchissable : une bordure basse ne coupe pas le bélier, une caisse si
	const float Radius = Capsule->GetScaledCapsuleRadius() * 0.95f;
	const float Half = FMath::Max(Capsule->GetScaledCapsuleHalfHeight() - BrecheRamStep * 0.5f, Radius);
	const FVector Start = GetOwner()->GetActorLocation() + SubTickOffset * BrecheCm + FVector(0.f, 0.f, BrecheRamStep * 0.5f);
	TArray<FHitResult> Hits;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSBrecheWall), false, GetOwner());
	GetWorld()->SweepMultiByObjectType(Hits, Start, Start + Flat, FQuat::Identity, BrecheDecorTypes(),
		FCollisionShape::MakeCapsule(Radius, Half), Params);
	float Free = 1.f;
	for (const FHitResult& Hit : Hits)
	{
		// Un cube encore traversable (il vient de tomber sur le héros) n'arrête pas le corps
		const bool bSolid = Hit.GetComponent() && Hit.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block;
		if (bSolid && BrecheIsDecor(Hit) && FMath::Abs(Hit.ImpactNormal.Z) < BrecheWalkableZ
			&& FVector::DotProduct(Hit.ImpactNormal, Flat) < 0.0)
		{
			Free = FMath::Min(Free, Hit.Time);
		}
	}
	return Free;
}

bool UBSBrecheComponent::RamWallAhead(const FVector& VelocityCm) const
{
	const FVector Flat(VelocityCm.X, VelocityCm.Y, 0.f);
	return DecorFraction(Flat * BrecheSimStep + Flat.GetSafeNormal() * 4.f) < 1.f;
}

void UBSBrecheComponent::Broadcast(const FBSBrecheEventData& E)
{
	// Coup et Poussée : le corps se tourne net ; bélier, chute et lancer gardent la rotation lissée, comme Godot
	if (E.Type == EBSBrecheEvent::SwingStart || E.Type == EBSBrecheEvent::Push)
	{
		bSnapFacing = true;
		SnapDir = E.Dir; // la face du kit suit déjà le déplacement au tick d'une Poussée
	}
	const FBSBrecheEventInfo Info = BrecheToInfo(E);
	OnBrecheEvent.Broadcast(Info);
	OnBrecheEventBP.Broadcast(Info);
}

float UBSBrecheComponent::AssistedAimYaw() const
{
	if (!bMeleeAimAssist || MeleeSnapDeg <= 0.f)
	{
		return AimYaw;
	}
	TArray<FCandidate> Found;
	const FVector Feet = FeetMeters() + SubTickOffset;
	Gather(Feet, MeleeSnapRangeM, Found);
	TArray<BSHitGeometry::FAimCandidate> Candidates;
	for (const FCandidate& C : Found)
	{
		const AActor* A = C.Actor.Get();
		if (!A || !A->ActorHasTag(EnemyTag))
		{
			continue; // un cube ou un œuf ne détourne pas le coup destiné au boss (groupe « enemy » de Godot)
		}
		BSHitGeometry::FAimCandidate& Aim = Candidates.AddDefaulted_GetRef();
		Aim.Feet = C.Feet;
		Aim.bEnemyProjectile = A->ActorHasTag(EnemyProjectileTag);
	}
	return BSHitGeometry::MeleeSnapYaw(Feet, AimYaw, BSHitGeometry::AimAssistPoints(Candidates), MeleeSnapDeg, MeleeSnapRangeM);
}

float UBSBrecheComponent::StepRoomMeters(bool bGiven) const
{
	const FBSHeroReflexConfig& Rule = Kit.GetBody().Reflex.Config;
	const UCharacterMovementComponent* Mover = Character.IsValid() ? Character->GetCharacterMovement() : nullptr;
	if (!Rule.HasStep() || (Mover && !Mover->IsMovingOnGround()))
	{
		return -1.f;
	}
	const FVector Feet = FeetMeters() + SubTickOffset;
	const bool bFromFrame = bGiven && bStepGiven;
	TArray<FVector> Points;
	TArray<float> Radii;
	TArray<FCandidate> Found;
	if (!bFromFrame) { Gather(Feet, Rule.StepSeekM, Found); }
	for (const FCandidate& C : Found)
	{
		const AActor* A = C.Actor.Get();
		if (A && A->ActorHasTag(EnemyTag) && !A->ActorHasTag(EnemyProjectileTag))
		{
			Points.Add(C.Feet);
			Radii.Add(C.Radius);
		}
	}
	const FVector Dir = Kit.IsAttacking() ? Kit.AttackDir() : BSHitGeometry::DirFromYaw(AssistedAimYaw());
	const UCapsuleComponent* Body = Character.IsValid() ? Character->GetCapsuleComponent() : nullptr;
	return BSHeroStepProbe::Clip(GetWorld(), GetOwner(), Feet, Dir,
		bFromFrame ? GivenStepRoom : BSHitGeometry::StepRoom(Feet, Dir, Points, Radii, Rule.StepConeDeg, Rule.StepSeekM, Rule.StepGapM),
		Body ? static_cast<float>(Body->GetScaledCapsuleRadius() / BrecheCm) : 0.4f);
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
		Rot.Yaw = BSHitGeometry::YawFromDir(SnapDir);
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

void UBSBrecheComponent::ApplyFeedback(const FBSHitFeedback& Fb, const TArray<TWeakObjectPtr<AActor>>& HitActors)
{
	StartHitstop(Fb.HitstopMs, HitActors);
	if (Fb.Trauma > 0.f)
	{
		Shake.Axis = KickScreenDir(Kit.GetKickDir());
		Shake.Add(Fb.Trauma);
	}
	if (Fb.KickM > 0.f)
	{
		Kick.Kick(static_cast<float>(NowSeconds()), Fb.KickM, KickScreenDir(Kit.GetKickDir()));
	}
	if (Fb.Trauma > 0.f)
	{
		FBSHitFeedbackInfo Info;
		Info.HitstopMs = Fb.HitstopMs;
		Info.Trauma = Fb.Trauma;
		Info.KickCm = Fb.KickM * 100.f;
		OnHitFeedbackBP.Broadcast(Info);
	}
}

FVector2D UBSBrecheComponent::KickScreenDir(const FVector& WorldDir) const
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
		-BrecheKickDepth * FMath::Abs(static_cast<float>(FVector::DotProduct(F, Cam.GetUnitAxis(EAxis::X)))));
	return V.SizeSquared() > 1e-6f ? V.GetSafeNormal() : FVector2D::ZeroVector;
}

bool UBSBrecheComponent::IsHitstopFrozen() const
{
	return Hitstop.IsFrozen(static_cast<int64>(NowSeconds() * 1000.0));
}

void UBSBrecheComponent::StartHitstop(int32 Ms, const TArray<TWeakObjectPtr<AActor>>& Targets)
{
	AActor* Owner = GetOwner();
	if (Ms <= 0 || !Owner)
	{
		return;
	}
	Hitstop.Request(static_cast<int64>(NowSeconds() * 1000.0), Ms);
	if (!IsHitstopFrozen())
	{
		return; // budget de gel par seconde épuisé
	}
	// La simulation ne s'arrête jamais (le héros garde la main) : seuls les corps affichés se figent
	FreezeActor(Owner, false, FVector::ZeroVector);
	for (const TWeakObjectPtr<AActor>& Weak : Targets)
	{
		if (AActor* A = Weak.Get())
		{
			FreezeActor(A, true, (A->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D());
		}
	}
}

void UBSBrecheComponent::FreezeActor(AActor* Actor, bool bShakeTarget, const FVector& ShakeDir)
{
	TArray<USkeletalMeshComponent*> Meshes;
	Actor->GetComponents<USkeletalMeshComponent>(Meshes);
	for (USkeletalMeshComponent* Mesh : Meshes)
	{
		FFrozenMesh* Existing = Frozen.FindByPredicate([Mesh](const FFrozenMesh& F) { return F.Mesh.Get() == Mesh; });
		if (Existing && !Existing->bReleased)
		{
			continue; // déjà figé : le modèle prolonge le gel
		}
		FFrozenMesh Entry;
		if (Existing)
		{
			// Regelé pendant son retour : pose affichée, sans le décalage résiduel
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
		Entry.OwnerForward = Actor->GetActorForwardVector().GetSafeNormal2D();
		Entry.bShake = bShakeTarget;
		Entry.ShakeDir = ShakeDir;
		Entry.FrozenAt = NowSeconds();
		Mesh->bPauseAnims = true;
		Frozen.Add(Entry);
	}
}

void UBSBrecheComponent::UpdateFrozen()
{
	const double Now = NowSeconds();
	const bool bFrozenNow = IsHitstopFrozen();
	for (int32 I = Frozen.Num() - 1; I >= 0; --I)
	{
		FFrozenMesh& F = Frozen[I];
		USkeletalMeshComponent* Mesh = F.Mesh.Get();
		if (!Mesh || !Mesh->GetAttachParent())
		{
			Frozen.RemoveAt(I);
			continue;
		}
		const FVector SimWorld = Mesh->GetAttachParent()->GetComponentTransform().TransformPosition(F.RelativeLocation);
		const FVector HeldAt = BSHitstopReturn::Held(F.FrozenWorld, SimWorld, Mesh->GetOwner() == GetOwner());
		if (bFrozenNow && !F.bReleased)
		{
			FVector Tremble = FVector::ZeroVector;
			if (F.bShake)
			{
				Tremble = F.ShakeDir * (BSHitstopReturn::Recoil(Now, Now - F.FrozenAt, Impact.PunchM, Config.FreezeShakeM, Config.FreezeShakeHz) * BrecheCm);
			}
			Mesh->SetWorldLocationAndRotation(HeldAt + Tremble, F.FrozenRotation);
			continue;
		}
		if (!F.bReleased)
		{
			F.bReleased = true;
			F.ReleasedAt = Now;
			F.GapAtRelease = (HeldAt - SimWorld) / BrecheCm;
			Mesh->bPauseAnims = false;
			Mesh->SetRelativeRotation(F.RelativeRotation); // l'orientation reprend tout de suite, le corps glisse en place
		}
		const FVector Remaining = BSHitstopReturn::Remaining(F.GapAtRelease, static_cast<float>(Now - F.ReleasedAt),
			Config.HitstopReturnS, Config.HitstopReturnMaxM);
		if (Remaining.IsNearlyZero())
		{
			Mesh->SetRelativeLocation(F.RelativeLocation);
			Frozen.RemoveAt(I);
		}
		else
		{
			Mesh->SetWorldLocation(SimWorld + Remaining * BrecheCm);
		}
	}
}

void UBSBrecheComponent::ReleaseFrozen()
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

void UBSBrecheComponent::UpdateBlink()
{
	if (!bBlinkOnHurt || !Character.IsValid() || !Character->GetMesh())
	{
		return;
	}
	// Toutes les 3 ticks pendant l'invulnérabilité d'après coup (`hero_tick.gd`)
	const int32 Left = IsDead() ? 0 : Kit.GetBody().HurtIframesLeft();
	const bool bHide = Left > 0 && (Left / 3) % 2 == 1;
	if (bHide != bBlinkHidden)
	{
		// La visibilité ne change qu'aux bascules : un masquage posé ailleurs (cinématique) n'est pas écrasé
		bBlinkHidden = bHide;
		Character->GetMesh()->SetHiddenInGame(bHide, true);
	}
}

FVector UBSBrecheComponent::GetCameraFeedback(FRotator CameraRotation) const
{
	LastCameraYaw = static_cast<float>(CameraRotation.Yaw);
	bHasCameraYaw = true;
	const double Now = NowSeconds();
	const FVector S = Shake.Offset(static_cast<float>(Now), ScreenShakeSetting);
	const FVector2D K = Kick.Offset(static_cast<float>(Now), ScreenShakeSetting);
	return FVector((S.X + K.X) * BrecheCm, (S.Y + K.Y) * BrecheCm, S.Z);
}

float UBSBrecheComponent::GetStockRatio() const
{
	const float Cap = Kit.StockCap();
	return Cap > 0.f ? Kit.StoredImpact() / Cap : 0.f;
}

FVector UBSBrecheComponent::GetRempartPose(int32 Side, float& OutSpinDeg, bool& bOutInFlight) const
{
	// Remparts en main : ils suivent le corps affiché (rotation lissée), pas la face de la simulation
	FVector Forward = GetOwner() ? GetOwner()->GetActorForwardVector().GetSafeNormal2D() : FVector::ForwardVector;
	FVector Feet = FeetMeters();
	// Corps figé par l'arrêt sur image : les boucliers en main restent avec lui, puis reviennent avec lui
	const USkeletalMeshComponent* Body = Character.IsValid() ? Character->GetMesh() : nullptr;
	for (const FFrozenMesh& F : Frozen)
	{
		if (!Body || F.Mesh.Get() != Body || !Body->GetAttachParent())
		{
			continue;
		}
		if (F.bReleased)
		{
			Feet += BSHitstopReturn::Remaining(F.GapAtRelease, static_cast<float>(NowSeconds() - F.ReleasedAt),
				Config.HitstopReturnS, Config.HitstopReturnMaxM);
		}
		else
		{
			const FVector SimWorld = Body->GetAttachParent()->GetComponentTransform().TransformPosition(F.RelativeLocation);
			Feet += (BSHitstopReturn::Held(F.FrozenWorld, SimWorld, true) - SimWorld) / BrecheCm;
			Forward = F.OwnerForward;
		}
	}
	const FBSRempartPose Pose = Kit.RempartPose(Side, Feet, Forward,
		static_cast<float>(FMath::Clamp(Accumulator / BrecheSimStep, 0.0, 1.0)));
	OutSpinDeg = Pose.SpinDeg;
	bOutInFlight = Pose.bInFlight;
	return Pose.Position * BrecheCm;
}

// ---------------------------------------------------------------------------------------------------------------------
// Coups reçus

float UBSBrecheComponent::ReceiveEnemyHit(const FBSEnemyHitPacket& Packet)
{
	if (!bConfigured)
	{
		return 0.f;
	}
	if (bInStep)
	{
		// Riposte d'une cible pendant que le kit, ou un objet, la frappe : résolue à la fin du tick
		DeferredHits.Add(Packet);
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
	Hit.Knockback = Packet.Knockback / BrecheCm;
	Hit.From = Packet.From / BrecheCm;
	Hit.HeroPosition = FeetMeters();
	Hit.bPhysical = Packet.DamageType.IsNone() || Packet.DamageType == FName(TEXT("physique"));
	// Super-armure (`hero_hurt.gd > keeps_attack`) : boss toujours, ennemis de la liste, source inconnue
	const bool bBoss = Source && Source->ActorHasTag(TEXT("Boss"));
	Hit.bInterrupts = !Config.bSuperArmor || EnemyId.IsEmpty() || (bBoss && Config.bBossesInterrupt)
		|| Config.SuperArmorInterrupters.Contains(EnemyId);
	Hit.bSoft = Packet.bSoft;
	Hit.bDuel = Packet.bDuel;
	Hit.DuelBase = Packet.DuelBase;
	Hit.DuelStaggerTicks = Packet.DuelStaggerTicks;
	// Orbe du Tireur (`BSEnemyProjectile.cpp`) : étiquette « projectile », Source = le tireur ; le kit en décide
	Hit.bFromProjectile = Packet.Tag == FName(TEXT("projectile")) || Cast<ABSEnemyProjectile>(Source) != nullptr;
	if (Source)
	{
		Hit.SourceId = static_cast<uint64>(Source->GetUniqueID());
		if (!Known.Contains(Hit.SourceId))
		{
			Known.Add(Hit.SourceId, MakeCandidate(Source)); // étourdissement de la parade, épines
		}
	}
	const bool bGuardedBefore = Kit.IsGuarding();
	// Un modificateur ou le Sursaut de garde peut frapper ici : ce que la cible répond attend la fin du tick
	bInStep = true;
	const FBSHeroHurtResult R = Kit.ReceiveHit(Hit);
	bInStep = false;
	StartHitstop(R.HitstopMs, TArray<TWeakObjectPtr<AActor>>());
	if (R.Trauma > 0.f)
	{
		Shake.Axis = KickScreenDir(GetOwner()->GetActorLocation() - Packet.From);
		Shake.Add(R.Trauma);
	}
	// Réapparue pendant une annonce (mort suivie d'un retour immédiat) : la suite appartient à la vie d'avant
	const int32 ResetBefore = ResetCount;
	// Parade, fermetures d'une mort : annoncées avec le coup, donc avant OnHeroDiedBP
	TArray<FBSBrecheEventData> HurtEvents;
	FBSHitFeedback HurtFeedback;
	Kit.TakePending(HurtEvents, HurtFeedback);
	ApplyFeedback(HurtFeedback, TArray<TWeakObjectPtr<AActor>>());
	for (const FBSBrecheEventData& Event : HurtEvents)
	{
		if (ResetCount == ResetBefore)
		{
			Broadcast(Event);
		}
	}
	FlushHits(); // Sursaut de garde, épines : leurs touches partent hors du tick
	if (ResetCount == ResetBefore && R.bDeathPrevented)
	{
		OnHeroDeathPreventedBP.Broadcast(GetHealth(), GetMaxHealth(), Source);
	}
	else if (ResetCount == ResetBefore && R.bLanded && R.Damage < static_cast<float>(R.AfterArmor))
	{
		OnHeroHitAbsorbedBP.Broadcast(static_cast<float>(R.AfterArmor) - R.Damage, R.Damage);
	}
	if (ResetCount == ResetBefore && !R.bDeathPrevented && (R.bLanded || R.bEvaded))
	{
		FBSBrecheHurtInfo Info;
		Info.Taken = R.Taken;
		Info.bLanded = R.bLanded;
		Info.bEvaded = R.bEvaded;
		Info.bReadDodge = R.bReadDodge;
		Info.bAbsorbed = R.bAbsorbed;
		Info.bFrontBlock = R.bAbsorbed && !bGuardedBefore;
		Info.bStaggered = R.bStaggered;
		Info.bDied = R.bDied;
		Info.bSoft = R.bSoft;
		Info.From = Packet.From;
		Info.KnockbackCm = Packet.Knockback;
		Info.Tag = Packet.Tag;
		Info.Health = Kit.GetBody().GetHealth();
		Info.MaxHealth = Kit.GetBody().GetMaxHealth();
		Info.Source = Packet.Source.Get();
		Info.SourceId = Packet.SourceId;
		Info.Trauma = R.Trauma;
		OnHeroHurtBP.Broadcast(Info);
	}
	ApplyDeferredChanges();
	if (bResetPending)
	{
		// Demandée au milieu du coup (modificateur) : faite dès qu'il est rendu
		AnnounceDeath();
		ResetBreche(PendingInvulnerabilityS, PendingHealthRatio);
	}
	return static_cast<float>(R.AfterArmor);
}

bool UBSBrecheComponent::AddHurtHook(IBSHeroHurtHook* Hook, int32 Order)
{
	if (!Hook)
	{
		return false;
	}
	Kit.GetBody().AddHurtHook(Hook, Order);
	return true;
}

void UBSBrecheComponent::RemoveHurtHook(IBSHeroHurtHook* Hook)
{
	Kit.GetBody().RemoveHurtHook(Hook);
}

void UBSBrecheComponent::SurviveLethalHit(float HealthLeft, float InvulnerabilitySeconds)
{
	Kit.GetBody().SurviveLethalHit(HealthLeft, InvulnerabilitySeconds);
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
	FVector Point;
	if (!BrecheFirstWall(*W, From * BrecheCm, To * BrecheCm, GetOwner(), Point))
	{
		return To;
	}
	return Point / BrecheCm - (To - From).GetSafeNormal() * BrecheClipBackoff;
}

bool UBSBrecheComponent::HasClearLineTo(const FVector& A, const FVector& B, uint64 TargetId) const
{
	const UWorld* W = GetWorld();
	FVector Point;
	return !W || !BrecheFirstWall(*W, A * BrecheCm, B * BrecheCm, GetOwner(), Point, ActorOf(TargetId));
}

FVector UBSBrecheComponent::FloorPoint(const FVector& P) const
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return P;
	}
	const FVector Start = (P + FVector(0, 0, BrecheFloorUp)) * BrecheCm;
	const FVector End = (P - FVector(0, 0, BrecheFloorDown)) * BrecheCm;
	FVector Point;
	return BrecheFirstWall(*W, Start, End, GetOwner(), Point) ? Point / BrecheCm : P;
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
	W->OverlapMultiByObjectType(Overlaps, CenterMeters * BrecheCm, FQuat::Identity, BrecheTargetTypes(),
		FCollisionShape::MakeSphere((RadiusMeters + 2.f) * BrecheCm), Params);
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
		if (Hittable ? !Hittable->CanReceiveHitFrom(*Owner) : !A->ActorHasTag(EnemyTag))
		{
			continue;
		}
		const FCandidate C = MakeCandidate(A);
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

UBSBrecheComponent::FCandidate UBSBrecheComponent::MakeCandidate(AActor* A)
{
	FCandidate C;
	C.Actor = A;
	C.Id = static_cast<uint64>(A->GetUniqueID());
	if (const ACharacter* Ch = Cast<ACharacter>(A); Ch && Ch->GetCapsuleComponent())
	{
		const float Half = Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		C.Feet = (A->GetActorLocation() - FVector(0.f, 0.f, Half)) / BrecheCm;
		C.Radius = Ch->GetCapsuleComponent()->GetScaledCapsuleRadius() / BrecheCm;
		C.Height = 2.f * Half / BrecheCm;
	}
	else
	{
		FVector Origin;
		FVector Extent;
		A->GetActorBounds(true, Origin, Extent);
		if (Extent.IsNearlyZero())
		{
			Origin = A->GetActorLocation(); // sans collision, la boîte est vide et centrée sur l'origine du monde
		}
		C.Feet = (Origin - FVector(0.f, 0.f, Extent.Z)) / BrecheCm;
		C.Radius = static_cast<float>(FMath::Max(Extent.X, Extent.Y) / BrecheCm);
		C.Height = static_cast<float>(2.0 * Extent.Z / BrecheCm);
	}
	return C;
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
		if (BSHitGeometry::DiscHits(CenterFeet, Radius, BrecheDiscHeight, C.Feet, C.Radius, C.Height))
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
		if (BSHitGeometry::WedgeHits(OriginFeet, Dir, Reach, HalfAngleDeg, BrecheBandMinZ, BrecheBandMaxZ, C.Feet, C.Radius, C.Height))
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
		const bool bBand = C.Feet.Z + C.Height >= OriginFeet.Z && C.Feet.Z <= OriginFeet.Z + BrecheDiscHeight;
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
	return E && E->IsWindingUp();
}

bool UBSBrecheComponent::InterruptWindup(uint64 Id)
{
	ABSEnemyBase* E = Cast<ABSEnemyBase>(ActorOf(Id));
	return E && E->InterruptWindup(GetOwner());
}

FBSKitHitResult UBSBrecheComponent::ApplyHit(uint64 Id, const FBSKitHit& Hit)
{
	FBSKitHitResult R;
	const FCandidate* Target = FindCandidate(Id);
	AActor* A = Target ? Target->Actor.Get() : nullptr;
	if (!A)
	{
		return R;
	}
	// Copie : la cible peut répondre dans l'appel (explosion d'un Pétard) et faire bouger la table des cibles
	const FVector TargetFeetM = Target->Feet;
	const bool bWasWindingUp = IsWindingUp(Id);
	const FBSHeroStats& Stats = Kit.GetStats();
	const float CritChance = Stats.GetOr(TEXT("crit_chance"), 0.f);
	const float CritDamage = Stats.GetOr(TEXT("crit_damage"), 2.f);
	R.bCrit = Hit.bCanCrit && CritChance > 0.f && Random.FRand() < CritChance;
	const FBSHitPacket Packet = BSKitHitPacket::Make(Hit, TargetFeetM, R.bCrit, CritDamage, Kit.DamageStat(), ChainFree,
		ChainSoftCap, GetOwner());
	if (IBSHittable* Hittable = Cast<IBSHittable>(A))
	{
		R.Final = Hittable->ReceiveHeroHit(Packet);
		R.bCrit = Packet.bCrit;
	}
	else
	{
		// Repli : dégâts sans armure par TakeDamage, recul par LaunchCharacter
		R.Final = BSCombatMath::ResolveDamage(Packet.BaseDamage, Packet.DamageStat, Packet.bCrit, Packet.CritDamage, 0.f, 0.f, Packet.bPhysical);
		if (R.Final > 0)
		{
			FHitResult HitResult;
			HitResult.ImpactPoint = TargetFeetM * BrecheCm;
			HitResult.ImpactNormal = -Packet.Direction;
			const FPointDamageEvent DamageEvent(static_cast<float>(R.Final), HitResult, Packet.Direction, nullptr);
			APawn* Instigator = Cast<APawn>(GetOwner());
			A->TakeDamage(static_cast<float>(R.Final), DamageEvent, Instigator ? Instigator->GetController() : nullptr, GetOwner());
			if (ACharacter* Ch = Cast<ACharacter>(A))
			{
				Ch->LaunchCharacter(Packet.Direction * BSCombatMath::EffectiveKnockback(Packet.Knockback, 0.f) * BrecheCm, true, false);
			}
		}
	}
	if (R.Final > 0)
	{
		const IBSHittable* After = Cast<IBSHittable>(A);
		const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(A);
		R.bKilled = (Enemy && Enemy->IsDead()) || (!Enemy && After && !After->CanReceiveHeroHit());
		// Le recul a coupé sa préparation : gain « interrupt » de la jauge
		R.bInterrupted = bWasWindingUp && Enemy && !R.bKilled && !Enemy->IsWindingUp();
		// Un nouveau recul remplace l'attraction en cours (une seule vitesse subie côté Godot)
		Pulls.RemoveAll([Id](const FPull& Pull) { return Pull.Id == Id; });
		FBSBrecheHitInfo Info;
		Info.Target = A;
		Info.FinalDamage = R.Final;
		Info.bCrit = R.bCrit;
		Info.Tag = FName(*Hit.Tag);
		Info.Blow = Hit.Blow;
		Info.DamageType = FName(*Hit.DamageType);
		Info.Direction = Packet.Direction;
		Info.bArea = Hit.bArea;
		Info.bKilled = R.bKilled;
		Info.bEmpowered = Kit.GetBody().IsEmpowered() && !bEmpoweredShown;
		bEmpoweredShown |= Info.bEmpowered;
		TickHits.Add(Info); // annoncée après la simulation du tick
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
	// `enemy_base.gd > pull_toward` : seuls les monstres sont tirés, jamais un boss, un héros adverse ni un Fanal ;
	// vitesse vers le centre × (1 − résistance au recul)
	ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(ActorOf(Id));
	FVector Feet;
	if (!Enemy || Enemy->ActorHasTag(TEXT("Boss")) || !TargetFeet(Id, Feet))
	{
		return;
	}
	const FVector Flat(Center.X - Feet.X, Center.Y - Feet.Y, 0.f);
	if (Flat.SizeSquared() < 1e-4f)
	{
		return;
	}
	Pulls.RemoveAll([Id](const FPull& Existing) { return Existing.Id == Id; });
	FPull Pull;
	Pull.Actor = Enemy;
	Pull.Id = Id;
	Pull.Direction = Flat.GetSafeNormal();
	Pull.Speed = Strength * (1.f - FMath::Clamp(Enemy->GetKnockbackResist(), 0.f, 1.f));
	Pulls.Add(Pull);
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
	// Boîte de `HitQuery.box` : de OriginFeet le long de Dir sur Width, épaisseur 2 × HalfThickness, hauteur 2,4 m depuis le sol
	const FVector F = FVector(Dir.X, Dir.Y, 0.f).GetSafeNormal();
	const FVector Center = (OriginFeet + F * (Width * 0.5f) + FVector(0, 0, BrecheDiscHeight * 0.5f)) * BrecheCm;
	const FVector Extent(Width * 0.5f * BrecheCm, HalfThickness * BrecheCm, BrecheDiscHeight * 0.5f * BrecheCm);
	const FQuat Rot = FRotator(0.f, BSHitGeometry::YawFromDir(F), 0.f).Quaternion();
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSBrecheBastion), false, GetOwner());
	W->OverlapMultiByObjectType(Overlaps, Center, Rot, BrecheTargetTypes(), FCollisionShape::MakeBox(Extent), Params);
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
	Owner->AddActorWorldOffset(Delta * BrecheCm, true, &Hit);
	return FeetMeters() + SubTickOffset;
}

float UBSBrecheComponent::RandomUnit()
{
	return Random.FRand();
}
