#pragma once

#include "Vfx/BSAaaTear.h"

/**
 * Faille de partie : la déchirure violette d'un événement de carte, sans dépendance au moteur. C'est la déchirure des portes
 * des vagues (BSAaaTear), plus large, sous un trait qui monte au ciel. Réglages : Data/vfx.json > match_rift (Cfg : couleur,
 * trait, rotation) et match_rift > tear (Rip : la déchirure).
 */
namespace BSAaaRift
{
	struct BESTSLAYER_API FTear
	{
		/** Pied au sol, et sens de la face vers le joueur (à plat, unitaire). */
		FVector Foot = FVector::ZeroVector;
		FVector Toward = FVector(1, 0, 0);
		float AgeS = 0.f;
		/** 1 : posée ; vers 0 : elle se referme. */
		float Fade = 1.f;
		float SizeK = 1.f;
		float EnergyRef = 4.f;
		/** Option photosensible. */
		bool bCalm = false;
		/** La déchirure est peinte par une vitre (Vfx/BSPortalPane) : ne dessiner que le trait vers le ciel. */
		bool bBeamOnly = false;
	};
	/** La même, décrite comme une porte des vagues. */
	BESTSLAYER_API BSAaaTear::FTear AsGate(const FBSVfxSheet& Cfg, const FBSVfxSheet& Rip, const FTear& Tear);
	/** Ouverture (0 à 1) : l'éclair tombe d'abord, puis les lèvres s'écartent et respirent ; Fade la referme. */
	BESTSLAYER_API float Opening(const FBSVfxSheet& Rip, float AgeS, float Fade);
	/** Hauteur finale de la déchirure (cm). */
	BESTSLAYER_API float HeightCm(const FBSVfxSheet& Rip, float SizeK);
	/** Cap suivant (degrés) : la face tourne sans à-coup vers le joueur, par le plus court chemin. */
	BESTSLAYER_API float Turn(const FBSVfxSheet& Cfg, float YawDeg, float WantedDeg, float Dt);
	BESTSLAYER_API void Draw(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FBSVfxSheet& Cfg, const FBSVfxSheet& Rip, const FTear& Tear, const FVector& Camera);
}
