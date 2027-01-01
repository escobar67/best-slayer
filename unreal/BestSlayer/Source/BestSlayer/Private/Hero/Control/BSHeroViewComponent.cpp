#include "Hero/Control/BSHeroViewComponent.h"

#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Combat/BSHittable.h"
#include "Components/CapsuleComponent.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Control/BSHeroLensComponent.h"
#include "Hero/Control/BSHeroLockComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "Match/BSMatchHeroRig.h"
#include "Presentation/BSBossStage.h"
#include "Presentation/BSPresentationData.h"
#include "PvP/BSHeroRoster.h"
#include "PvP/BSPvpHeroes.h"

namespace
{
	constexpr double HeroViewCm = 100.0;
	/** Un ennemi se vise jusqu'à cette distance à plat (cm) ; un mur, seulement au-delà de min_point_m. */
	constexpr float HeroFoeNearestCm = 50.f;
	/** Retour du regard et du bras après une mort. */
	constexpr float HeroReturnS = 0.6f;
	constexpr float HeroReturnK = 7.f;
	/** Raccourcissement du bras en une image (cm) qui n'est pas un mouvement de caméra. */
	constexpr float HeroArmJumpCm = 20.f;

	enum class EHeroAimHit : uint8 { Ignored, Decor, Target };

	/** Ce que la visée fait d'un acteur sous le viseur : un allié, un mort ou une orbe ennemie ne la dévie pas. */
	EHeroAimHit HeroAimHitOf(const AActor* Struck, const UPrimitiveComponent* Part, const AActor& Hero)
	{
		if (const ABSEnemyBase* Foe = Cast<ABSEnemyBase>(Struck)) { return Foe->IsDead() ? EHeroAimHit::Ignored : EHeroAimHit::Target; }
		if (const ABSBossBase* Boss = Cast<ABSBossBase>(Struck)) { return Boss->IsDead() ? EHeroAimHit::Ignored : EHeroAimHit::Target; }
		const IBSHittable* Prop = Cast<IBSHittable>(Struck);
		const bool bTarget = Prop && Prop->CanReceiveHitFrom(Hero);
		// Un héros adverse du PvP se vise comme un ennemi
		if (Cast<APawn>(Struck)) { return bTarget ? EHeroAimHit::Target : EHeroAimHit::Ignored; }
		if (Cast<ABSEnemyProjectile>(Struck)) { return EHeroAimHit::Ignored; }
		// Une construction arrête la visée au point touché, sur son mur, qu'elle soit frappable ou non
		if (Prop) { return Prop->IsStone() ? EHeroAimHit::Decor : (bTarget ? EHeroAimHit::Target : EHeroAimHit::Ignored); }
		return Part && Part->GetCollisionObjectType() == ECC_WorldStatic ? EHeroAimHit::Decor : EHeroAimHit::Ignored;
	}

	FVector HeroFeet(const AActor& Hero)
	{
		const ACharacter* Body = Cast<ACharacter>(&Hero);
		const float Half = Body && Body->GetCapsuleComponent() ? Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.f;
		return Hero.GetActorLocation() - FVector(0.0, 0.0, static_cast<double>(Half));
	}
}

