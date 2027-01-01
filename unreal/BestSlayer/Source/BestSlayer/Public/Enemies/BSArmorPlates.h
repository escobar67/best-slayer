#pragma once

#include "CoreMinimal.h"

class FBSFlatJson;

/** Une plaque d'armure dans le monde : son milieu (cm) et le côté où elle regarde. */
struct BESTSLAYER_API FBSArmorPlate
{
	FVector At = FVector::ZeroVector;
	FVector Out = FVector(1.0, 0.0, 0.0);
};

/**
 * Où tiennent les plaques de la jauge de rupture sur un type d'ennemi (Data/plaques_armure.json) : quatre sur le torse,
 * quatre dans le dos, sur la surface du modèle. Portées par un os du buste, elles suivent chaque animation.
 */
struct BESTSLAYER_API FBSArmorPlates
{
	/** Plaques d'un côté du corps : autant que la jauge en compte. */
	static constexpr int32 PerSide = 4;

	FString Bone;
	/** Demi-largeur (cm, corps à l'échelle 1). */
	float SizeCm = 0.f;
	/** Au repos : cm du jeu, dans le repère du maillage importé (avant vers +Y). Torse, puis dos. */
	TArray<FBSArmorPlate> Rest;

	/** Faux, et aucune plaque, si le type n'en a pas. */
	bool Load(const FBSFlatJson& Json, const FString& TypeId);
};
