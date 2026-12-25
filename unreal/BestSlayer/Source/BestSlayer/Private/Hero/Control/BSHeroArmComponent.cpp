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

FBSArmEase::FFan UBSHeroArmComponent::Feel(const FVector& Origin, const FVector& Tip) const
{
	const FBSArmEase::FConfig& Rules = FBSPresentationData::Get().CameraArm;
	const FVector Way = Tip - Origin;
	const float Full = static_cast<float>(Way.Size()) / 100.f;
	const FCollisionQueryParams Query(FName(TEXT("BSHeroArm")), false, GetOwner());
	const auto Turned = [&Way, &Rules](int32 Step) { return FRotator(0.0, static_cast<double>(Rules.StepDeg * static_cast<float>(Step)), 0.0).RotateVector(Way); };
	const auto Touch = [this, &Origin, &Query](const FVector& Along, FHitResult& OutHit)
	{
		return GetWorld()->SweepSingleByChannel(OutHit, Origin, Origin + Along, FQuat::Identity, ProbeChannel, FCollisionShape::MakeSphere(ProbeSize), Query)
			&& !OutHit.bStartPenetrating;
	};
	FBSArmEase::FFan Fan;
	FHitResult Hit;
	Fan.FreeM = Touch(Way, Hit) ? Full * Hit.Time : Full;
	for (int32 I = 1; I <= Rules.Whiskers; ++I)
	{
		for (const int32 Side : {-1, 1})
		{
			FBSArmEase::FSide One{Full, Full};
			const FVector Along = Turned(Side * I);
			if (Touch(Along, Hit))
			{
				One.FreeM = Full * Hit.Time;
				One.NextM = FBSArmEase::Carry(One.FreeM, static_cast<float>(FVector::DotProduct(Along, Hit.Normal)), static_cast<float>(FVector::DotProduct(Turned(Side * (I - 1)), Hit.Normal)));
			}
			Fan.Sides.Add(One);
		}
	}
	return Fan;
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
	FBSArmEase::FFan Fan = Feel(Origin, DesiredArmLocation);
	// L'axe est déjà sondé par Unreal : sa réponse fait foi
	Fan.FreeM = static_cast<float>(bHitSomething ? FVector::Dist(Origin, TraceHitLocation) : Full) / 100.f;
	const float Long = Ease.Step(Rules, static_cast<float>(Full) / 100.f, Fan, DeltaTime);
	return Long * 100.f >= static_cast<float>(Full) - 0.01f ? DesiredArmLocation : Origin + Way * (static_cast<double>(Long) * 100.0 / Full);
}
