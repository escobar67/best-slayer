#include "Hero/Demain9/BSDemain9KitComponent.h"

#include "Hero/Common/BSHeroStepProbe.h"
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

// Noms préfixés D9 : les espaces anonymes de plusieurs fichiers sont fusionnés par les compilations groupées (unity).
namespace
{
	constexpr double D9SimStep = 1.0 / 60.0;
	/** Au-delà, l'image a trop traîné : on ne rattrape pas plus de 15 ticks (évite la spirale). */
	constexpr double D9MaxCatchUp = 0.25;
	constexpr double D9Cm = 100.0;
	/** Appui vers le bas du kick d'un coup droit devant (`camera_kick_model.gd > screen_dir`, codé en dur côté Godot). */
	constexpr float D9KickDepthFactor = 0.5f;
	/** Bande verticale des coups et hauteur des disques (`hit_query.gd`), marge du ramassage large. */
	constexpr float D9BandMinZ = -0.4f;
	constexpr float D9BandMaxZ = 2.2f;
	constexpr float D9DiscHeight = 2.4f;
	constexpr float D9GatherMargin = 2.f;
	/** `roster_kit.gd > _clip_path` : arrêt 8 cm avant le mur ; `_floor_point` : de +0,5 m à −6 m. */
	constexpr double D9WallGap = 0.08;
	constexpr double D9FloorUp = 0.5;
	constexpr double D9FloorDown = 6.0;

	/**
	 * Premier décor touché (m). Comme Godot, ignore la forme qui contient déjà le départ : sinon un héros collé à un
	 * mur ne toucherait plus rien.
	 */
	bool D9FirstWall(const UWorld& World, const FVector& From, const FVector& To, const FCollisionQueryParams& Params, FVector& OutPoint)
	{
		TArray<FHitResult> Hits;
		World.LineTraceMultiByObjectType(Hits, From * D9Cm, To * D9Cm, FCollisionObjectQueryParams(ECC_WorldStatic), Params);
		const FHitResult* First = nullptr;
		for (const FHitResult& Hit : Hits)
		{
			if (!Hit.bStartPenetrating && (!First || Hit.Time < First->Time))
			{
				First = &Hit;
			}
		}
		if (!First)
		{
			return false;
		}
		OutPoint = First->ImpactPoint / D9Cm;
		return true;
	}
}

void FBSDemain9PresentationTick::ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread,
	const FGraphEventRef& MyCompletionGraphEvent)
{
	if (Target && IsValid(Target))
	{
		Target->UpdateFrozen();
	}
}

UBSDemain9KitComponent::UBSDemain9KitComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	PresentationTick.bCanEverTick = true;
	PresentationTick.bStartWithTickEnabled = true;
	PresentationTick.TickGroup = TG_PostUpdateWork;
}

void UBSDemain9KitComponent::RegisterComponentTickFunctions(bool bRegister)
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

bool UBSDemain9KitComponent::LoadData(FBSDemain9Config& OutConfig, TArray<FString>& OutErrors)
{
	FBSFlatJson HeroJson;
	FBSFlatJson ControllerJson;
	FBSFlatJson FeedbackJson;
	FBSFlatJson LootJson;
	FBSFlatJson StatsJson;
	bool bOk = BSFlatJsonLoader::LoadDataFile(TEXT("heroes/demain_9.json"), HeroJson, OutErrors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("hero_controller.json"), ControllerJson, OutErrors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), FeedbackJson, OutErrors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("loot_items.json"), LootJson, OutErrors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("stats.json"), StatsJson, OutErrors);
	if (!bOk)
	{
		return false;
	}
	Kit.Stats.LoadCatalog(StatsJson);
	const FBSFlatReader StatsReader(StatsJson, TEXT("stats.json"), OutErrors);
	ChainFree = StatsReader.Num(TEXT("damage_chain.free_until"));
	ChainSoftCap = StatsReader.Num(TEXT("damage_chain.soft_cap"));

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

	const FBSFlatReader F(FeedbackJson, TEXT("feedback.json"), OutErrors);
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
	const FBSFlatReader C(ControllerJson, TEXT("hero_controller.json"), OutErrors);
	Presentation.DashFovLerpK = C.Num(TEXT("dash.fov_lerp_k"));
	Presentation.TurnSpeed = C.Num(TEXT("movement.turn_speed"));

	Sfx.Reset();
	const FString SfxPrefix = TEXT("sfx.");
	for (const FBSFlatJson::FEntry& Entry : HeroJson.Entries)
	{
		if (!Entry.bIsNumber && Entry.Key.StartsWith(SfxPrefix))
		{
			Sfx.Add(Entry.Key.RightChop(SfxPrefix.Len()), FName(*Entry.Text));
		}
	}
	return FBSDemain9Config::Load(HeroJson, ControllerJson, FeedbackJson, LootJson, OutConfig, OutErrors) && OutErrors.IsEmpty();
}

void UBSDemain9KitComponent::BeginPlay()
{
	Super::BeginPlay();
	Character = Cast<ACharacter>(GetOwner());
	CritStream.Initialize(RandomSeed);
	KitStream.Initialize(RandomSeed + 1);
	FBSDemain9Config Loaded;
	TArray<FString> Errors;
	if (LoadData(Loaded, Errors))
	{
		ApplyConfig(Loaded);
	}
	else
	{
		for (const FString& Error : Errors)
		{
			UE_LOG(LogBestSlayer, Error, TEXT("Demain-9 : %s"), *Error);
		}
	}
}

void UBSDemain9KitComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ReleaseFrozen(); // un ennemi figé au moment où le héros disparaît ne doit pas le rester
	Super::EndPlay(EndPlayReason);
}

