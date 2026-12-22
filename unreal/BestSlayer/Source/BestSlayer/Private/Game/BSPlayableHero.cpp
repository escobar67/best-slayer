#include "Game/BSPlayableHero.h"

#include "Bosses/BSBossBase.h"
#include "Camera/CameraComponent.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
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

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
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

void ABSPlayableHero::UpdateBossFight(float DeltaSeconds)
{
	if (!CameraData.bBossFight || !CameraArm)
	{
		return;
	}
	const FBSPresentationData& P = FBSPresentationData::Get();
	float Want = 0.f;
	float WantClose = 0.f;
	for (TActorIterator<ABSBossBase> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && It->GetBossState() != EBSBossState::Intro
			&& FVector::Dist(It->GetActorLocation(), GetActorLocation()) <= CameraData.BossFightRangeM * 100.f)
		{
			Want = 1.f;
			WantClose = P.BossCloseShare(FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) / 100.f);
			break;
		}
	}
	BossFightShare = FMath::Lerp(BossFightShare, Want, 1.f - FMath::Exp(-CameraData.BossFightK * DeltaSeconds));
	if (FMath::Abs(BossFightShare - Want) < 0.001f)
	{
		BossFightShare = Want;
	}
	BossCloseShare = FMath::Lerp(BossCloseShare, WantClose, 1.f - FMath::Exp(-CameraData.BossFightK * DeltaSeconds));
	CameraArm->TargetArmLength = (CameraData.Distance + CameraData.BossFightExtraDistance * BossFightShare
		+ P.BossCloseExtraDistanceM * BossCloseShare) * 100.f;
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
	UpdateBossFight(DeltaSeconds);
	// Ressenti des coups : décalage (cm) dans le repère de la caméra et roulis ; jamais figé par le gel d'image
	const FVector Feedback = Combat->GetCameraFeedback(Camera->GetComponentRotation());
	// Cadrage rapproché : l'image se relève vers le buste du boss, la visée (rotation de contrôle) ne change pas
	const FBSPresentationData& P = FBSPresentationData::Get();
	Camera->SetRelativeLocationAndRotation(FVector(0.f, Feedback.X, Feedback.Y),
		FRotator(P.BossClosePitchUpDeg * BossCloseShare, 0.f, Feedback.Z));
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
	const float VerticalRad = FMath::DegreesToRadians(P.VerticalFovDeg + Combat->GetDashFovKick() + CameraData.BossFightFovAddDeg * BossFightShare);
	Camera->SetFieldOfView(FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(VerticalRad * 0.5f) * Aspect)));
}