UBSHeroViewComponent::UBSHeroViewComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// Après le volant (longueur du bras et champ de l'image), avant le bras à ressort
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UBSHeroViewComponent::BeginPlay()
{
	Super::BeginPlay();
	AActor* Hero = GetOwner();
	Kit.Bind(Hero);
	Arm = Hero->FindComponentByClass<USpringArmComponent>();
	Eye = Hero->FindComponentByClass<UCameraComponent>();

	FBSFlatJson Controller;
	FBSFlatJson Feedback;
	TArray<FString> Errors;
	bLoaded = BSFlatJsonLoader::LoadDataFile(TEXT("hero_controller.json"), Controller, Errors)
		&& BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Feedback, Errors);
	if (bLoaded)
	{
		AimConfig.Load(Controller, Errors);
		CameraConfig.Load(Controller, Feedback, Errors);
	}
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Error, TEXT("Regard du héros : %s"), *Error); }

	if (UBSSevereKitComponent* Severe = Kit.GetSevere())
	{
		// Demain-9 : son plan d'ultime est déjà dans le volant
		FBSFlatJson HeroJson;
		if (BSFlatJsonLoader::LoadDataFile(TEXT("heroes/severe.json"), HeroJson, Errors)) { CastConfig.Load(HeroJson); }
		Severe->OnSevereEventBP.AddUniqueDynamic(this, &UBSHeroViewComponent::HandleSevereCast);
	}
	if (UBSMatchHeroRig* Rig = Kit.GetRig()) { AddTickPrerequisiteComponent(Rig); }
	// Fantassin : c'est l'acteur lui-même qui repose bras, décalage et champ à chaque image
	AddTickPrerequisiteActor(Hero);
	if (USpringArmComponent* Boom = Arm.Get())
	{
		Boom->AddTickPrerequisiteComponent(this);
		ShoulderCm = static_cast<float>(Boom->SocketOffset.Y);
		LastArmCm = Boom->TargetArmLength;
	}
}

void UBSHeroViewComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UBSSevereKitComponent* Severe = Kit.GetSevere())
	{
		Severe->OnSevereEventBP.RemoveDynamic(this, &UBSHeroViewComponent::HandleSevereCast);
	}
	Super::EndPlay(EndPlayReason);
}

APlayerController* UBSHeroViewComponent::LocalPlayer() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* Player = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	return Player && Player->IsLocalController() ? Player : nullptr;
}

// --- Visée ----------------------------------------------------------------------------------------------------------

bool UBSHeroViewComponent::Lens(FVector& OutAt, FVector& OutAxis) const
{
	const UCameraComponent* Cam = Eye.Get();
	const APlayerController* Player = LocalPlayer();
	if (!Cam || !Player)
	{
		return false;
	}
	OutAt = Cam->GetComponentLocation();
	FRotator Tilt = Cam->GetRelativeRotation();
	Tilt.Pitch -= static_cast<double>(AimDropDeg);
	if (const USpringArmComponent* Boom = Arm.Get())
	{
		// La prise du bras, pas l'objectif : une secousse ou un recul de caméra ne dévie pas le tir (hero_camera.gd)
		OutAt = Boom->GetSocketLocation(USpringArmComponent::SocketName);
		// Le bras n'a pas encore suivi le geste de cette image : l'objectif est tourné autour du pivot, sans retard
		const FRotator Old = Boom->GetComponentRotation();
		const FRotator Now = Player->GetControlRotation();
		const FVector Pivot = Boom->GetComponentLocation();
		const FVector Local = Boom->GetSocketRotation(USpringArmComponent::SocketName).UnrotateVector(OutAt - Pivot);
		const FQuat Turned = Now.Quaternion() * FRotator(Tilt.Pitch, 0.f, 0.f).Quaternion();
		if (FMath::Abs(FRotator::NormalizeAxis(Now.Yaw - Old.Yaw)) < 90.f)
		{
			OutAt = Pivot + Now.Quaternion().RotateVector(Local);
		}
		OutAxis = Turned.GetForwardVector();
		return true;
	}
	OutAxis = (Cam->GetComponentRotation() - FRotator(static_cast<double>(AimDropDeg), 0.0, 0.0)).Vector();
	return true;
}

void UBSHeroViewComponent::NoteAimDrop(const AActor& Hero, float Deg)
{
	if (UBSHeroViewComponent* Look = Hero.FindComponentByClass<UBSHeroViewComponent>()) { Look->AimDropDeg = Deg; }
}

FVector UBSHeroViewComponent::AimAxis(const APlayerController& Player)
{
	const UBSHeroViewComponent* Look = Player.GetPawn() ? Player.GetPawn()->FindComponentByClass<UBSHeroViewComponent>() : nullptr;
	FRotator At = Player.PlayerCameraManager ? Player.PlayerCameraManager->GetCameraRotation() : Player.GetControlRotation();
	if (Look && Player.GetViewTarget() == Player.GetPawn()) { At.Pitch -= static_cast<double>(Look->AimDropDeg); }
	return At.Vector();
}

