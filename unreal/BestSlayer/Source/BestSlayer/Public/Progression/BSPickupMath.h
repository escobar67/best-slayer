#pragma once

#include "CoreMinimal.h"

/**
 * Déplacement et regroupement du butin au sol (gemmes d'XP, or, matériaux), portés de `xp_gem.gd` et `loot_pickup.gd`.
 * Logique pure, en centimètres Unreal ; les réglages en mètres viennent de `progression.json` et `currencies.json`.
 */

/** Attraction vers un héros. */
struct BESTSLAYER_API FBSMagnet
{
	float AccelCm = 4500.f;
	float MaxSpeedCm = 3200.f;
	float CollectCm = 60.f;
	/** Une fois attiré, l'objet ne lâche plus. */
	bool bPulled = false;
	float Speed = 0.f;

	/** Avance d'un pas ; vrai quand l'objet est ramassé. RadiusCm : rayon de ramassage du héros. */
	bool Step(FVector& Position, const FVector& Target, float RadiusCm, float Dt);
};

/** Un héros vu par le butin. */
struct BESTSLAYER_API FBSPickupHero
{
	FVector At = FVector::ZeroVector;
	bool bAlive = true;
};

/** Un lot déjà au sol, candidat au regroupement. */
struct BESTSLAYER_API FBSGroundLot
{
	FVector At = FVector::ZeroVector;
	/** Même ressource, même joueur, pas encore attiré. */
	bool bCompatible = false;
};

namespace BSPickupMath
{
	/** Héros visé : le vivant le plus proche au sol ; sans vivant, le plus proche. −1 sans héros. */
	BESTSLAYER_API int32 NearestHero(const FVector& From, const TArray<FBSPickupHero>& Heroes);
	/** Lot qui absorbe un nouveau gain : le compatible le plus proche à portée ; sol saturé : à toute distance. −1 sinon. */
	BESTSLAYER_API int32 MergeTarget(const FVector& Origin, const TArray<FBSGroundLot>& Lots, float RadiusCm, int32 MaxOnGround);
	/** Place d'un lot autour de la victime : angle d'or, décalé par la position (deux morts voisines ne se superposent pas). */
	BESTSLAYER_API FVector Scatter(const FVector& Origin, int32 Index, float RadiusCm);
}
