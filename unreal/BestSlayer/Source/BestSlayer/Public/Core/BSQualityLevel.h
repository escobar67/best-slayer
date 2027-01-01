#pragma once

#include "Core/BSQualityTiers.h"

/** Niveaux de qualité en cours, lus dans les variables sg.* du moteur : le menu n'a rien à prévenir. */
namespace BSQualityLevel
{
	/** Data/niveaux_qualite.json, lu une fois. */
	BESTSLAYER_API const FBSQualityTiers& Tiers();
	/** Part de distance des ennemis allégés (sg.ViewDistanceQuality). */
	BESTSLAYER_API float FoeReach();
	/** Part des particules (sg.EffectsQuality). */
	BESTSLAYER_API float FxDensity();
}
