#include "Game/BSPlayableHero.h"

#include "Core/BSSettingsSubsystem.h"
#include "Camera/CameraComponent.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Hero/Control/BSHeroArmComponent.h"
#include "Hero/Control/BSHeroViewComponent.h"
#include "Presentation/BSModelPresenter.h"
#include "Presentation/BSPresentationData.h"

ABSPlayableHero::ABSPlayableHero()
{
	PrimaryActorTick.bCanEverTick = true;
	// Après le combat (secousse et kick de l'image) et le mouvement
	PrimaryActorTick.TickGroup = TG_PostPhysics;

	Model = CreateDefaultSubobject<UBSModelPresenter>(TEXT("Model"));
	Model->ModelId = TEXT("fantassin");
	BSPresentation::ApplyBody(GetCapsuleComponent(), TEXT("fantassin"));

	CameraArm = CreateDefaultSubobject<UBSHeroArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(RootComponent);
	CameraArm->bUsePawnControlRotation = true;
	CameraArm->bDoCollisionTest = true;
	CameraArm->bEnableCameraLag = false;
	CameraArm->ProbeChannel = ECC_Camera;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;

	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
}

void ABSPlayableHero::BeginPlay()
{
	Super::BeginPlay();
	const UBSGameDataSubsystem* Data = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
	if (!Data)
	{
		return;
	}
	CameraData = Data->GetData().Camera;
	const FBSCameraData& Cam = CameraData;
	const float HalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	// Pivot à PivotHeight m au-dessus des pieds ; épaule à droite (Godot : décalage latéral de la caméra)
	CameraArm->SetRelativeLocation(FVector(0.f, 0.f, Cam.PivotHeight * 100.f - HalfHeight));
	CameraArm->TargetArmLength = Cam.Distance * 100.f;
	CameraArm->SocketOffset = FVector(0.f, Cam.ShoulderOffset * 100.f, 0.f);
	CameraArm->ProbeSize = FMath::Max(Cam.ProbeRadius * 100.f, 5.f);
	StartPitchDeg = Cam.PitchDeg;
	// Le pion est possédé avant BeginPlay : on réapplique le tangage de départ lu dans les données
	if (AController* C = GetController())
	{
		C->SetControlRotation(FRotator(StartPitchDeg, GetActorRotation().Yaw, 0.f));
	}
}

void ABSPlayableHero::UpdateNearCamera(float HideDistanceM)
{
	const float DistanceM = FVector::Dist(Camera->GetComponentLocation(), CameraArm->GetComponentLocation()) / 100.f;
	// Retour un peu plus loin que le départ : pas de scintillement à la limite
	const bool bHide = DistanceM < HideDistanceM * (bHiddenNearCamera ? 1.15f : 1.f);
	if (bHide == bHiddenNearCamera)
	{
		return;
	}
	bHiddenNearCamera = bHide;
	// « Owner no see » et pas « hidden in game », qui appartient au clignotement après un coup
	ForEachComponent<UPrimitiveComponent>(false, [bHide](UPrimitiveComponent* C) { C->SetOwnerNoSee(bHide); });
}

void ABSPlayableHero::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Combat || !Camera)
	{
		return;
	}
	const FBSPresentationData& P = FBSPresentationData::Get();
	// Mêmes réglages que dans la partie complète (UBSMatchHeroRig::SetReduceMotion)
	const FBSGameSettings& Mine = UBSSettingsSubsystem::Current();
	Combat->ScreenShakeSetting = static_cast<float>(Mine.ScreenShake) * (Mine.bReduceMotion ? 0.2f : 1.f);
	Combat->bMeleeAimAssist = Mine.bAimAssist;
	float VerticalDeg = static_cast<float>(Mine.Fov) + Combat->GetDashFovKick();
	if (CameraArm)
	{
		BossCamera.Update(*this, *CameraArm, VerticalDeg, CameraData, DeltaSeconds);
		CameraArm->TargetArmLength = BossCamera.ArmLengthCm(CameraData);
		CameraArm->SocketOffset.Z = -static_cast<double>(BossCamera.DropCm());
		VerticalDeg += BossCamera.FovAddDeg(CameraData);
	}
	// Ressenti des coups : décalage (cm) dans le repère de la caméra et roulis ; jamais figé par le gel d'image
	const FVector Feedback = Combat->GetCameraFeedback(Camera->GetComponentRotation());
	// Boss géant : l'image se relève pour le garder entier, la visée (rotation de contrôle) ne change pas
	Camera->SetRelativeLocationAndRotation(FVector(0.f, Feedback.X, Feedback.Y),
		FRotator(BossCamera.GetTiltDeg(), 0.f, Feedback.Z));
	UBSHeroViewComponent::NoteAimDrop(*this, BossCamera.GetAimDropDeg());
	UpdateNearCamera(P.HeroHideDistanceM);

	// Champ de vision : fov vertical des réglages du jeu Godot, converti en horizontal pour l'écran, + kick du dash
	float Aspect = 16.f / 9.f;
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (const ULocalPlayer* LP = PC->GetLocalPlayer(); LP && LP->ViewportClient)
		{
			FVector2D Size;
			LP->ViewportClient->GetViewportSize(Size);
			if (Size.Y > 1.0)
			{
				Aspect = static_cast<float>(Size.X / Size.Y);
			}
		}
	}
	const float VerticalRad = FMath::DegreesToRadians(VerticalDeg);
	Camera->SetFieldOfView(FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(VerticalRad * 0.5f) * Aspect)));
}
