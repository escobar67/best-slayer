#pragma once

#include "CoreMinimal.h"
#include "Data/BSGameDataTypes.h"
#include "Hero/BSHeroCharacter.h"
#include "BSPlayableHero.generated.h"

class UBSModelPresenter;
class UCameraComponent;
class USpringArmComponent;

/**
 * Le Fantassin jouable : modèle animé, caméra à l'épaule (hero_controller.json > camera : distance, hauteur du pivot,
 * tangage de départ, décalage d'épaule, sonde anti-mur), ressenti des coups sur la caméra (secousse, kick, roulis)
 * et champ de vision du dash. Les commandes arrivent par ABSPlayerController.
 */
UCLASS()
class BESTSLAYER_API ABSPlayableHero : public ABSHeroCharacter
{
	GENERATED_BODY()

public:
	ABSPlayableHero();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Caméra")
	TObjectPtr<USpringArmComponent> CameraArm;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Caméra")
	TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Présentation")
	TObjectPtr<UBSModelPresenter> Model;

	/** Tangage de départ de la caméra (degrés, négatif = vers le bas), lu dans hero_controller.json. */
	float GetStartPitchDeg() const { return StartPitchDeg; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	/** Recul du combat de boss : part 0 à 1, lissée (hero_camera.gd > update_boss_fight). */
	void UpdateBossFight(float DeltaSeconds);

	/** Caméra collée au héros par un mur : il n'est plus dessiné pour son joueur (presentation.json > hero_hide_distance_m). */
	void UpdateNearCamera(float HideDistanceM);
	bool bHiddenNearCamera = false;

	float StartPitchDeg = -10.f;
	float BossFightShare = 0.f;
	/** Cadrage rapproché : part 0 à 1, lissée (presentation.json > boss_close). */
	float BossCloseShare = 0.f;
	FBSCameraData CameraData;
};