void UBSDemain9KitComponent::ApplyConfig(const FBSDemain9Config& InConfig)
{
	KitConfig = InConfig;
	Kit.Configure(KitConfig);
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
	bConfigured = true;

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
		// Le kit impose la vitesse à chaque tick : ni freinage ni frottement du moteur, plafond au-dessus des ruées
		Cmc->GravityScale = KitConfig.Body.GravityMultiplier;
		Cmc->BrakingDecelerationWalking = 0.f;
		Cmc->BrakingDecelerationFalling = 0.f;
		Cmc->BrakingFrictionFactor = 0.f;
		Cmc->GroundFriction = 0.f;
		Cmc->FallingLateralFriction = 0.f;
		Cmc->AirControl = 0.f;
		const float Fastest = FMath::Max(FMath::Max(KitConfig.Body.DashSpeed, KitConfig.DashAttackStrikeSpeed),
			FMath::Max(KitConfig.ChargeStrikeSpeed, KitConfig.DiveSpeedH));
		Cmc->MaxWalkSpeed = Fastest * static_cast<float>(D9Cm) * 1.5f;
		Cmc->bOrientRotationToMovement = false;
		Character->bUseControllerRotationYaw = false;
	}
	// Le mouvement du personnage lit la vitesse imposée par le kit dans la même image
	Cmc->PrimaryComponentTick.AddPrerequisite(this, PrimaryComponentTick);
}

double UBSDemain9KitComponent::NowSeconds() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetRealTimeSeconds() : 0.0;
}

bool UBSDemain9KitComponent::IsHitstopFrozen() const
{
	return Hitstop.IsFrozen(static_cast<int64>(NowSeconds() * 1000.0));
}

FVector UBSDemain9KitComponent::FeetMeters() const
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
	return Feet / D9Cm;
}

void UBSDemain9KitComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bConfigured)
	{
		return;
	}
	FollowController();
	// Simulation à pas fixe de 60 Hz, comme le jeu Godot (les durées des JSON sont en ticks)
	Accumulator = FMath::Min(Accumulator + DeltaTime, D9MaxCatchUp);
	SubTickOffset = FVector::ZeroVector;
	FrameVelocitySum = FVector::ZeroVector;
	FrameTicks = 0;
	while (Accumulator >= D9SimStep)
	{
		StepSimulation();
		Accumulator -= D9SimStep;
		if (Accumulator >= D9SimStep)
		{
			// Le tick suivant part de là où celui-ci mène vraiment : l'avance prévue s'arrête au mur, elle aussi
			const FVector Chest = FeetMeters() + FVector(0.0, 0.0, FBSDemain9Kit::ChestHeight);
			SubTickOffset = ClipPath(Chest, Chest + SubTickOffset) - Chest;
		}
	}
	UCharacterMovementComponent* Cmc = Character.IsValid() ? Character->GetCharacterMovement() : nullptr;
	if (Cmc && FrameTicks > 1)
	{
		// Sous 60 images/s, le déplacement de l'image est celui de tous ses ticks, pas du dernier seulement
		KitVelocity = Cmc->Velocity;
		const FVector Mean = FrameVelocitySum / static_cast<double>(FrameTicks);
		Cmc->Velocity = FVector(Mean.X, Mean.Y, KitVelocity.Z);
		SentVelocity = Cmc->Velocity;
		bSentAverage = true;
	}
	CastCamera.Step(DeltaTime);
	SubTickOffset = FVector::ZeroVector;
	Shake.Step(DeltaTime);
	UpdateFacing(DeltaTime);
	UpdateBlink();
	const float FovTarget = Kit.IsDashing() ? Presentation.DashFovKickDeg * FMath::Clamp(ScreenShakeSetting, 0.f, 1.f) : 0.f;
	DashFov += (FovTarget - DashFov) * (1.f - FMath::Exp(-Presentation.DashFovLerpK * DeltaTime));
}

