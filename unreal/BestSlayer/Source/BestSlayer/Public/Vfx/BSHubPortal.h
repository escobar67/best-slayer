#pragma once

#include "Vfx/BSVfxTypes.h"

/**
 * Porte de l'Arène du parvis, sans moteur : un tourbillon qui s'enfonce derrière l'anneau brisé. La pierre du décor ferme le
 * fond de la Porte : la profondeur est donc une perspective dessinée à plat dans l'ouverture, refaite pour chaque œil.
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
	};
	/** Point du tourbillon (angle, rayon de 0 à 1, enfoncé de DepthCm), ramené dans le plan de l'ouverture sur la ligne de l'œil. */
	BESTSLAYER_API FVector Seen(const FPortal& Portal, float Angle, float Radius, float DepthCm, const FVector& Camera);
	BESTSLAYER_API void Draw(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FPortal& Portal, const FVector& Camera);
}
