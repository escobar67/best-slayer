#pragma once

#include "CoreMinimal.h"
#include "Combat/BSHitGeometry.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"

/** Pas imposé (`hero_controller.json > aim.step`) : ce que le décor laisse de place entre le héros et sa cible. */
namespace BSHeroStepProbe
{
	/** Hauteur du torse, avance regardée pour le sol, et marche ou dénivelé que le héros franchit (m). */
	constexpr double Chest = 0.9;
	constexpr double FloorAhead = 0.6;
	constexpr double FloorSpan = 0.6;

	inline bool Blocked(const UWorld& World, const AActor* Hero, const FVector& FromM, const FVector& ToM, double& OutTime)
	{
		TArray<FHitResult> Found;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSHeroStep), false, Hero);
		World.LineTraceMultiByObjectType(Found, FromM * 100.0, ToM * 100.0, FCollisionObjectQueryParams(ECC_WorldStatic), Params);
		bool bAny = false;
		OutTime = 1.0;
		for (const FHitResult& One : Found)
		{
			if (!One.bStartPenetrating)
			{
				bAny = true;
				OutTime = FMath::Min(OutTime, static_cast<double>(One.Time));
			}
		}
		return bAny;
	}

	/** RoomM (m) réduite par un mur, à 0 si le sol manque devant : jamais dans un trou, jamais à travers un mur. */
	inline float Clip(const UWorld* World, const AActor* Hero, const FVector& FeetM, const FVector& Dir, float RoomM, float BodyRadiusM)
	{
		if (!World || RoomM <= 0.f)
		{
			return RoomM;
		}
		double Time = 1.0;
		double Free = RoomM;
		const FVector Torso = FeetM + FVector(0.0, 0.0, Chest);
		const double Reach = Free + BodyRadiusM;
		if (Blocked(*World, Hero, Torso, Torso + Dir * Reach, Time))
		{
			Free = FMath::Max(Reach * Time - BodyRadiusM, 0.0);
		}
		const FVector Ahead = FeetM + Dir * FMath::Min(Free, FloorAhead);
		const FVector Span(0.0, 0.0, FloorSpan);
		return Blocked(*World, Hero, Ahead + Span, Ahead - Span, Time) ? static_cast<float>(Free) : 0.f;
	}
}
