#pragma once

#include "CoreMinimal.h"
#include "Arena/BSArenaFadeRamp.h"

class UMaterialParameterCollection;
class UWorld;

/**
 * Le décor perd ses couleurs au fil de la partie, pour que les coups et les annonces ressortent. Seules les matières du
 * décor lisent cette valeur (decor_saturation.py) : héros, ennemis, effets et interface gardent leurs couleurs.
 */
class BESTSLAYER_API FBSArenaFade
{
public:
	/** Pose la saturation dans le monde, seulement quand elle change assez pour se voir. Lit la rampe au premier appel. */
	void Follow(UWorld& World, double Seconds);

private:
	FBSArenaFadeRamp Ramp;
	float Shown = -1.f;
	float Cap = 1.f;
	bool bRead = false;
	TWeakObjectPtr<UMaterialParameterCollection> Collection;
};
