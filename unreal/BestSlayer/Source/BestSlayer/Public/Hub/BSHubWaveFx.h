#pragma once

#include "CoreMinimal.h"

class FBSVfxSim;
struct FBSVfxConfig;

/**
 * L'onde d'entraînement du mannequin (Brèche) : rouge du corps à corps, comme les frappes physiques des ennemis.
 * Pendant l'élan, des éclats se plantent sur la limite exacte de portée ; à l'impact, la poussière file du mannequin vers eux.
 */
namespace BSHubWaveFx
{
	BESTSLAYER_API void Omen(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, float Seconds, int32 Id);
	/** bBlocked : la garde l'a prise, l'éclat est bref ; sinon l'onde passe jusqu'au bout. */
	BESTSLAYER_API void Strike(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, bool bBlocked);
}