void UBSDemain9KitComponent::StepSimulation()
{
	if (!bConfigured)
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
	FBSDemain9Input In;
	In.bAttackPressed = bPendingAttack;
	In.bAttackHeld = bAttackHeldInput;
	In.bDashPressed = bPendingDash;
	In.bJumpPressed = bPendingJump;
	In.bSkillPressed = bPendingSkill;
	In.bUltimatePressed = bPendingUltimate;
	bPendingAttack = bPendingDash = bPendingJump = bPendingSkill = bPendingUltimate = false;
	In.MoveDir = FVector(MoveInput.X, MoveInput.Y, 0.0).GetClampedToMaxSize(1.0);
	In.AimYawDeg = AimYaw;
	const bool bAims = In.bAttackPressed || Kit.WantsSwingAim();
	// L'aimant (requête physique) ne sert qu'aux ticks où un coup du combo peut partir : clic ou coup en cours
	In.SwingYawDeg = bAims ? AssistedAimYaw() : AimYaw;
	In.bHasSwingYaw = true;
	In.StepRoomM = bAims ? StepRoomMeters(true) : -1.f;
	In.AimPitchDeg = AimPitch;
	In.Position = FeetMeters() + SubTickOffset;
	In.bGrounded = Cmc ? Cmc->IsMovingOnGround() : true;
	In.Velocity = Cmc ? Cmc->Velocity / D9Cm : FVector::ZeroVector;
	if (bSentAverage)
	{
		bSentAverage = false;
		if (Cmc && (Cmc->Velocity - SentVelocity).SizeSquared2D() < 1.0)
		{
			// Rien n'a freiné le héros : le kit repart de sa propre vitesse, pas de la moyenne de l'image
			In.Velocity.X = KitVelocity.X / D9Cm;
			In.Velocity.Y = KitVelocity.Y / D9Cm;
		}
	}

	KnockInterrupts = 0;
	Kit.Tick(In, *this);
	// Copies : un abonné Blueprint peut provoquer un coup reçu ou une réapparition, qui réécrivent les listes du kit
	const TArray<FBSDemain9EventData> TickEvents = Kit.GetEvents();
	const TArray<FBSDemain9HitRecord> TickHits = Kit.GetHits();
	const TMap<uint64, FCandidate> Struck = StruckShapes;
	StruckShapes.Reset();
	const FBSDemain9Feedback TickFeedback = Kit.GetFeedback();
	const FBSDemain9Move TickMove = Kit.GetMove();
	for (int32 i = 0; i < KnockInterrupts; ++i)
	{
		Kit.NotifyInterrupted();
	}

	if (TickMove.bTeleport)
	{
		// Fin de l'ultime : retour au point d'incantation sans collision (Godot `global_position =`)
		if (AActor* Owner = GetOwner())
		{
			const double Half = Character.IsValid() && Character->GetCapsuleComponent()
				? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0;
			Owner->SetActorLocation(TickMove.TeleportTo * D9Cm + FVector(0.0, 0.0, Half), false, nullptr, ETeleportType::TeleportPhysics);
		}
		SubTickOffset = FVector::ZeroVector;
		FrameVelocitySum = FVector::ZeroVector; // l'avance d'avant la pose ne compte plus
	}
	if (Cmc)
	{
		if (bConfigureCharacterMovement)
		{
			Cmc->GravityScale = Kit.GravityScale();
		}
		FVector V = TickMove.Velocity * D9Cm;
		if (!TickMove.bOverrideZ)
		{
			V.Z = Cmc->Velocity.Z;
		}
		Cmc->Velocity = V;
		if (TickMove.bOverrideZ && TickMove.Velocity.Z > 0.0 && Cmc->IsMovingOnGround())
		{
			Cmc->SetMovementMode(MOVE_Falling); // saut, rebond du Piqué : le personnage quitte le sol
		}
	}
	// Deux ticks dans la même image : le second part de là où le premier a mené le héros
	const double StepZ = TickMove.bOverrideZ ? TickMove.Velocity.Z : (Cmc && !Cmc->IsMovingOnGround() ? Cmc->Velocity.Z / D9Cm : 0.0);
	SubTickOffset += FVector(TickMove.Velocity.X, TickMove.Velocity.Y, StepZ) * D9SimStep;
	FrameVelocitySum += FVector(TickMove.Velocity.X, TickMove.Velocity.Y, 0.0) * D9Cm;
	++FrameTicks;

	const int32 ResetBefore = ResetCount;
	PlayFeedback(TickFeedback);
	for (const FBSHeroReflexEvent& Reflex : Kit.GetBody().Reflex.TakeEvents())
	{
		OnHeroReflex.Broadcast(Reflex);
	}
	for (const FBSDemain9HitRecord& Record : TickHits)
	{
		FBSDemain9HitInfo Info;
		Info.Target = FindActor(Record.Target);
		Info.FinalDamage = Record.Final;
		Info.bCrit = Record.bCrit;
		Info.bKilled = Record.bKilled;
		Info.bArea = Record.bArea;
		Info.Tag = FName(*Record.Tag);
		Info.Blow = Record.Blow;
		Info.DamageType = FName(*Record.DamageType);
		Info.bEmpowered = Record.bEmpowered;
		if (Info.Target)
		{
			FCandidate Shape;
			if (const FCandidate* Before = Struck.Find(Record.Target))
			{
				Shape = *Before; // un œuf ou un cube détruit par ce coup n'a déjà plus de collision à mesurer
			}
			else
			{
				ShapeOf(*Info.Target, Shape);
			}
			const FVector Away(Shape.Feet.X - Record.From.X, Shape.Feet.Y - Record.From.Y, 0.0);
			Info.Direction = Away.IsNearlyZero() ? Kit.AttackDir() : Away.GetSafeNormal();
			Info.ImpactPoint = (Shape.Feet + FVector(0.0, 0.0, Shape.Height * 0.5) - Info.Direction * Shape.Radius) * D9Cm;
			Info.TargetFeet = Shape.Feet * D9Cm;
			Info.TargetRadius = Shape.Radius * static_cast<float>(D9Cm);
			Info.TargetHeight = Shape.Height * static_cast<float>(D9Cm);
		}
		OnDemain9HitBP.Broadcast(Info);
		if (ResetCount != ResetBefore)
		{
			return; // un abonné a fait réapparaître le héros : la suite de ce tick est périmée
		}
	}
	if (ResetCount == ResetBefore)
	{
		PublishEvents(TickEvents);
	}
	if (Kit.IsDead() && !bDeathAnnounced)
	{
		bDeathAnnounced = true;
		OnHeroDiedBP.Broadcast();
	}
}

void UBSDemain9KitComponent::PublishEvents(const TArray<FBSDemain9EventData>& List)
{
	const int32 ResetBefore = ResetCount;
	for (const FBSDemain9EventData& E : List)
	{
		switch (E.Type)
		{
		case EBSDemain9Event::SwingStart:
		case EBSDemain9Event::LungeStart:
		case EBSDemain9Event::DiveStart:
		case EBSDemain9Event::AnchorPlaced:
		case EBSDemain9Event::Return:
		case EBSDemain9Event::UltimateStrike:
			if (E.Tag == TEXT("echo_seul"))
			{
				break; // l'écho rentre seul : le héros, lui, garde sa visée
			}
			// Le corps se tourne d'un coup vers l'action qui part, même stick tenu ailleurs
			bSnapFacing = true;
			SnapDirection = E.Dir;
			break;
		case EBSDemain9Event::UltimateWindup:
			CastCamera.Begin(static_cast<float>(E.Ticks) * FBSDemain9Kit::TickSeconds, KitConfig);
			break;
		case EBSDemain9Event::UltimateRelease:
			CastCamera.Release();
			break;
		case EBSDemain9Event::UltimateCancel:
			CastCamera.Cancel();
			break;
		default:
			break;
		}
		OnDemain9EventBP.Broadcast(ToInfo(E));
		if (ResetCount != ResetBefore)
		{
			return;
		}
	}
}

FBSDemain9EventInfo UBSDemain9KitComponent::ToInfo(const FBSDemain9EventData& E) const
{
	FBSDemain9EventInfo Info;
	Info.Kind = static_cast<EBSDemain9EventKind>(static_cast<uint8>(E.Type));
	Info.Cue = static_cast<EBSDemain9CueKind>(static_cast<uint8>(E.Cue));
	Info.Step = E.Step;
	Info.bFinisher = E.bFinisher;
	Info.bPause = E.bPause;
	Info.bCharge = E.bCharge;
	Info.bDisc = E.bDisc;
	Info.bCrit = E.bCrit;
	Info.ActiveIndex = E.ActiveIndex;
	Info.ActiveCount = E.ActiveCount;
	Info.Ticks = E.Ticks;
	Info.Count = E.Count;
	Info.Direction = E.Dir;
	Info.From = E.From * D9Cm;
	Info.To = E.To * D9Cm;
	Info.ReachCm = E.Reach * static_cast<float>(D9Cm);
	Info.HalfAngleDeg = E.HalfAngleDeg;
	Info.RadiusCm = E.Radius * static_cast<float>(D9Cm);
	Info.PitchDeg = E.PitchDeg;
	Info.ChargeRatio = E.Ratio;
	Info.EchoId = E.EchoId;
	Info.TargetActor = E.TargetId != 0 ? FindActor(E.TargetId) : nullptr;
	Info.Tag = FName(*E.Tag);
	Info.SoundEvent = SoundFor(E);
	return Info;
}