float UBSHeroViewComponent::AimScreenDrop(const APlayerController* Player)
{
	const UBSHeroViewComponent* Look = Player && Player->GetPawn() ? Player->GetPawn()->FindComponentByClass<UBSHeroViewComponent>() : nullptr;
	if (!Look || Look->AimDropDeg <= 0.f || !Player->PlayerCameraManager || Player->GetViewTarget() != Player->GetPawn()) { return 0.f; }
	const float Half = UBSHeroLensComponent::VerticalFov(Player->PlayerCameraManager->GetFOVAngle(), UBSHeroLensComponent::ScreenAspect(Player)) * 0.5f;
	return FMath::Tan(FMath::DegreesToRadians(Look->AimDropDeg)) / FMath::Max(FMath::Tan(FMath::DegreesToRadians(Half)), 0.01f);
}

bool UBSHeroViewComponent::SolveAim(float& OutYawDeg, float& OutPitchDeg) const
{
	FVector At;
	FVector Axis;
	if (!bLoaded || !GetWorld() || !Lens(At, Axis))
	{
		return false;
	}
	const FVector Chest = HeroFeet(*GetOwner()) + FVector(0.0, 0.0, static_cast<double>(AimConfig.OriginHeightM) * HeroViewCm);
	// Cible verrouillée : le regard la rejoint en douceur, les coups n'attendent pas
	if (const UBSHeroLockComponent* Lock = GetOwner()->FindComponentByClass<UBSHeroLockComponent>())
	{
		FVector Held;
		if (Lock->AimPoint(At, Axis, Held))
		{
			const FBSAimAngles OnFoe = FBSHeroAimRules::AimFrom(Chest, Held, Axis, HeroFoeNearestCm);
			OutYawDeg = OnFoe.YawDeg;
			OutPitchDeg = OnFoe.PitchDeg;
			return true;
		}
	}
	// Le rayon part à la hauteur du héros : un ennemi entre la caméra et son dos ne retourne pas la visée
	const FVector From = At + Axis * FMath::Max(FVector::DotProduct(Chest - At, Axis), 0.0);
	FVector Point = At + Axis * (static_cast<double>(AimConfig.MaxRangeM) * HeroViewCm);
	float NearestCm = AimConfig.MinPointM * 100.f;
	FCollisionObjectQueryParams Types(ECC_WorldStatic);
	Types.AddObjectTypesToQuery(ECC_Pawn);
	Types.AddObjectTypesToQuery(ECC_WorldDynamic); // œufs de la Mère-Crachat, cubes du Grand Recycleur
	FCollisionQueryParams Query(FName(TEXT("BSHeroAim")), false, GetOwner());
	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByObjectType(Hits, From, Point, Types, Query);
	for (const FHitResult& Hit : Hits)
	{
		const AActor* Struck = Hit.GetActor();
		const EHeroAimHit Kind = Hit.bStartPenetrating ? EHeroAimHit::Ignored : HeroAimHitOf(Struck, Hit.GetComponent(), *GetOwner());
		if (Kind == EHeroAimHit::Ignored)
		{
			continue;
		}
		Point = Hit.ImpactPoint;
		if (Kind == EHeroAimHit::Target)
		{
			// Une cible collée se vise aussi (l'axe de la caméra passerait à 1 m d'elle), en son milieu et pas sur sa peau
			const float Depth = FBSHeroAimRules::BodyDepth(From, Axis, Struck->GetActorLocation(), Struck->GetSimpleCollisionRadius(), Hit.Distance);
			Point = From + Axis * static_cast<double>(Depth);
			NearestCm = HeroFoeNearestCm;
		}
		break;
	}
	const FBSAimAngles Aim = FBSHeroAimRules::AimFrom(Chest, Point, Axis, NearestCm);
	OutYawDeg = Aim.YawDeg;
	OutPitchDeg = Aim.PitchDeg;
	return true;
}

