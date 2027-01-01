#pragma once

#include "CoreMinimal.h"
#include "Data/BSGameDataTypes.h"
#include "Presentation/BSBossFraming.h"
#include "UObject/WeakObjectPtr.h"

class ABSBossBase;
class ACharacter;
class UCameraComponent;
class USpringArmComponent;

/**
 * Caméra du combat de boss, commune au Fantassin de la partie courte et aux quatre héros de la partie complète : recul et
 * champ de hero_camera.gd > update_boss_fight, plus le cadrage du boss entier (presentation.json > boss_close, G12, V14).
 * Présentation locale : chaque joueur a la sienne, la partie n'en sait rien.
 */
struct BESTSLAYER_API FBSBossCamera
{
	/** À chaque image, avant de placer le bras ; donne aussi au bras du héros son pas de côté. VerticalFovDeg : champ vertical avant ce cadrage. */
	void Update(const ACharacter& Hero, USpringArmComponent& Boom, float VerticalFovDeg, const FBSCameraData& Data, float DeltaSeconds);

	/** Longueur du bras (cm), recul de boss compris. */
	float ArmLengthCm(const FBSCameraData& Data) const;
	/** Descente de l'objectif (cm), à poser en négatif dans SocketOffset.Z du bras. */
	float DropCm() const { return (Lens.Drop.Value - CloseRiseM) * 100.f; }
	/** Relevé de l'image (degrés). */
	float GetTiltDeg() const { return Lens.Tilt.Value - CloseTiltDeg; }
	/** Part de ce relevé que la visée ne suit pas (degrés) : voir UBSHeroViewComponent::NoteAimDrop. */
	float GetAimDropDeg() const { return FMath::Max(Lens.AimDropDeg() - CloseTiltDeg, 0.f); }
	/** Champ vertical en plus (degrés) : celui du combat de boss et celui du cadrage. */
	float FovAddDeg(const FBSCameraData& Data) const { return Data.BossFightFovAddDeg * FightShare + Lens.Fov.Value - CloseFovDeg; }

private:
	/** Boss à cadrer : le plus proche debout et déjà entré ; il le reste tant qu'un autre n'est pas nettement plus près. */
	const ABSBossBase* Choose(const ACharacter& Hero, double RangeCm);

	float FightShare = 0.f;
	/** Exécution d'un boss, à cet instant : part du bras (0 à 1) ramenée à CloseArmM, montée de l'objectif (m), champ resserré et image rabaissée (degrés) à cet instant. */
	float CloseShare = 0.f;
	float CloseArmM = 0.f;
	float CloseRiseM = 0.f;
	float CloseFovDeg = 0.f;
	float CloseTiltDeg = 0.f;
	/** Temps écoulé depuis que le boss cadré est à terre. */
	float FallenS = 0.f;
	FBSBossLens Lens;
	TWeakObjectPtr<const ABSBossBase> Kept;
};