FName UBSDemain9KitComponent::SoundFor(const FBSDemain9EventData& E) const
{
	switch (E.Type)
	{
	case EBSDemain9Event::SwingActive:
		if (E.ActiveIndex != 1)
		{
			return NAME_None; // le souffle part avec la lame, une fois par coup
		}
		// `hero_hit_present.gd` demande « spin » pour le talon à retardement ; absent de la fiche, il prend le finisher
		if (Kit.IsPauseVariant() && Sfx.Contains(TEXT("spin")))
		{
			return Sfx.FindRef(TEXT("spin"));
		}
		return Sfx.FindRef(E.bFinisher ? TEXT("finisher") : TEXT("swing"));
	case EBSDemain9Event::Impact:
		return Sfx.FindRef(TEXT("impact"));
	case EBSDemain9Event::OrbReflected:
		return FName(TEXT("reflect"));
	case EBSDemain9Event::Cue:
		return E.Cue == EBSDemain9Cue::EchoRipe ? FName(TEXT("hero.echo_ripe")) : NAME_None;
	case EBSDemain9Event::DashStart:
	case EBSDemain9Event::DiveStart:
		return Sfx.FindRef(TEXT("dash"));
	case EBSDemain9Event::LungeStart:
		return Sfx.FindRef(E.bCharge ? TEXT("thrust") : TEXT("dash"));
	case EBSDemain9Event::ChargeFull:
		return FName(*E.Tag);
	case EBSDemain9Event::DiveBounce:
		return Sfx.FindRef(TEXT("plunge"));
	case EBSDemain9Event::EchoFired:
	case EBSDemain9Event::UltimateEcho:
		return Sfx.FindRef(TEXT("echo"));
	case EBSDemain9Event::AnchorPlaced:
		return Sfx.FindRef(TEXT("skill"));
	case EBSDemain9Event::Return:
		return Sfx.FindRef(TEXT("skill_return"));
	case EBSDemain9Event::UltimateWindup:
		return Sfx.FindRef(TEXT("ult_windup"));
	case EBSDemain9Event::UltimateRelease:
	case EBSDemain9Event::ZeroPoint:
		return Sfx.FindRef(TEXT("ult_release"));
	default:
		return NAME_None;
	}
}

float UBSDemain9KitComponent::AssistedAimYaw() const
{
	if (!bMeleeAimAssist || KitConfig.MeleeSnapDeg <= 0.f)
	{
		return AimYaw;
	}
	const FVector Feet = FeetMeters() + SubTickOffset;
	TArray<FCandidate> Near;
	Gather(Feet, KitConfig.MeleeSnapRangeM, false, Near);
	TArray<BSHitGeometry::FAimCandidate> Candidates;
	for (const FCandidate& Candidate : Near)
	{
		BSHitGeometry::FAimCandidate& Aim = Candidates.AddDefaulted_GetRef();
		Aim.Feet = Candidate.Feet;
		Aim.bEnemyProjectile = false;
	}
	return BSHitGeometry::MeleeSnapYaw(Feet, AimYaw, BSHitGeometry::AimAssistPoints(Candidates), KitConfig.MeleeSnapDeg,
		KitConfig.MeleeSnapRangeM);
}

float UBSDemain9KitComponent::StepRoomMeters(bool bGiven) const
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
	TArray<FCandidate> Near;
	if (!bFromFrame) { Gather(Feet, Rule.StepSeekM, false, Near); }
	for (const FCandidate& C : Near)
	{
		Points.Add(C.Feet);
		Radii.Add(C.Radius);
	}
	const FVector Dir = Kit.IsAttacking() ? Kit.AttackDir() : BSHitGeometry::DirFromYaw(AssistedAimYaw());
	const UCapsuleComponent* Body = Character.IsValid() ? Character->GetCapsuleComponent() : nullptr;
	return BSHeroStepProbe::Clip(GetWorld(), GetOwner(), Feet, Dir,
		bFromFrame ? GivenStepRoom : BSHitGeometry::StepRoom(Feet, Dir, Points, Radii, Rule.StepConeDeg, Rule.StepSeekM, Rule.StepGapM),
		Body ? static_cast<float>(Body->GetScaledCapsuleRadius() / D9Cm) : 0.4f);
}

// ---------------------------------------------------------------- Monde vu par le kit (IBSHeroWorld)

AActor* UBSDemain9KitComponent::FindActor(uint64 Key) const
{
	const TWeakObjectPtr<AActor>* Found = KnownTargets.Find(Key);
	return Found ? Found->Get() : nullptr;
}

void UBSDemain9KitComponent::ShapeOf(const AActor& Target, FCandidate& Out)
{
	const ACharacter* TargetCharacter = Cast<ACharacter>(&Target);
	if (const UCapsuleComponent* Capsule = TargetCharacter ? TargetCharacter->GetCapsuleComponent() : nullptr)
	{
		const double Half = Capsule->GetScaledCapsuleHalfHeight();
		Out.Feet = (Target.GetActorLocation() - FVector(0.0, 0.0, Half)) / D9Cm;
		Out.Radius = Capsule->GetScaledCapsuleRadius() / static_cast<float>(D9Cm);
		Out.Height = static_cast<float>(2.0 * Half / D9Cm);
		return;
	}
	FVector Origin;
	FVector Extent;
	Target.GetActorBounds(true, Origin, Extent);
	Out.Feet = (Origin - FVector(0.0, 0.0, Extent.Z)) / D9Cm;
	Out.Radius = static_cast<float>(FMath::Max(Extent.X, Extent.Y) / D9Cm);
	Out.Height = static_cast<float>(2.0 * Extent.Z / D9Cm);
}

