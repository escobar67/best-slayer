#pragma once

#include "CoreMinimal.h"

/**
 * Cadrage d'un boss géant (propre à Unreal, captures du 2026-12-21 et du 2026-12-22 : tête derrière la barre de vie, ou
 * seulement les jambes à l'écran). Géométrie pure : de combien relever l'image pour garder le sommet du boss sous la
 * barre de vie, sans jamais perdre le héros en bas. La visée (rotation de contrôle) ne change pas.
 */
struct BESTSLAYER_API FBSBossFraming
{
	/** Hauteur d'écran où placer le sommet du boss : 0 = centre, 1 = bord haut (la barre de vie est au-dessus de 0,7). */
	float TopScreen = 0.66f;
	/** Limite basse du héros à l'écran (0 = centre, 1 = bord bas), pour un point à HeroKeepM au-dessus de ses pieds. */
	float HeroScreen = 0.88f;
	float HeroKeepM = 0.6f;
	/** Relevé maximal (degrés). */
	float MaxTiltDeg = 24.f;

	/** Ce que voit la caméra : hauteurs au-dessus des pieds du héros et distances au sol depuis la caméra, en m. */
	struct FView
	{
		float CameraHeightM = 0.f;
		/** Tangage de la visée (degrés, négatif = vers le bas). */
		float PitchDeg = 0.f;
		float VerticalFovDeg = 70.f;
		float BossTopM = 0.f;
		float BossDistanceM = 0.f;
		float HeroDistanceM = 0.f;
	};

	/** Relevé de l'image (degrés, 0 à MaxTiltDeg) ; 0 si le sommet tient déjà dans le cadre. */
	float TiltDeg(const FView& View) const;
};
