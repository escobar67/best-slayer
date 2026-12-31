#pragma once

#include "Vfx/BSVfxTypes.h"

/**
 * Porte de l'Arène du parvis, sans moteur : l'air cassé comme une vitre dans l'anneau brisé, et derrière la ville de l'arène sous
 * l'orage. Aucun tourbillon. La pierre du décor ferme le fond de la Porte : la profondeur est donc une perspective dessinée à
 * plat dans l'ouverture, refaite pour chaque œil.
 */
namespace BSHubPortal
{
	struct BESTSLAYER_API FPortal
	{
		FVector Heart = FVector::ZeroVector;
		/** Travers et sens de la sortie (vers le parvis), unitaires. */
		FVector Side = FVector(0, 1, 0);
		FVector Out = FVector(1, 0, 0);
		/** Demi-axes de l'ouverture (cm). */
		float HalfWide = 350.f;
		float HalfTall = 300.f;
		float TimeS = 0.f;
		float EnergyRef = 4.f;
		FLinearColor Color = FLinearColor(0.2f, 0.62f, 0.72f);
		/** Option photosensible : ni éclair lointain, ni arc qui claque. */
		bool bCalm = false;
	};
	/** Point de l'autre côté (angle, rayon de 0 à 1, enfoncé de DepthCm), ramené dans le plan de l'ouverture sur la ligne de l'œil. */
	BESTSLAYER_API FVector Seen(const FPortal& Portal, float Angle, float Radius, float DepthCm, const FVector& Camera);
	BESTSLAYER_API void Draw(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FPortal& Portal, const FVector& Camera);
}