void UBSDemain9KitComponent::Gather(const FVector& CenterMeters, float RadiusMeters, bool bProjectiles,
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
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSDemain9Kit), false, Owner);
	// Par type d'objet et non par canal : un boss qui charge ignore le canal Pawn, il doit rester touchable (Godot : couche)
	FCollisionObjectQueryParams Types(ECC_Pawn);
	Types.AddObjectTypesToQuery(ECC_WorldDynamic);
	World->OverlapMultiByObjectType(Overlaps, CenterMeters * D9Cm, FQuat::Identity, Types,
		FCollisionShape::MakeSphere((RadiusMeters + D9GatherMargin) * static_cast<float>(D9Cm)), Params);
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
		Candidate.bProjectile = bProjectiles;
		ShapeOf(*A, Candidate);
	}
}

template <typename TTest>
void UBSDemain9KitComponent::Collect(const FVector& Ref, float RadiusMeters, bool bProjectiles, TTest Test, TArray<uint64>& Out) const
{
	TArray<FCandidate> Candidates;
	Gather(Ref, RadiusMeters, bProjectiles, Candidates);
	// Contrat de IBSHeroWorld : distance croissante, puis identifiant (parties déterministes)
	Candidates.Sort([&Ref](const FCandidate& A, const FCandidate& B)
	{
		const double DA = (A.Feet - Ref).SizeSquared();
		const double DB = (B.Feet - Ref).SizeSquared();
		return DA != DB ? DA < DB : A.Key < B.Key;
	});
	for (const FCandidate& Candidate : Candidates)
	{
		if (Test(Candidate))
		{
			Out.Add(Candidate.Key);
		}
	}
}

FVector UBSDemain9KitComponent::ClipPath(const FVector& From, const FVector& To) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return To;
	}
	FVector Wall;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSDemain9Clip), false, GetOwner());
	if (!D9FirstWall(*World, From, To, Params, Wall))
	{
		return To;
	}
	return Wall - (To - From).GetSafeNormal() * D9WallGap;
}

FVector UBSDemain9KitComponent::FloorPoint(const FVector& P) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return P;
	}
	FVector Floor;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSDemain9Floor), false, GetOwner());
	const bool bFound = D9FirstWall(*World, P + FVector(0.0, 0.0, D9FloorUp), P - FVector(0.0, 0.0, D9FloorDown), Params, Floor);
	return bFound ? Floor : P;
}

void UBSDemain9KitComponent::QueryDisc(const FVector& CenterFeet, float Radius, TArray<uint64>& Out) const
{
	Collect(CenterFeet, Radius, false, [&](const FCandidate& T)
	{
		return BSHitGeometry::DiscHits(CenterFeet, Radius, D9DiscHeight, T.Feet, T.Radius, T.Height);
	}, Out);
}

void UBSDemain9KitComponent::QuerySweep(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const
{
	Collect(From, static_cast<float>((To - From).Size()) + Radius, false, [&](const FCandidate& T)
	{
		return BSHitGeometry::SweepHits(From, To, Radius, T.Feet, T.Radius, T.Height);
	}, Out);
}

void UBSDemain9KitComponent::QueryWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg,
	TArray<uint64>& Out) const
{
	Collect(OriginFeet, Reach, false, [&](const FCandidate& T)
	{
		return BSHitGeometry::WedgeHits(OriginFeet, Dir, Reach, HalfAngleDeg, D9BandMinZ, D9BandMaxZ, T.Feet, T.Radius, T.Height);
	}, Out);
}

void UBSDemain9KitComponent::QueryWedgePitched(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg,
	float PitchDeg, float PivotHeight, TArray<uint64>& Out) const
{
	Collect(OriginFeet, Reach, false, [&](const FCandidate& T)
	{
		return BSHitGeometry::PitchedWedgeHits(OriginFeet, Dir, Reach, HalfAngleDeg, D9BandMinZ, D9BandMaxZ, PitchDeg, PivotHeight,
			T.Feet, T.Radius, T.Height);
	}, Out);
}

void UBSDemain9KitComponent::QueryBox(const FVector& OriginFeet, const FVector& Dir, float Length, float HalfWidth,
	TArray<uint64>& Out) const
{
	// Aucune boîte dans le kit de Demain-9 (Bastion de Brèche) : version simple, pour tenir le contrat du monde
	const FVector Forward = Dir.GetSafeNormal2D();
	Collect(OriginFeet, Length + HalfWidth, false, [&](const FCandidate& T)
	{
		const FVector Rel = T.Feet - OriginFeet;
		const double Along = Rel.X * Forward.X + Rel.Y * Forward.Y;
		const double Side = FMath::Abs(Rel.Y * Forward.X - Rel.X * Forward.Y);
		return Along >= -T.Radius && Along <= Length + T.Radius && Side <= HalfWidth + T.Radius
			&& BSHitGeometry::InVerticalBand(OriginFeet, D9BandMinZ, D9BandMaxZ, T.Feet, T.Height);
	}, Out);
}

bool UBSDemain9KitComponent::TargetFeet(uint64 Id, FVector& OutFeet) const
{
	const AActor* A = FindActor(Id);
	if (!A)
	{
		return false;
	}
	FCandidate Shape;
	ShapeOf(*A, Shape);
	OutFeet = Shape.Feet;
	return true;
}

bool UBSDemain9KitComponent::TargetCenter(uint64 Id, FVector& OutCenter) const
{
	const AActor* A = FindActor(Id);
	if (!A)
	{
		return false;
	}
	FCandidate Shape;
	ShapeOf(*A, Shape);
	OutCenter = Shape.Feet + FVector(0.0, 0.0, Shape.Height * 0.5);
	return true;
}

bool UBSDemain9KitComponent::IsAlive(uint64 Id) const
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
		return !Boss->IsDead(); // un boss invulnérable un instant (entrée, changement de phase) garde sa marque
	}
	const IBSHittable* Hittable = Cast<IBSHittable>(A);
	return Hittable && Hittable->CanReceiveHeroHit();
}

