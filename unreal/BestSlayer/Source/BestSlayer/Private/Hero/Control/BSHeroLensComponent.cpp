#include "Hero/Control/BSHeroLensComponent.h"

#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/HitResult.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Control/BSHeroCameraRules.h"
#include "Hero/Control/BSHeroEntranceComponent.h"
#include "Hero/Control/BSHeroLensGuard.h"
#include "Hero/Control/BSHeroLockComponent.h"
#include "Hero/Control/BSHeroViewComponent.h"
#include "Match/BSMatchHeroRig.h"
#include "Presentation/BSBossStage.h"
#include "Presentation/BSClipAnimInstance.h"
#include "Presentation/BSPresentationData.h"
#include "PvP/BSPvpHeroes.h"

namespace
{
	constexpr double HeroLensCm = 100.0;
	/** Corps caché : rendu quand l'objectif s'en éloigne de plus que cela (cm). */
	constexpr float HeroLensBackCm = 25.f;
	/** Arme d'un allié, cachée avec lui si elle est à moins de cela (cm) ; lancée, elle reste visible. */
	constexpr double HeroLensWeaponCm = 200.0;
	/** Part de la sonde du bras gardée devant l'objectif quand la secousse le déplace. */
	constexpr float HeroLensClearPart = 0.6f;
	/** Réouverture de la secousse après un mur (1/s) ; elle se referme d'un coup. */
	constexpr float HeroLensOpenK = 10.f;

	FVector HeroLensFeetM(const ACharacter& Hero)
	{
		const double Half = static_cast<double>(Hero.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		return (Hero.GetActorLocation() - FVector(0.0, 0.0, Half)) * (1.0 / HeroLensCm);
	}

	/** De l'objectif à la capsule d'un corps (cm) ; négatif : dedans. */
	float HeroLensCapsuleCm(const ACharacter& Body, const FVector& LensAt)
	{
		const UCapsuleComponent* Shape = Body.GetCapsuleComponent();
		const double Radius = static_cast<double>(Shape->GetScaledCapsuleRadius());
		const double Straight = FMath::Max(static_cast<double>(Shape->GetScaledCapsuleHalfHeight()) - Radius, 0.0);
		const FVector Off = LensAt - Shape->GetComponentLocation();
		return static_cast<float>(FVector(Off.X, Off.Y, FMath::Max(FMath::Abs(Off.Z) - Straight, 0.0)).Size() - Radius);
	}

	/**
	 * De l'objectif à un corps (cm). La capsule d'un boss est bien plus large que lui par endroits : là, le long de ses os, à
	 * l'épaisseur de sa chair près. Sa chaîne n'est pas sa chair : lancée vers le héros, elle frôle l'objectif et effaçait le boss entier. Il ne disparaît que si l'objectif entre vraiment dans son métal.
	 */
	float HeroLensGapCm(const ACharacter& Body, const FVector& LensAt)
	{
		const USkeletalMeshComponent* Mesh = Body.GetMesh();
		const float Flesh = FBSPresentationData::Get().CameraBossFleshM * 100.f;
		if (!Cast<ABSBossBase>(&Body) || !Mesh || Flesh <= 0.f) { return HeroLensCapsuleCm(Body, LensAt); }
		if (FVector::Dist(LensAt, Mesh->Bounds.Origin) > Mesh->Bounds.SphereRadius + Flesh) { return Mesh->Bounds.SphereRadius; }
		float Nearest = Mesh->Bounds.SphereRadius;
		const UBSClipAnimInstance* Anim = Cast<UBSClipAnimInstance>(Mesh->GetAnimInstance());
		for (int32 I = 0; I < Mesh->GetNumBones(); ++I)
		{
			const FName Bone = Mesh->GetBoneName(I);
			if (Anim && Anim->GetRope().Bones.Contains(Bone)) { continue; }
			const FName Parent = Mesh->GetParentBone(Bone);
			const FVector At = Mesh->GetBoneLocation(Bone);
			Nearest = FMath::Min(Nearest, static_cast<float>(FMath::PointDistToSegment(LensAt, At, Parent.IsNone() ? At : Mesh->GetBoneLocation(Parent))));
		}
		return Nearest - Flesh;
	}
}

UBSHeroLensComponent::UBSHeroLensComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

float UBSHeroLensComponent::ScreenAspect(const APlayerController* Player)
{
	const ULocalPlayer* Local = Player ? Player->GetLocalPlayer() : nullptr;
	FVector2D Size = FVector2D::ZeroVector;
	if (Local && Local->ViewportClient) { Local->ViewportClient->GetViewportSize(Size); }
	return Size.Y > 1.0 ? static_cast<float>(Size.X / Size.Y) : 16.f / 9.f;
}

float UBSHeroLensComponent::VerticalFov(float HorizontalDeg, float Aspect)
{
	return FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(HorizontalDeg) * 0.5f) / FMath::Max(Aspect, 0.1f)));
}

