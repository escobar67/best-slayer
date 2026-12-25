#pragma once

#include "CoreMinimal.h"

/**
 * Repère de la cible verrouillée : une pince de forge. Ses deux mors quittent le bord de l'image et serrent la cible ; l'un
 * est court, l'autre long et crochu, comme l'outil. Ils se desserrent quand la cible se cache. Forme pure, en px.
 */
struct BESTSLAYER_API FBSLockMark
{
	/** Un mors : bande de points par paires (dedans, dehors), à relier deux par deux. */
	struct FJaw
	{
		TArray<FVector2D> Inner;
		TArray<FVector2D> Outer;
	};

	/** R : rayon serré ; Open : 0 serré, 1 grand ouvert ; Rim : épaisseur ajoutée tout autour (contour sombre). */
	static FJaw Jaw(bool bLong, float R, float Open, float Rim);
	/** Rayon (px, base 1080p) pour une cible dont la moitié du corps fait HalfPx à l'écran. */
	static float Radius(float HalfPx);
	/** Ouverture selon l'âge de la prise (s) et sa fermeté (0 à 1) ; mouvements réduits : toujours en place. */
	static float Opening(float AgeS, float Grip, bool bCalm);
	static float Alpha(float AgeS, float Grip);
};
