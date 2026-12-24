// Boîtes pleines des modèles d'événement (autel, marchand, coffre, épave du convoi), sans moteur : testables hors Unreal.

#pragma once

#include "CoreMinimal.h"

/** Boîte qui arrête le héros autour d'un modèle (cm, repère du marqueur : avant +X, pieds à z 0). */
struct FBSMarkerBlock
{
	FVector Center = FVector::ZeroVector;
	FVector Extent = FVector::ZeroVector;
};

namespace BSMatchBlocks
{
	/** Modèle importé d'un repère d'événement. */
	enum class EModel : uint8
	{
		None,
		Altar,
		Merchant,
		Chest,
		Convoy,
	};

	/** Boîtes pleines du modèle ; vide pour None. Elles arrêtent les héros seuls (BSMatchMarker) : caméra, coups,
	 *  ennemis et navigation les ignorent, et l'interaction reste à portée (FBSMatchRun::PoiRadius, ChestRadius). */
	BESTSLAYER_API TArray<FBSMarkerBlock> Of(EModel Model);
}