bool UBSDemain9KitComponent::IsWindingUp(uint64 Id) const
{
	const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(FindActor(Id));
	return Enemy && Enemy->IsWindingUp();
}

bool UBSDemain9KitComponent::InterruptWindup(uint64 Id)
{
	ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(FindActor(Id));
	return Enemy && Enemy->InterruptWindup(GetOwner());
}

FBSKitHitResult UBSDemain9KitComponent::ApplyHit(uint64 Id, const FBSKitHit& Hit)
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
	const float CritChance = Kit.Stats.GetOr(TEXT("crit_chance"), 0.f);
	const bool bCrit = Hit.bCanCrit && CritChance > 0.f && CritStream.FRand() < CritChance;
	// Coup renforcé par une esquive lue : bonus de dégâts (`player.gd > _hero_opts`)
	const float DamageStat = Kit.Stats.GetOr(TEXT("damage_mult"), 1.f) * Kit.GetBody().EmpoweredDamageFactor();
	const FBSHitPacket Packet = BSKitHitPacket::Make(Hit, Feet, bCrit, Kit.Stats.GetOr(TEXT("crit_damage"), CritDamage), DamageStat,
		ChainFree, ChainSoftCap, GetOwner());

	const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(A);
	const bool bWasWindingUp = Enemy && Enemy->IsWindingUp();
	FCandidate Shape;
	ShapeOf(*A, Shape);
	StruckShapes.Add(Id, Shape);
	Result.Final = Hittable->ReceiveHeroHit(Packet);
	Result.bCrit = Packet.bCrit && Result.Final > 0;
	Result.bKilled = Result.Final > 0 && !IsAlive(Id);
	if (Result.Final > 0 && bWasWindingUp && !Result.bKilled && !Enemy->IsWindingUp())
	{
		++KnockInterrupts; // le recul a coupé la préparation (R7) : gain « interrupt » de la jauge
	}
	if (Hit.StunSeconds > 0.f && Result.Final > 0)
	{
		Stun(Id, Hit.StunSeconds);
	}
	return Result;
}

bool UBSDemain9KitComponent::IsBehindCover(const AActor& Target, const FVector& TargetFeetMeters, const FBSKitHit& Hit) const
{
	if (!AreaCover.bEnabled || AreaCover.ExemptTags.Contains(Hit.Tag)
		|| (TargetFeetMeters - Hit.From).SizeSquared2D() < static_cast<double>(AreaCover.MinDistance) * AreaCover.MinDistance)
	{
		return false;
	}
	const float Lift = Target.ActorHasTag(TEXT("Boss")) ? AreaCover.BossTargetLift : AreaCover.TargetLift;
	return !HasClearLine(Hit.From + FVector(0.0, 0.0, AreaCover.OriginLift), TargetFeetMeters + FVector(0.0, 0.0, Lift));
}

void UBSDemain9KitComponent::FollowController()
{
	AController* Controller = Character.IsValid() ? Character->GetController() : nullptr;
	if (Controller == FollowedController.Get())
	{
		return;
	}
	if (AController* Old = FollowedController.Get())
	{
		RemoveTickPrerequisiteActor(Old);
	}
	if (Controller)
	{
		AddTickPrerequisiteActor(Controller);
	}
	FollowedController = Controller;
}

void UBSDemain9KitComponent::Stun(uint64 Id, float Seconds)
{
	if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(FindActor(Id)))
	{
		Enemy->Stun(Seconds);
	}
}

void UBSDemain9KitComponent::PullToward(uint64 Id, const FVector& Center, float Strength)
{
	// Citadelle de Brèche : Demain-9 n'attire personne
}

void UBSDemain9KitComponent::QueryProjectiles(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const
{
	Collect(From, static_cast<float>((To - From).Size()) + Radius, true, [&](const FCandidate& T)
	{
		return BSHitGeometry::SweepHits(From, To, Radius, T.Feet, T.Radius, T.Height);
	}, Out);
}

void UBSDemain9KitComponent::QueryProjectilesWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg,
	TArray<uint64>& Out) const
{
	Collect(OriginFeet, Reach, true, [&](const FCandidate& T)
	{
		return BSHitGeometry::WedgeHits(OriginFeet, Dir, Reach, HalfAngleDeg, D9BandMinZ, D9BandMaxZ, T.Feet, T.Radius, T.Height);
	}, Out);
}

bool UBSDemain9KitComponent::ReflectProjectile(uint64 Id, const FVector& Dir)
{
	ABSEnemyProjectile* Orb = Cast<ABSEnemyProjectile>(FindActor(Id));
	AActor* Owner = GetOwner();
	if (!Orb || !Owner || !Orb->CanReceiveHeroHit())
	{
		return false;
	}
	// L'orbe repart dans l'axe du corps du héros (ABSEnemyProjectile::ReceiveHeroHit) : on l'aligne sur le coup avant
	Owner->SetActorRotation(FRotator(0.f, BSHitGeometry::YawFromDir(Dir), 0.f));
	FBSHitPacket Packet;
	Packet.From = FeetMeters();
	Packet.Direction = Dir;
	Packet.DamageStat = Kit.Stats.GetOr(TEXT("damage_mult"), 1.f) * Kit.GetBody().EmpoweredDamageFactor();
	Packet.Source = Owner;
	Orb->ReceiveHeroHit(Packet);
	return Orb->IsReflected();
}

int32 UBSDemain9KitComponent::BlockProjectilesInBox(const FVector& OriginFeet, const FVector& Dir, float Width, float HalfThickness)
{
	return 0; // Bastion de Brèche : sans objet pour Demain-9
}

FVector UBSDemain9KitComponent::MoveHero(const FVector& Delta)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FVector::ZeroVector;
	}
	// Pas avec collisions. L'avance des sous-ticks précédents (SubTickOffset) reste à faire par CharacterMovement :
	// elle compte dans le point rendu au kit, mais pas dans ce déplacement (sinon elle serait faite deux fois).
	// Les murs arrêtent le pas, pas les ennemis : l'Aller-retour les traverse (Godot : le héros ne heurte que le décor).
	Owner->SetActorLocation(Owner->GetActorLocation() + Delta * D9Cm, true);
	return FeetMeters() + SubTickOffset;
}

