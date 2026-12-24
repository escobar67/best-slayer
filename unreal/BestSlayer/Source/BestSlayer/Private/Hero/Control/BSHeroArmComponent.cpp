#include "Hero/Control/BSHeroArmComponent.h"

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Presentation/BSPresentationData.h"

namespace
{
	/** Pivot déplacé de plus que cela en une image (cm) : téléportation. */
	constexpr double HeroArmTeleportCm = 300.0;
}

FVector UBSHeroArmComponent::BlendLocations(const FVector& DesiredArmLocation, const FVector& TraceHitLocation, bool bHitSomething, float DeltaTime)
{
	const FBSArmEase::FConfig& Rules = FBSPresentationData::Get().CameraArm;
	const APawn* Hero = Cast<APawn>(GetOwner());
	const UWorld* World = GetWorld();
	const FVector Origin = GetComponentLocation() + TargetOffset;
	const FVector Way = DesiredArmLocation - Origin;
	const double Full = Way.Size();
	// Alliés et bots n'ont pas d'image à eux : rien à lisser
	if (Rules.Whiskers <= 0 || !World || !Hero || !Hero->IsLocallyControlled() || Full < 1.0)
	{
		return Super::BlendLocations(DesiredArmLocation, TraceHitLocation, bHitSomething, DeltaTime);
	}
	if (FVector::DistSquared(Origin, LastOrigin) > HeroArmTeleportCm * HeroArmTeleportCm) { Ease.Reset(); }
	LastOrigin = Origin;
	TArray<float> Sides;
	const FCollisionQueryParams Query(FName(TEXT("BSHeroArm")), false, Hero);
	for (int32 I = 1; I <= Rules.Whiskers; ++I)
	{
		for (const float Side : {-1.f, 1.f})
		{
			const FVector Tip = Origin + FRotator(0.0, static_cast<double>(Side * Rules.StepDeg * static_cast<float>(I)), 0.0).RotateVector(Way);
			FHitResult Hit;
			const bool bHit = World->SweepSingleByChannel(Hit, Origin, Tip, FQuat::Identity, ProbeChannel, FCollisionShape::MakeSphere(ProbeSize), Query);
			Sides.Add(static_cast<float>(Full) / 100.f * (bHit && !Hit.bStartPenetrating ? Hit.Time : 1.f));
		}
	}
	const double Free = bHitSomething ? FVector::Dist(Origin, TraceHitLocation) : Full;
	const float Long = Ease.Step(Rules, static_cast<float>(Full) / 100.f, static_cast<float>(Free) / 100.f, Sides, DeltaTime);
	return Long * 100.f >= static_cast<float>(Full) - 0.01f ? DesiredArmLocation : Origin + Way * (static_cast<double>(Long) * 100.0 / Full);
}
