#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroReflexEvents.h"

class AActor;

/** Les réflexes du héros porté par un acteur, quel que soit son kit. */
namespace BSHeroReflexLink
{
	/** Nul si l'acteur ne porte aucun des quatre héros. */
	BESTSLAYER_API const FBSHeroReflex* Of(const AActor& Hero);
	/** Appelle Hear à chaque annonce, tant que Owner vit. */
	BESTSLAYER_API void Listen(const AActor& Hero, UObject* Owner, TFunction<void(const FBSHeroReflexEvent&)> Hear);
}