float UBSHeroLensComponent::HorizontalFov(float VerticalDeg, float Aspect)
{
	return FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(VerticalDeg) * 0.5f) * Aspect));
}

void UBSHeroLensComponent::BeginPlay()
{
	Super::BeginPlay();
	AActor* Hero = GetOwner();
	Arm = Hero->FindComponentByClass<USpringArmComponent>();
	Eye = Hero->FindComponentByClass<UCameraComponent>();
	Entrance = Hero->FindComponentByClass<UBSHeroEntranceComponent>();
	if (USpringArmComponent* Boom = Arm.Get()) { AddTickPrerequisiteComponent(Boom); }
	if (UBSHeroViewComponent* View = Hero->FindComponentByClass<UBSHeroViewComponent>()) { AddTickPrerequisiteComponent(View); }
	if (UBSHeroEntranceComponent* Show = Entrance.Get())
	{
		PhaseHandle = Show->OnPhase.AddUObject(this, &UBSHeroLensComponent::HandlePhase);
		// Déjà commencée si l'arrivée a été lancée avant ce BeginPlay
		Asked = Show->GetShow().GetPhase();
	}

	FBSFlatJson Controller;
	FBSFlatJson Feedback;
	FBSFlatJson HeroJson;
	TArray<FString> Errors;
	bLoaded = BSFlatJsonLoader::LoadDataFile(TEXT("hero_controller.json"), Controller, Errors)
		&& BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Feedback, Errors);
	if (bLoaded)
	{
		FBSHeroCameraConfig Game;
		Game.Load(Controller, Feedback, Errors);
		ProbeRadiusM = Game.ProbeRadiusM;
		GameValues.Elev = -Game.PitchDeg;
		GameValues.Dist = Game.DistanceM;
		GameValues.AimUp = Game.PivotHeightM;
		GameValues.AimSide = Game.ShoulderOffsetM;

		const FName Id = Entrance.IsValid() ? Entrance->ResolveHeroId() : FName();
		const bool bHero = !Id.IsNone() && BSFlatJsonLoader::LoadDataFile(FString::Printf(TEXT("heroes/%s.json"), *Id.ToString()), HeroJson, Errors);
		const int32 Plans = bHero ? Sequence.Load(HeroJson, Feedback) : 0;
		if (Plans < 4) { UE_LOG(LogBestSlayer, Error, TEXT("Plans du héros « %s » : %d séquences filmées sur 4"), *Id.ToString(), Plans); }
	}
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Error, TEXT("Plans du héros : %s"), *Error); }
}

void UBSHeroLensComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UBSHeroEntranceComponent* Show = Entrance.Get()) { Show->OnPhase.Remove(PhaseHandle); }
	RemoveGuard();
	ClearBodies(nullptr, FVector::ZeroVector); // tout rendre
	GiveBack();
	if (ACameraActor* Shot = ShotCamera.Get()) { Shot->Destroy(); }
	Super::EndPlay(EndPlayReason);
}

APlayerController* UBSHeroLensComponent::LocalPlayer() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* Player = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	return Player && Player->IsLocalController() ? Player : nullptr;
}

