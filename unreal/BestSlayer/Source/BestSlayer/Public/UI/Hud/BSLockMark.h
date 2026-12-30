#pragma once

#include "CoreMinimal.h"

/** Place de la pince à l'écran, en base 1080 ; bOn faux : aucune. */
struct FBSLockSpot
{
	bool bOn = false;
	float X = 0.f;
	float Y = 0.f;
	float R = 0.f;
};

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
	/** Contour sombre (px, base 1080p) et son opacité : l'ivoire se lit aussi sur la neige. */
	static constexpr float RimPx = 2.5f;
	static constexpr float RimAlpha = 0.9f;
	/** Course (px, base 1080p) d'un mors au rythme : petite cible ou non, il en reste 12 à l'œil, bascule comprise. */
	static constexpr float BeatPx = 14.f;
	/** Ouverture ajoutée par le rythme de l'arme ; R : rayon serré ; Gap : 1 avant l'impact, 0 trop tard ; Slip : la chaleur vient d'être perdue. */
	static float BeatOpening(float R, float Shown, float Gap, float Slip, bool bCalm);
	/** Demi-largeur et demi-hauteur que la pince peut couvrir, contour compris, quelle que soit son ouverture. */
	static FVector2D Reach(float R);
};