void UBSHeroViewComponent::AssistStick(float& YawDeg, float& PitchDeg, float Stick, float Dt) const
{
	FVector At;
	FVector Axis;
	if (!bAimAssist || !AimConfig.bAssist || !bLoaded || Stick <= 0.f || !GetWorld() || !Lens(At, Axis))
	{
		return;
	}
	const double Range = static_cast<double>(AimConfig.AssistRangeM) * HeroViewCm;
	const TArray<FVector> Points = Foes(Range, static_cast<double>(AimConfig.TargetHeightM) * HeroViewCm, true, true);
	const float Reach = static_cast<float>(Range + 200.0) + (Arm.IsValid() ? Arm->TargetArmLength : 0.f);
	const int32 Best = FBSHeroAimRules::Pick(At, Axis, Points, AimConfig.ConeDeg, Reach);
	if (Best < 0)
	{
		return;
	}
	// Pas d'aide à travers un mur
	const FCollisionQueryParams Query(FName(TEXT("BSHeroAssist")), false, GetOwner());
	if (GetWorld()->LineTraceTestByObjectType(At, Points[Best], FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		return;
	}
	const float Off = FBSHeroAimRules::AngleDeg(Axis, Points[Best] - At);
	const float Slow = FBSHeroAimRules::Slowdown(Off, AimConfig.ConeDeg, AimConfig.SlowFactor);
	const FBSAimAngles Pull = FBSHeroAimRules::Pull(FBSHeroAimRules::ErrorTo(At, Axis, Points[Best]), Stick, AimConfig.PullDegS, Dt);
	YawDeg = YawDeg * Slow + Pull.YawDeg;
	PitchDeg = PitchDeg * Slow + Pull.PitchDeg;
}

void UBSHeroViewComponent::NotePlacedLook()
{
	// L'aide de foule déjà ajoutée est réputée comprise dans le regard imposé : l'image ne bouge pas, puis la foule retombe
	PitchLeftDeg = 0.f;
}

TArray<FVector> UBSHeroViewComponent::Foes(double RangeCm, double HeightCm, bool bBosses, bool bRivals) const
{
	TArray<FVector> Out;
	for (const ACharacter* Foe : FoeBodies(RangeCm, bBosses, bRivals)) { Out.Add(HeroFeet(*Foe) + FVector(0.0, 0.0, HeightCm)); }
	return Out;
}

TArray<ACharacter*> UBSHeroViewComponent::FoeBodies(double RangeCm, bool bBosses, bool bRivals) const
{
	TArray<ACharacter*> Out;
	const FVector Hero = HeroFeet(*GetOwner());
	const auto Note = [&Out, &Hero, RangeCm](ACharacter& Foe)
	{
		if (FVector::DistSquared(HeroFeet(Foe), Hero) <= RangeCm * RangeCm) { Out.Add(&Foe); }
	};
	// En PvP, un monstre de l'autre côté du mur ne menace personne ici : ni foule, ni aide à la visée
	const bool bSplit = UBSPvpHeroTag::Of(GetOwner()) != nullptr;
	const auto Seen = [this](const AActor& Foe)
	{
		bool bSeen = false;
		BSHeroRoster::ForEach(Foe, [this, &bSeen](APawn& Target) { bSeen |= &Target == GetOwner(); });
		return bSeen;
	};
	for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && (!bSplit || Seen(**It))) { Note(**It); }
	}
	if (bBosses)
	{
		for (TActorIterator<ABSBossBase> It(GetWorld()); It; ++It)
		{
			if (!It->IsDead()) { Note(**It); }
		}
	}
	if (bRivals)
	{
		for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
		{
			if (*It == GetOwner() || Cast<ABSEnemyBase>(*It) || Cast<ABSBossBase>(*It)) { continue; }
			const IBSHittable* Rival = Cast<IBSHittable>(*It);
			if (Rival && Rival->CanReceiveHitFrom(*GetOwner())) { Note(**It); }
		}
	}
	return Out;
}