void UBSHeroLensComponent::HandlePhase(EBSHeroPhase Phase)
{
	Asked = Phase;
}

float UBSHeroLensComponent::TraceDecor(const FVector& FromM, const FVector& ToM) const
{
	FHitResult Hit;
	const FCollisionQueryParams Query(FName(TEXT("BSHeroShot")), false, GetOwner());
	const bool bHit = GetWorld()->LineTraceSingleByObjectType(Hit, FromM * HeroLensCm, ToM * HeroLensCm,
		FCollisionObjectQueryParams(ECC_WorldStatic), Query);
	return bHit && !Hit.bStartPenetrating ? Hit.Distance / 100.f : -1.f;
}

bool UBSHeroLensComponent::MayTakeView(const APlayerController& Player) const
{
	// L'entrée d'un boss tourne la caméra du héros sans prendre de vue à elle : elle passe avant le plan du héros
	if (UBSBossStage::HoldsView(GetWorld())) { return false; }
	const AActor* Now = Player.GetViewTarget();
	return !Now || Now == GetOwner() || Now == ShotCamera.Get();
}

int32 UBSHeroLensComponent::FindAlly(FVector& OutAtM, bool& bOutFound) const
{
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	const UBSPvpHeroTag* Mine = UBSPvpHeroTag::Of(Hero);
	int32 Count = 0;
	double Best = static_cast<double>(Sequence.GetConfig().AllyMaxDistM);
	bOutFound = false;
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		const UBSHeroEntranceComponent* Other = *It != Hero ? It->FindComponentByClass<UBSHeroEntranceComponent>() : nullptr;
		if (!Other)
		{
			continue;
		}
		// En PvP, celui qui vient de le tuer n'est pas un allié qui vient le relever
		const UBSPvpHeroTag* Theirs = Mine ? UBSPvpHeroTag::Of(*It) : nullptr;
		if (Theirs && Theirs->Team != Mine->Team)
		{
			continue;
		}
		++Count;
		const FVector At = HeroLensFeetM(**It);
		const double Far = (At - HeroLensFeetM(*Hero)).Size();
		if (!Other->GetKit().IsDead() && Far < Best)
		{
			Best = Far;
			OutAtM = At;
			bOutFound = true;
		}
	}
	return Count;
}

FBSHeroShotView UBSHeroLensComponent::GameView(const APlayerController& Player) const
{
	const UCameraComponent* Cam = Eye.Get();
	const FQuat Turn = Cam->GetComponentQuat();
	FBSHeroShotView Out;
	FVector At = Cam->GetComponentLocation();
	if (Arm.IsValid())
	{
		// Même garde que l'image de jeu, sans toucher à son état : le plan se raccorde à ce qui sera montré
		const FVector Rest = Arm->GetSocketLocation(USpringArmComponent::SocketName);
		const FVector Way = At - Rest;
		if (Way.Size() >= 0.01) { At = Rest + Way * static_cast<double>(FMath::Min(ClearPart(Rest, Way), LensPart)); }
	}
	Out.PosM = At * (1.0 / HeroLensCm);
	Out.Rot = FBSPoseQuat(Turn.X, Turn.Y, Turn.Z, Turn.W);
	Out.FovDeg = VerticalFov(Cam->FieldOfView, ScreenAspect(&Player));
	return Out;
}

