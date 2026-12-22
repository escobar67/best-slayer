#pragma once

#include "CoreMinimal.h"
#include "Data/BSGameDataTypes.h"

class UCameraComponent;
class UWorld;

/**
 * Caméra du combat de boss, commune au Fantassin de la partie courte et aux quatre héros de la partie complète : recul et
 * champ de hero_camera.gd > update_boss_fight, plus le cadrage du boss entier (presentation.json > boss_close).
 * Vaut aussi pour l'entrée et la chute du boss.
 */
struct BESTSLAYER_API FBSBossCamera
{
	/** À chaque image, avant de placer le bras. FeetM : hauteur des pieds du héros (Z, cm). */
	void Update(const UWorld* World, const FVector& HeroLocation, float FeetZ, const UCameraComponent* Camera, float ControlPitchDeg,
		float VerticalFovDeg, const FBSCameraData& Data, float DeltaSeconds);

	/** Longueur du bras (cm), recul de boss compris. */
	float ArmLengthCm(const FBSCameraData& Data) const;
	/** Relevé de l'image (degrés). */
	float GetTiltDeg() const { return Tilt; }
	/** Part 0 à 1 du recul de boss (champ de vision). */
	float GetFightShare() const { return FightShare; }

private:
	float FightShare = 0.f;
	float CloseShare = 0.f;
	float Tilt = 0.f;
};