// --- Caméra ---------------------------------------------------------------------------------------------------------

void UBSHeroViewComponent::TickShoulder(float Dt, USpringArmComponent& Boom)
{
	const float Part = 1.f - FMath::Clamp(CameraConfig.CrowdShoulderCenter, 0.f, 1.f) * Crowd.Weight;
	const float Want = CameraConfig.ShoulderOffsetM * Part;
	const float Reach = Want + CameraConfig.ShoulderMarginM;
	float Free = 1000.f;
	if (Want > 0.f)
	{
		// Une sphère, pas un rayon : en biais contre un mur, un rayon laissait le bras partir de l'autre côté
		const FVector From = Boom.GetComponentLocation();
		const FVector Side = FRotationMatrix(FRotator(0.f, Boom.GetTargetRotation().Yaw, 0.f)).GetUnitAxis(EAxis::Y);
		FHitResult Hit;
		const FCollisionQueryParams Query(FName(TEXT("BSHeroShoulder")), false, GetOwner());
		if (GetWorld()->SweepSingleByObjectType(Hit, From, From + Side * (static_cast<double>(Reach) * HeroViewCm), FQuat::Identity,
			FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(CameraConfig.ProbeRadiusM * 100.f), Query)
			&& !Hit.bStartPenetrating)
		{
			Free = Reach * Hit.Time;
		}
	}
	const float Target = FBSHeroCameraRules::ShoulderTarget(CameraConfig.ShoulderOffsetM, Part, Free, CameraConfig.ShoulderMarginM);
	ShoulderCm = FBSHeroCameraRules::ShoulderStep(ShoulderCm, Target * 100.f, CameraConfig.ShoulderK, Dt);
	Boom.SocketOffset.Y = static_cast<double>(ShoulderCm);
}

void UBSHeroViewComponent::TickCrowd(float Dt, USpringArmComponent& Boom, APlayerController& Player)
{
	const bool bOn = bCrowdPull && CameraConfig.bCrowd && !Kit.IsDead();
	const FVector HeroM = GetOwner()->GetActorLocation() * (1.0 / HeroViewCm);
	if (!bOn)
	{
		CrowdTarget = 0.f;
	}
	else if (FBSHeroCameraRules::NeedsScan(ScanFrame, FBSHeroCameraRules::ScanEvery, ScanAt, HeroM, CameraConfig.RescanMoveM))
	{
		ScanAt = HeroM;
		TArray<FVector> Near = Foes(static_cast<double>(CameraConfig.CrowdRadiusM) * HeroViewCm * 1.5, 0.0, true);
		for (FVector& P : Near) { P = P * (1.0 / HeroViewCm); }
		CrowdTarget = FBSHeroCameraRules::CrowdWeight(HeroM, Near, CameraConfig.CrowdRadiusM, CameraConfig.CrowdStart, CameraConfig.CrowdFull);
	}
	++ScanFrame;
	Crowd.Step(CrowdTarget, CameraConfig, Dt);
	Boom.TargetArmLength += CameraConfig.CrowdExtraDistanceM * 100.f * Crowd.Weight;

	// La plongée s'ajoute au regard du joueur et s'en retire exactement : il garde son tangage
	const FBSPresentationData& P = FBSPresentationData::Get();
	FRotator Look = Player.GetControlRotation();
	const float User = FBSHeroCameraRules::UserPitch(static_cast<float>(FRotator::NormalizeAxis(Look.Pitch)), PitchAddDeg, P.PitchMinDeg, P.PitchMaxDeg);
	PitchAddDeg = FBSHeroCameraRules::PitchAssist(User, -CameraConfig.CrowdExtraPitchDeg * Crowd.Weight, P.PitchMinDeg, P.PitchMaxDeg);
	const float Total = User + PitchAddDeg;
	// Vue tenue par l'entrée d'un boss : la part de foule suit son cours, mais l'image n'en bouge pas, ni pendant ni au retour
	if (!UBSBossStage::HoldsView(GetWorld()) && !FMath::IsNearlyEqual(Total, static_cast<float>(FRotator::NormalizeAxis(Look.Pitch)), 0.0005f))
	{
		Look.Pitch = Total;
		Player.SetControlRotation(Look);
	}
}

