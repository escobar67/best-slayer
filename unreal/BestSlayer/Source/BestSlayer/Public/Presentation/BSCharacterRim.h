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
 * Lumière des personnages qui suit la caméra (Data/contour_personnages.json) : deux contours venus de derrière les corps, un
 * trois quarts côté joueur, et un second trois quarts pour les seuls corps sombres. Calcul pur ; ABSCharacterRim la pose dans le monde.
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

	/** Part du contour qui brille sur le métal : à 1, une armure devient du chrome. */
	float Gloss = 1.f;
	/** Lumière de face en plus pour les corps sombres : le fer noir se lit alors sans blanchir les os clairs. */
	float DarkLux = 0.f;
	/** Part de cette lumière qui brille sur le métal. */
	float DarkGloss = 1.f;
	TArray<FString> DarkTypes;

	static constexpr int32 LampCount = 4;
	/** Celle des corps sombres, sur le canal d'éclairage 2. */
	static constexpr int32 DarkLamp = 3;

	/** Réglages de l'arène MapId ; faux, et tout éteint, si elle n'y est pas. */
	bool Load(const FBSFlatJson& Json, const FString& MapId);
	bool IsOn() const { return Lux > 0.f || FrontLux > 0.f; }
	bool IsDark(const FString& TypeId) const { return DarkTypes.Contains(TypeId); }
	/** Types d'ennemis au corps sombre, communs à toutes les arènes. */
	static TArray<FString> ReadDark(const FBSFlatJson& Json);
	/** Lumière I (0 et 1 : contours ; 2 : trois quarts ; 3 : corps sombres) pour une caméra tournée de CameraYawDeg. */
	FBSRimLamp Lamp(int32 I, float CameraYawDeg) const;
	/** Part de la lumière I qui brille sur le métal (SetSpecularScale). */
	float ShineOf(int32 I) const { return I < 2 ? Gloss : I == DarkLamp ? DarkGloss : 1.f; }
	/** Lux reçus par une surface de normale Normal, sur un corps clair ou sombre. */
	float LuxOn(const FVector& Normal, float CameraYawDeg, bool bDark = false) const;
};
