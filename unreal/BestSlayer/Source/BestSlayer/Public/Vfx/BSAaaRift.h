#pragma once

#include "Vfx/BSVfxTypes.h"

/**
 * Faille de partie : la déchirure violette d'un événement de carte, sans dépendance au moteur. Même matière que la très
 * grande Faille des boss (fx_portal.gd > entonnoir, bord déchiré, filaments, air aspiré), à taille de héros.
 * Réglages : Data/vfx.json > match_rift.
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
	};
	/** Ouverture (0 à 1) : la fente monte d'abord, puis s'écarte et respire ; Fade la referme. */
	BESTSLAYER_API float Opening(const FBSVfxSheet& Cfg, float AgeS, float Fade);
	/** Hauteur finale de la déchirure (cm). */
	BESTSLAYER_API float HeightCm(const FBSVfxSheet& Cfg, float SizeK);
	/** Cap suivant (degrés) : la face tourne sans à-coup vers le joueur, par le plus court chemin. */
	BESTSLAYER_API float Turn(const FBSVfxSheet& Cfg, float YawDeg, float WantedDeg, float Dt);
	BESTSLAYER_API void Draw(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FBSVfxSheet& Cfg, const FTear& Tear, const FVector& Camera);
}