float UBSDemain9KitComponent::RandomUnit()
{
	return KitStream.FRand();
}

// ---------------------------------------------------------------- Coups reçus

float UBSDemain9KitComponent::ReceiveEnemyHit(const FBSEnemyHitPacket& Packet)
{
	if (!bConfigured)
	{
		return 0.f;
	}
	AActor* Source = Packet.Source.Get();
	const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Source);
	const FString EnemyId = Enemy ? Enemy->EnemyId.ToString() : FString();
	const bool bBoss = Source && Source->ActorHasTag(TEXT("Boss"));

	FBSHeroIncomingHit Incoming;
	Incoming.Damage = Packet.Damage;
	Incoming.Knockback = Packet.Knockback / static_cast<float>(D9Cm);
	Incoming.From = Packet.From / D9Cm;
	Incoming.HeroPosition = FeetMeters();
	Incoming.bPhysical = Packet.DamageType.IsNone() || Packet.DamageType == FName(TEXT("physique"));
	// Même règle que FBSHeroCombat::Interrupts : source inconnue = le coup coupe
	Incoming.bInterrupts = !KitConfig.bSuperArmor
		|| (bBoss ? KitConfig.bBossesInterrupt : EnemyId.IsEmpty() || KitConfig.SuperArmorInterrupters.Contains(EnemyId));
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
	const FBSHeroHurtResult R = Kit.ReceiveHit(Incoming);
	// Copie : un abonné peut provoquer un autre coup. Pendant un tick, StepSimulation diffuse ces événements lui-même
	const TArray<FBSDemain9EventData> HurtEvents = Kit.IsTicking() ? TArray<FBSDemain9EventData>() : Kit.GetEvents();
	if (R.bLanded)
	{
		StartHitstop(R.HitstopMs, TArray<uint64>());
		if (R.Trauma > 0.f)
		{
			Shake.Axis = KickScreenDir(GetOwner()->GetActorLocation() - Packet.From);
			Shake.Add(R.Trauma);
		}
	}
	PublishEvents(HurtEvents);
	if (!R.bDeathPrevented && (R.bLanded || R.bReadDodge))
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
		Info.Tag = Packet.Tag;
		Info.Health = GetHealth();
		Info.MaxHealth = GetMaxHealth();
		Info.Source = Source;
		Info.SourceId = Packet.SourceId;
		Info.Trauma = R.Trauma;
		OnHeroHurtBP.Broadcast(Info);
	}
	// Après l'armure même si un bouclier a tout pris : l'orbe s'arrête et le crochet accroche, comme dans Godot
	return static_cast<float>(R.AfterArmor);
}

void UBSDemain9KitComponent::ResetKit()
{
	ReleaseFrozen();
	Accumulator = 0.0;
	SubTickOffset = FVector::ZeroVector;
	bPendingAttack = bPendingDash = bPendingJump = bPendingSkill = bPendingUltimate = false;
	bDeathAnnounced = false;
	bSentAverage = false;
	DashFov = 0.f;
	Kit.Reset();
	++ResetCount;
	const TArray<FBSDemain9EventData> StopEvents = Kit.GetEvents();
	PublishEvents(StopEvents); // dash, charge, échos, ancre, marques, ultime : tout s'efface à l'écran
	KnownTargets.Reset();
	CastCamera.Cancel();
	bSnapFacing = false;
	Hitstop = FBSHitstopModel(Presentation.HitstopBudgetMs);
	Hitstop.Tiers = Presentation.Impact.Tiers;
	Shake.Trauma = 0.f;
	Kick = FBSCameraKickModel();
	Kick.InS = Presentation.KickInS;
	Kick.OutS = Presentation.KickOutS;
	UpdateBlink();
}

void UBSDemain9KitComponent::RespawnKit(float InvulnerabilitySeconds, float HealthRatio)
{
	ResetKit();
	Kit.Respawn(InvulnerabilitySeconds, HealthRatio);
	if (UCharacterMovementComponent* Cmc = Character.IsValid() ? Character->GetCharacterMovement() : nullptr)
	{
		Cmc->StopMovementImmediately();
	}
}

bool UBSDemain9KitComponent::AddStatModifier(FName StatName, EBSDemain9StatLayer StatLayer, float Amount, FName FromSource)
{
	const bool bKnown = Kit.Stats.AddModifier(StatName.ToString(), static_cast<EBSStatLayer>(static_cast<uint8>(StatLayer)), Amount,
		FromSource.ToString());
	if (!bKnown)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Demain-9 : stat inconnue « %s » (source %s)"), *StatName.ToString(), *FromSource.ToString());
	}
	Kit.RefreshStats();
	return bKnown;
}

void UBSDemain9KitComponent::AddSpecialEffect(FName EffectName, FName FromSource)
{
	SpecialSources.Emplace(EffectName.ToString(), FromSource);
	Kit.AddSpecial(EffectName.ToString());
}

void UBSDemain9KitComponent::RemoveAugmentSource(FName FromSource)
{
	Kit.Stats.RemoveSource(FromSource.ToString());
	for (int32 i = SpecialSources.Num() - 1; i >= 0; --i)
	{
		if (SpecialSources[i].Value == FromSource)
		{
			Kit.RemoveSpecial(SpecialSources[i].Key);
			SpecialSources.RemoveAt(i);
		}
	}
	Kit.RefreshStats();
}

bool UBSDemain9KitComponent::GetUltimateCamera(float& OutFovDeg, float& OutArmCm) const
{
	const float Motion = FMath::Clamp(ScreenShakeSetting, 0.f, 1.f);
	const FVector2D Offset = CastCamera.Offset() * static_cast<double>(Motion);
	OutFovDeg = static_cast<float>(Offset.X);
	OutArmCm = static_cast<float>(Offset.Y * D9Cm);
	return Motion > 0.f && CastCamera.Phase != FBSDemain9CastCamera::EPhase::Idle;
}