void UBSHeroViewComponent::TickRevival(float Dt, USpringArmComponent& Boom, APlayerController& Player)
{
	const bool bDead = Kit.IsDead();
	const float Pitch = static_cast<float>(FRotator::NormalizeAxis(Player.GetControlRotation().Pitch));
	if (bDead && !bWasDead)
	{
		KeptPitchDeg = Pitch - PitchAddDeg;
	}
	if (!bDead && bWasDead)
	{
		// Le volant raccourcit son bras d'un coup : l'écart est gardé puis rendu en douceur
		ReturnS = HeroReturnS;
		PitchLeftDeg = KeptPitchDeg - (Pitch - PitchAddDeg);
	}
	bWasDead = bDead;
	const float Drop = LastArmCm - Boom.TargetArmLength;
	LastArmCm = Boom.TargetArmLength;
	if (ReturnS > 0.f)
	{
		ReturnS -= Dt;
		// Vu au saut lui-même : le volant ne raccourcit parfois qu'une image après la réapparition
		if (Drop > HeroArmJumpCm) { ArmCarryCm += Drop; }
	}
	if (bDead) { PitchLeftDeg = 0.f; }
	if (PitchLeftDeg != 0.f)
	{
		// Un reste à rendre, pas une cible : la souris du joueur s'y ajoute sans être combattue
		FRotator Look = Player.GetControlRotation();
		Look.Pitch += static_cast<double>(FBSHeroCameraRules::TakeShare(PitchLeftDeg, HeroReturnK, Dt));
		Player.SetControlRotation(Look);
	}
	ArmCarryCm = FMath::FInterpTo(ArmCarryCm, 0.f, Dt, HeroReturnK);
	Boom.TargetArmLength += ArmCarryCm;
}

void UBSHeroViewComponent::HandleSevereCast(const FBSSevereEventInfo& CastEvent)
{
	if (!CastConfig.bValid || !LocalPlayer())
	{
		return;
	}
	if (CastEvent.Kind == EBSSevereEventKind::UltimateWindup) { CastShot.Begin(CastEvent.Seconds, CastConfig); }
	else if (CastEvent.Kind == EBSSevereEventKind::UltimateWave && CastEvent.Name.IsNone()) { CastShot.Release(); }
	else if (CastEvent.Kind == EBSSevereEventKind::Died) { CastShot.Cancel(); }
}

void UBSHeroViewComponent::TickCast(float Dt, USpringArmComponent& Boom)
{
	UCameraComponent* Cam = Eye.Get();
	if (!CastShot.IsActive() || !Cam)
	{
		return;
	}
	const FVector2D Add = CastShot.Tick(Dt) * static_cast<double>(Kit.MotionScale());
	Boom.TargetArmLength += static_cast<float>(Add.Y) * 100.f;
	// Le volant repose son champ à chaque image : l'écart (degrés verticaux) s'y ajoute sans s'accumuler
	const float Aspect = UBSHeroLensComponent::ScreenAspect(LocalPlayer());
	const float Vertical = UBSHeroLensComponent::VerticalFov(Cam->FieldOfView, Aspect) + static_cast<float>(Add.X);
	Cam->SetFieldOfView(UBSHeroLensComponent::HorizontalFov(Vertical, Aspect));
}

void UBSHeroViewComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	USpringArmComponent* Boom = Arm.Get();
	APlayerController* Player = LocalPlayer();
	if (!bLoaded || !Boom || !Player || !GetWorld())
	{
		return;
	}
	TickRevival(DeltaTime, *Boom, *Player);
	TickCrowd(DeltaTime, *Boom, *Player);
	TickCast(DeltaTime, *Boom);
	TickShoulder(DeltaTime, *Boom);
}
