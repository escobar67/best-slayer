#pragma once

#include "CoreMinimal.h"

class FBSFlatJson;

/** Rampe de saturation du décor sur la durée d'une partie (arena_grade.json > decor_desaturation). Pur, sans moteur. */
class BESTSLAYER_API FBSArenaFadeRamp
{
public:
	/** Lit la rampe ; sans elle, le décor garde ses couleurs. */
	void Load(const FBSFlatJson& Grade);
	/** Saturation à Seconds de partie : 1 = couleur d'origine. */
	float SaturationAt(double Seconds) const;

private:
	float StartSat = 1.f;
	float EndSat = 1.f;
	float FadeS = 0.f;
};