bool UBSDemain9KitComponent::GetAnchor(FVector& OutPointCm, float& OutRatio) const
{
	FVector PointMeters;
	if (!Kit.AnchorPoint(PointMeters))
	{
		OutPointCm = FVector::ZeroVector;
		OutRatio = 0.f;
		return false;
	}
	OutPointCm = PointMeters * D9Cm;
	OutRatio = Kit.AnchorRatio();
	return true;
}

bool UBSDemain9KitComponent::IsMarked(const AActor* Target) const
{
	return Target && Kit.IsMarked(static_cast<uint64>(Target->GetUniqueID()));
}

// ---------------------------------------------------------------- Ressenti (gel, secousse, kick, rotation)

void UBSDemain9KitComponent::PlayFeedback(const FBSDemain9Feedback& Fb)
{
	if (Fb.HitstopMs <= 0 && Fb.Trauma <= 0.f && Fb.KickM <= 0.f)
	{
		return;
	}
	StartHitstop(Fb.HitstopMs, Fb.FrozenTargets);
	if (Fb.Trauma > 0.f)
	{
		Shake.Axis = KickScreenDir(Fb.KickDir);
		Shake.Add(Fb.Trauma);
	}
	if (Fb.KickM > 0.f)
	{
		// Sens à l'écran fixé au moment du coup (un dash lancé pendant le kick ne le retourne pas)
		Kick.Kick(static_cast<float>(NowSeconds()), Fb.KickM, KickScreenDir(Fb.KickDir));
	}
	FBSHitFeedbackInfo Info;
	Info.HitstopMs = Fb.HitstopMs;
	Info.Trauma = Fb.Trauma;
	Info.KickCm = Fb.KickM * static_cast<float>(D9Cm);
	OnHitFeedbackBP.Broadcast(Info);
}

void UBSDemain9KitComponent::StartHitstop(int32 Ms, const TArray<uint64>& Targets)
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
	for (const uint64 Key : Targets)
	{
		if (AActor* A = FindActor(Key))
		{
			FreezeActor(A, true, (A->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D());
		}
	}
}

void UBSDemain9KitComponent::FreezeActor(AActor* Actor, bool bShakeTarget, const FVector& ShakeDir)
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

void UBSDemain9KitComponent::UpdateFrozen()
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
			FVector Tremble = FVector::ZeroVector;
			if (F.bShake)
			{
				Tremble = F.ShakeDir * (BSHitstopReturn::Recoil(Now, Now - F.FrozenAt, Presentation.Impact.PunchM, Presentation.FreezeShakeM, Presentation.FreezeShakeHz) * D9Cm);
			}
			Mesh->SetWorldLocationAndRotation(HeldAt + Tremble, F.FrozenRotation);
			continue;
		}
		if (!F.bReleased)
		{
			F.bReleased = true;
			F.ReleasedAt = Now;
			F.GapAtRelease = (HeldAt - SimWorld) / D9Cm;
			Mesh->bPauseAnims = false;
			Mesh->SetRelativeRotation(F.RelativeRotation); // l'orientation reprend tout de suite, le corps glisse en place
		}
		const FVector Remaining = BSHitstopReturn::Remaining(F.GapAtRelease, static_cast<float>(Now - F.ReleasedAt),
			Presentation.HitstopReturnS, Presentation.HitstopReturnMaxM);
		if (Remaining.IsNearlyZero())
		{
			Mesh->SetRelativeLocation(F.RelativeLocation);
			Frozen.RemoveAt(i);
		}
		else
		{
			Mesh->SetWorldLocation(SimWorld + Remaining * D9Cm);
		}
	}
}

void UBSDemain9KitComponent::ReleaseFrozen()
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

FVector2D UBSDemain9KitComponent::KickScreenDir(const FVector& WorldDir) const
{
	// `camera_kick_model.gd > screen_dir` : composante latérale, léger appui vers le bas pour la profondeur
	const FVector Flat = WorldDir.GetSafeNormal2D();
	if (!bHasCameraYaw || Flat.IsNearlyZero())
	{
		return FVector2D::ZeroVector;
	}
	const FRotationMatrix Cam(FRotator(0.f, LastCameraYaw, 0.f));
	const FVector2D V(FVector::DotProduct(Flat, Cam.GetUnitAxis(EAxis::Y)),
		-D9KickDepthFactor * FMath::Abs(FVector::DotProduct(Flat, Cam.GetUnitAxis(EAxis::X))));
	return V.GetSafeNormal();
}

FVector UBSDemain9KitComponent::GetCameraFeedback(FRotator CameraRotation) const
{
	LastCameraYaw = static_cast<float>(CameraRotation.Yaw);
	bHasCameraYaw = true;
	const float Now = static_cast<float>(NowSeconds());
	const FVector S = Shake.Offset(Now, ScreenShakeSetting);
	const FVector2D K = Kick.Offset(Now, ScreenShakeSetting);
	return FVector((S.X + K.X) * D9Cm, (S.Y + K.Y) * D9Cm, S.Z);
}

void UBSDemain9KitComponent::UpdateFacing(float DeltaTime)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	const float TargetYaw = BSHitGeometry::YawFromDir(bSnapFacing ? SnapDirection : Kit.Facing());
	FRotator Rot = Owner->GetActorRotation();
	if (bSnapFacing)
	{
		bSnapFacing = false;
		Rot.Yaw = TargetYaw;
	}
	else
	{
		const float Alpha = 1.f - FMath::Exp(-Presentation.TurnSpeed * DeltaTime);
		Rot.Yaw += FMath::FindDeltaAngleDegrees(static_cast<float>(Rot.Yaw), TargetYaw) * Alpha;
	}
	Owner->SetActorRotation(Rot);
}

void UBSDemain9KitComponent::UpdateBlink()
{
	if (!bBlinkOnHurt || !Character.IsValid() || !Character->GetMesh())
	{
		return;
	}
	// Clignotement pendant l'invulnérabilité après un coup reçu, toutes les 3 ticks (`hero_tick.gd`)
	const int32 Left = Kit.IsDead() ? 0 : Kit.VisibleIframesLeft();
	const bool bHide = Left > 0 && (Left / 3) % 2 == 1;
	if (bHide != bBlinkHidden)
	{
		bBlinkHidden = bHide;
		Character->GetMesh()->SetHiddenInGame(bHide, true);
	}
}
