#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroReflex.h"

/** Annonce commune aux composants des quatre héros (OnHeroReflex) : son, étincelles, retour de l'appui gardé. */
DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnHeroReflex, const FBSHeroReflexEvent&);