FBSHeroShotInput UBSHeroLensComponent::Read(const APlayerController& Player) const
{
	FBSHeroShotInput In;
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	const UCameraComponent* Cam = Eye.Get();
	const UBSHeroEntranceComponent* Show = Entrance.Get();
	In.HeroPosM = HeroLensFeetM(*Hero);
	In.BodyOffsetM = Show->GetBodyOffsetM();
	const USkeletalMeshComponent* Body = Hero->GetMesh();
	const FName Pelvis(TEXT("mixamorig_Hips"));
	if (Body && Body->GetBoneIndex(Pelvis) != INDEX_NONE)
	{
		In.bHasPelvis = true;
		In.PelvisOffsetM = Body->GetBoneLocation(Pelvis) * (1.0 / HeroLensCm) - In.HeroPosM;
	}
	In.HeroYawDeg = static_cast<float>(Hero->GetActorRotation().Yaw);
	In.CameraYawDeg = static_cast<float>(Cam->GetComponentRotation().Yaw);
	In.SequenceTimeS = Show->GetShow().IsPlaying() ? Show->GetShow().GetTimeS() : -1.f;
	In.LockS = Show->GetShow().LockRemainingS();
	In.bActing = Show->IsActing();
	In.ShakeScale = Show->GetKit().MotionScale();
	FindAlly(In.AllyPosM, In.bHasAlly);
	In.GameView = GameView(Player);
	In.GameValues = GameValues;
	In.GameValues.Fov = In.GameView.FovDeg;
	return In;
}

void UBSHeroLensComponent::GiveBack()
{
	if (!bOwnsView)
	{
		return;
	}
	bOwnsView = false;
	APlayerController* Player = Watcher.Get(); // celui à qui la vue a été prise, même s'il a quitté ce héros depuis
	if (Player && Player->GetViewTarget() == ShotCamera.Get()) { Player->SetViewTarget(GetOwner()); }
}

void UBSHeroLensComponent::CancelShot()
{
	Asked = EBSHeroPhase::None;
	Sequence.Cancel();
	Sequence.ClearGrade();
	bGradeMuted = true;
	GiveBack();
	ShowGrade();
}

void UBSHeroLensComponent::ShowGrade()
{
	const float Amount = Sequence.GetGrade();
	if (Amount > 0.f && !DeathGrade)
	{
		const FBSHeroDeathGradeConfig& Look = Sequence.GetConfig().Grade;
		UPostProcessComponent* Made = NewObject<UPostProcessComponent>(GetOwner());
		Made->SetupAttachment(GetOwner()->GetRootComponent());
		Made->bUnbound = true;
		Made->Priority = 20.f;
		Made->Settings.bOverride_ColorSaturation = true;
		Made->Settings.ColorSaturation = FVector4(1.0, 1.0, 1.0, static_cast<double>(Look.Saturation));
		Made->Settings.bOverride_VignetteIntensity = true;
		Made->Settings.VignetteIntensity = Look.Vignette * 2.f;
		// Teinte des ombres seules : le corps éclairé reste lisible (fx_death_grade.gdshader)
		const FLinearColor Cold = FLinearColor(FColor::FromHex(Look.Tint)) * Look.TintMix;
		Made->Settings.bOverride_ColorGainShadows = true;
		Made->Settings.ColorGainShadows = FVector4(1.0, 1.0, 1.0, static_cast<double>(1.f - Look.TintMix));
		Made->Settings.bOverride_ColorOffsetShadows = true;
		Made->Settings.ColorOffsetShadows = FVector4(static_cast<double>(Cold.R), static_cast<double>(Cold.G), static_cast<double>(Cold.B), 0.0);
		Made->RegisterComponent();
		DeathGrade = Made;
	}
	if (UPostProcessComponent* Shade = DeathGrade.Get())
	{
		Shade->bEnabled = Amount > 0.001f;
		Shade->BlendWeight = Amount;
	}
}

float UBSHeroLensComponent::ClearPart(const FVector& Rest, const FVector& Way) const
{
	FHitResult Hit;
	const FCollisionQueryParams Query(FName(TEXT("BSHeroLens")), false, GetOwner());
	const bool bHit = GetWorld()->SweepSingleByObjectType(Hit, Rest, Rest + Way, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic),
		FCollisionShape::MakeSphere(ProbeRadiusM * 100.f * HeroLensClearPart), Query);
	return !bHit ? 1.f : (Hit.bStartPenetrating ? 0.f : Hit.Time);
}

