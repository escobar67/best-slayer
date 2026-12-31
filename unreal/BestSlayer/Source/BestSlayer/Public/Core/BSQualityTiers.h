#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"

/**
 * Ce que le jeu lui-même allège quand le joueur baisse la qualité (Data/niveaux_qualite.json) ; le moteur s'occupe du reste
 * avec les mêmes niveaux, 0 (basse) à 3 (très haute). Le niveau 3 vaut toujours 1 : l'image de référence. Logique pure.
 */
struct BESTSLAYER_API FBSQualityTiers
{
	static constexpr int32 Levels = 4;

	/** Part des distances de Data/foule_lointaine.json : plus petit, les ennemis s'allègent plus près. */
	float FoeReach[Levels] = {1.f, 1.f, 1.f, 1.f};
	/** Part des particules gardée pour les coups et l'ambiance ; dangers et ultimes ne sont jamais réduits (ABSVfxWorld::Begin, priorité 1). */
	float FxDensity[Levels] = {1.f, 1.f, 1.f, 1.f};

	void Load(const FBSFlatJson& Json);
	/** Valeur d'un niveau ; au-dessus de 3 (« cinématique »), celle de 3. */
	static float At(const float (&Values)[Levels], int32 Level);
};
