#include "Presentation/BSBossCamera.h"

#include "Bosses/BSBossBase.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Presentation/BSPresentationData.h"

void FBSBossCamera::Update(const UWorld* World, const FVector& HeroLocation, float FeetZ, const UCameraComponent* Camera,
	float ControlPitchDeg, float VerticalFovDeg, const FBSCameraData& Data, float DeltaSeconds)
{
	const FBSPresentationData& P = FBSPresentationData::Get();
	float WantFight = 0.f;
	float WantClose = 0.f;
	float WantTilt = 0.f;
	if (Data.bBossFight && World && Camera)
	{
		// Le plus proche encore debout et déjà entré : avec deux boss, la caméra ne cadre jamais un corps
		const ABSBossBase* Framed = nullptr;
		double Nearest = static_cast<double>(Data.BossFightRangeM) * 100.0;
		for (TActorIterator<ABSBossBase> It(World); It; ++It)
		{
			const double Away = FVector::Dist(It->GetActorLocation(), HeroLocation);
			if (!It->IsDead() && It->GetBossState() != EBSBossState::Intro && Away <= Nearest)
			{
				Framed = *It;
				Nearest = Away;
			}
		}
		if (Framed)
		{
			const FVector BossLocation = Framed->GetActorLocation();
			WantFight = 1.f;
			WantClose = P.BossCloseShare(FVector::Dist2D(BossLocation, HeroLocation) / 100.f);
			if (const USkeletalMeshComponent* Mesh = Framed->GetMesh())
			{
				const FVector Eye = Camera->GetComponentLocation();
				const FBoxSphereBounds Box = Mesh->Bounds;
				FBSBossFraming::FView View;
				View.CameraHeightM = static_cast<float>(Eye.Z - FeetZ) / 100.f;
				View.PitchDeg = ControlPitchDeg;
				View.VerticalFovDeg = VerticalFovDeg;
				View.BossTopM = static_cast<float>(Box.Origin.Z + Box.BoxExtent.Z - FeetZ) / 100.f;
				View.BossDistanceM = static_cast<float>(FVector::Dist2D(Eye, BossLocation)) / 100.f;
				View.HeroDistanceM = static_cast<float>(FVector::Dist2D(Eye, HeroLocation)) / 100.f;
				WantTilt = P.BossFraming.TiltDeg(View);
			}
		}
	}
	const float K = 1.f - FMath::Exp(-Data.BossFightK * DeltaSeconds);
	FightShare = FMath::Lerp(FightShare, WantFight, K);
	CloseShare = FMath::Lerp(CloseShare, WantClose, K);
	Tilt = FMath::Lerp(Tilt, WantTilt, 1.f - FMath::Exp(-P.BossTiltK * DeltaSeconds));
}

float FBSBossCamera::ArmLengthCm(const FBSCameraData& Data) const
{
	return (Data.Distance + Data.BossFightExtraDistance * FightShare + FBSPresentationData::Get().BossCloseExtraDistanceM * CloseShare) * 100.f;
}
