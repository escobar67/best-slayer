#include "Hero/Common/BSHeroStepProbe.h"

#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Waves/BSWaveWorld.h"

float BSHeroStepProbe::Clip(const UWorld* World, const AActor* Hero, const FVector& FeetM, const FVector& Dir, float RoomM, float BodyRadiusM)
{
	constexpr double StepCm = 100.0;
	if (!World || RoomM <= 0.f)
	{
		return RoomM;
	}
	TArray<FBSStepHazard> Zones;
	for (const FBSWaveHazard& Found : BSWaveWorld::ListHazards(World))
	{
		FBSStepHazard Zone;
		Zone.Center = Found.Center / StepCm;
		Zone.Radius = Found.RadiusCm / StepCm;
		Zones.Add(Zone);
	}
	const auto Blocked = [World, Hero](const FVector& FromM, const FVector& ToM, double& OutPart)
	{
		TArray<FHitResult> Found;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSHeroStep), false, Hero);
		World->LineTraceMultiByObjectType(Found, FromM * StepCm, ToM * StepCm, FCollisionObjectQueryParams(ECC_WorldStatic), Params);
		bool bAny = false;
		OutPart = 1.0;
		for (const FHitResult& One : Found)
		{
			if (!One.bStartPenetrating)
			{
				bAny = true;
				OutPart = FMath::Min(OutPart, static_cast<double>(One.Time));
			}
		}
		return bAny;
	};
	return BSHeroStepRule::Clip(FeetM, Dir, RoomM, BodyRadiusM, Zones, Blocked);
}