FVector UBSHeroLensComponent::KeepClear(const FVector& Wanted, float Dt)
{
	if (!Arm.IsValid())
	{
		return Wanted;
	}
	const FVector Rest = Arm->GetSocketLocation(USpringArmComponent::SocketName);
	const UBSHeroLockComponent* Lock = GetOwner()->FindComponentByClass<UBSHeroLockComponent>();
	LensShake = FMath::FInterpTo(LensShake, Lock ? Lock->ShakeShare() : 1.f, Dt, HeroLensOpenK);
	const FVector Way = (Wanted - Rest) * static_cast<double>(LensShake);
	const float Allowed = Way.Size() < 0.01 ? 1.f : ClearPart(Rest, Way);
	LensPart = Allowed < LensPart ? Allowed : FMath::FInterpTo(LensPart, Allowed, Dt, HeroLensOpenK);
	return Rest + Way * static_cast<double>(LensPart);
}

void UBSHeroLensComponent::ClearBodies(APlayerController* Player, const FVector& LensAt)
{
	if (APlayerController* Before = HiddenFor.Get())
	{
		for (const TWeakObjectPtr<UPrimitiveComponent>& Part : HiddenParts) { Before->HiddenPrimitiveComponents.RemoveSwap(Part); }
	}
	HiddenParts.Reset();
	HiddenFor = Player;
	const TSet<TWeakObjectPtr<ACharacter>> Were = MoveTemp(HiddenBodies);
	HiddenBodies.Reset();
	const float Margin = FBSPresentationData::Get().CameraBodyMarginM * 100.f;
	if (!Player || Margin <= 0.f || !GetWorld()) { return; }
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		ACharacter* Body = *It;
		// Rendu un peu plus loin que caché : pas de clignotement à la limite
		if (Body == GetOwner() || HeroLensGapCm(*Body, LensAt) > Margin + (Were.Contains(Body) ? HeroLensBackCm : 0.f)) { continue; }
		HiddenBodies.Add(Body);
		const bool bHero = UBSMatchHeroRig::Of(Body) != nullptr;
		Body->ForEachComponent<UMeshComponent>(false, [this, Body, bHero, Player](UMeshComponent* Part)
		{
			const bool bWorn = Part == Body->GetMesh() || Part->IsAttachedTo(Body->GetMesh());
			// L'arme d'un héros est posée à part ; un effet ne porte pas d'ombre
			const bool bWeapon = bHero && Part->CastShadow && Part->IsA<UStaticMeshComponent>() && FVector::Dist(Part->Bounds.Origin, Body->GetActorLocation()) < HeroLensWeaponCm;
			if (!bWorn && !bWeapon) { return; }
			Player->HiddenPrimitiveComponents.Add(Part);
			HiddenParts.Add(Part);
		});
	}
}

void UBSHeroLensComponent::SeatGuard(APlayerController& Player)
{
	APlayerCameraManager* Manager = Player.PlayerCameraManager;
	if (!Manager || (Guard && Guarded.Get() == Manager))
	{
		return;
	}
	RemoveGuard();
	Guard = Cast<UBSHeroLensGuard>(Manager->AddNewCameraModifier(UBSHeroLensGuard::StaticClass()));
	Guarded = Manager;
	if (Guard) { Guard->Lens = this; }
}

void UBSHeroLensComponent::RemoveGuard()
{
	if (APlayerCameraManager* Manager = Guarded.Get(); Manager && Guard) { Manager->RemoveCameraModifier(Guard); }
	Guard = nullptr;
	Guarded = nullptr;
}

void UBSHeroLensComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	APlayerController* Player = LocalPlayer();
	if (!bLoaded || !Player || !Eye.IsValid() || !Cast<ACharacter>(GetOwner()))
	{
		RemoveGuard();
		Asked = EBSHeroPhase::None; // héros d'un allié : ses séquences ne prennent pas cette image
		if (bOwnsView || Sequence.IsGrading()) { CancelShot(); } // contrôleur parti en plein plan : rien ne reste affiché
		return;
	}
	SeatGuard(*Player);
	// Un plan filme son sujet de près : rien ne s'y cache
	const bool bGameView = Player->PlayerCameraManager && Player->GetViewTarget() == GetOwner() && !UBSBossStage::HoldsView(GetWorld());
	ClearBodies(bGameView ? Player : nullptr, bGameView ? Player->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector);
	TickShot(DeltaTime, *Player);
	if (MayTakeView(*Player))
	{
		// Coupe franche ou héros replacé ailleurs : sans ce signal, le flou de mouvement traîne une image entière
		const FBSHeroShotView Now = Sequence.IsActive() ? Sequence.GetView() : GameView(*Player);
		if (bShownBefore && FBSHeroShotRules::IsCut(LastShown, Now, DeltaTime) && Player->PlayerCameraManager) { Player->PlayerCameraManager->SetGameCameraCutThisFrame(); }
		LastShown = Now;
	}
	bShownBefore = MayTakeView(*Player);
}

void UBSHeroLensComponent::TickShot(float DeltaTime, APlayerController& Viewer)
{
	APlayerController* Player = &Viewer;
	const UBSHeroEntranceComponent* Show = Entrance.Get();
	if (!Show)
	{
		return;
	}
	const bool bDead = Show->GetKit().IsDead();
	if (!bDead) { bGradeMuted = false; }
	const bool bGrade = bDead && !bGradeMuted;
	Sequence.HoldGrade(bGrade);
	if (Asked == EBSHeroPhase::None && !Sequence.IsActive() && !Sequence.IsGrading())
	{
		return;
	}
	if (bOwnsView && !MayTakeView(*Player))
	{
		// Une entrée de boss ou l'écran de fin a pris l'image : le plan s'efface sans la reprendre. L'entrée d'un boss
		// tourne la caméra du héros : la vue lui est rendue si elle est encore à celle du plan.
		Sequence.Cancel();
		if (Player->GetViewTarget() == ShotCamera.Get() && Player->PlayerCameraManager) { Player->PlayerCameraManager->SetGameCameraCutThisFrame(); }
		GiveBack();
	}
	const FBSHeroShotInput In = Read(*Player);
	const auto Trace = [this](const FVector& FromM, const FVector& ToM) { return TraceDecor(FromM, ToM); };
	const EBSHeroPhase Next = Asked;
	Asked = EBSHeroPhase::None;
	if (Next != EBSHeroPhase::None && MayTakeView(*Player))
	{
		FVector AllyAtM;
		bool bNear = false;
		Sequence.Begin(Next, static_cast<EBSHeroShotMode>(Shots), FindAlly(AllyAtM, bNear) > 0, In, Trace);
	}
	else
	{
		if (Sequence.GetPhase() == EBSHeroPhase::Death && !bDead) { Sequence.OnRespawned(); }
		Sequence.Tick(DeltaTime, In, Trace);
	}
	Sequence.HoldGrade(bGrade); // suit la vie du héros : ni l'option des plans ni une entrée de boss ne le laisse affiché
	ShowGrade();
	if (!Sequence.IsActive())
	{
		GiveBack();
		return;
	}

	if (!ShotCamera)
	{
		FActorSpawnParameters Params;
		Params.Owner = GetOwner();
		Params.ObjectFlags |= RF_Transient;
		ShotCamera = GetWorld()->SpawnActor<ACameraActor>(Params);
	}
	ACameraActor* Shot = ShotCamera.Get();
	if (!Shot)
	{
		return;
	}
	const FBSHeroShotView& View = Sequence.GetView();
	UCameraComponent* Film = Shot->GetCameraComponent();
	Film->bConstrainAspectRatio = false;
	Film->SetFieldOfView(HorizontalFov(View.FovDeg, ScreenAspect(Player)));
	Film->PostProcessSettings = Eye->PostProcessSettings;
	Film->PostProcessBlendWeight = Eye->PostProcessBlendWeight;
	Shot->SetActorLocationAndRotation(View.PosM * HeroLensCm, FQuat(View.Rot.X, View.Rot.Y, View.Rot.Z, View.Rot.W));
	if (!bOwnsView)
	{
		bOwnsView = true;
		Watcher = Player;
		Player->SetViewTarget(Shot);
	}
}
