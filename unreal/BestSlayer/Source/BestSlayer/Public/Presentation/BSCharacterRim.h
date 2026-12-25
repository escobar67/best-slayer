#pragma once

#include "CoreMinimal.h"

class FBSFlatJson;

/** Une lumière de personnage pour une orientation de caméra : sens où elle va, et force. */
struct BESTSLAYER_API FBSRimLamp
{
	float YawDeg = 0.f;
	float PitchDeg = 0.f;
	float Lux = 0.f;
	FString Color;

	/** Sens où va la lumière. */
	FVector Way() const;
};

/**
 * Lumière des personnages qui suit la caméra (Data/contour_personnages.json) : deux contours venus de derrière les corps et un
 * trois quarts côté joueur. Calcul pur ; ABSCharacterRim la pose dans le monde.
 */
struct BESTSLAYER_API FBSCharacterRim
{
	float Lux = 0.f;
	/** Part du contour de l'autre côté. */
	float Second = 0.f;
	float SideDeg = 42.f;
	float PitchDeg = 34.f;
	FString Color = TEXT("#FFFFFF");
	float FrontLux = 0.f;
	float FrontSideDeg = 38.f;
	float FrontPitchDeg = 30.f;
	FString FrontColor = TEXT("#FFFFFF");

	static constexpr int32 LampCount = 3;

	/** Réglages de l'arène MapId ; faux, et tout éteint, si elle n'y est pas. */
	bool Load(const FBSFlatJson& Json, const FString& MapId);
	bool IsOn() const { return Lux > 0.f || FrontLux > 0.f; }
	/** Lumière I (0 et 1 : contours ; 2 : trois quarts) pour une caméra tournée de CameraYawDeg. */
	FBSRimLamp Lamp(int32 I, float CameraYawDeg) const;
	/** Lux reçus par une surface de normale Normal. */
	float LuxOn(const FVector& Normal, float CameraYawDeg) const;
};
