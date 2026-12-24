#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroStepRule.h"

class AActor;
class UWorld;

/** Pas imposé dans le vrai décor : BSHeroStepRule avec les murs, le sol et les zones dangereuses de la carte. */
namespace BSHeroStepProbe
{
	/** Room (m) entre le héros et sa cible, réduite : jamais dans un trou, à travers un mur ni dans une zone qui blesse. */
	BESTSLAYER_API float Clip(const UWorld* World, const AActor* Hero, const FVector& FeetM, const FVector& Dir, float RoomM, float BodyRadiusM);
}
