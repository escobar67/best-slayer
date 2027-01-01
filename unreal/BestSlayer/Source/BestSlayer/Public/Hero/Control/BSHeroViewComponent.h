#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Hero/Control/BSHeroAimRules.h"
#include "Hero/Control/BSHeroCameraRules.h"
#include "Hero/Control/BSHeroKitPort.h"
#include "BSHeroViewComponent.generated.h"

class APlayerController;
class UCameraComponent;
class ACharacter;
class USpringArmComponent;
struct FBSSevereEventInfo;

/**
 * Regard du joueur local (hero_camera.gd, hero_readability.gd, aim_assist_rules.gd), par-dessus la caméra du volant ou du
 * Fantassin : épaule qui rentre devant un mur, recul dans la foule, plan d'ultime de Sévère, retour en douceur après une
 * mort, visée sur le point désigné par le centre de l'écran et aide à la manette. Sans effet sur un allié ou un bot.
 *
 * Exemple (contrôleur, à chaque image) :
 *   View->AssistStick(YawDeg, PitchDeg, Stick, Dt);          // avant de tourner la caméra
 *   if (View->SolveAim(Yaw, Pitch)) { Rig->SetAim(Yaw, Pitch); }
 */
UCLASS(ClassGroup = (BestSlayer), meta = (BlueprintSpawnableComponent))
class BESTSLAYER_API UBSHeroViewComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSHeroViewComponent();

	/** Option « Aide à la visée » : collage du stick (l'aimant de mêlée est `bMeleeAimAssist` dans chaque kit). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Regard") bool bAimAssist = true;
	/** Recul de caméra au milieu des ennemis (option de lisibilité). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Regard") bool bCrowdPull = true;

	/**
	 * Visée (degrés) depuis la poitrine du héros vers ce que désigne le centre de l'écran : corrige la parallaxe de la
	 * caméra à l'épaule. L'aimant de mêlée reste celui des kits (`bMeleeAimAssist`), réservé à la frappe. Faux sans caméra.
	 */
	bool SolveAim(float& OutYawDeg, float& OutPitchDeg) const;
	/** Le jeu vient d'imposer le regard (cadrage d'un boss, téléportation) : il est pris tel quel, le retour d'après-mort s'arrête. */
	void NotePlacedLook();
	/** Rotation demandée au stick (degrés de cette image) : freinée sur une cible et collée à elle. Stick : 0 à 1. */
	void AssistStick(float& YawDeg, float& PitchDeg, float Stick, float Dt) const;
	/** Un boss lève les bras, l'image se relève (degrés) : le point visé reste où il est, le viseur descend dans l'image. */
	static void NoteAimDrop(const AActor& Hero, float Deg);
	/** Axe visé de cette image, au centre du viseur ; et place du viseur sous le centre (part de la demi-hauteur d'écran). */
	static FVector AimAxis(const APlayerController& Player);
	static float AimScreenDrop(const APlayerController* Player);

	/** Ennemis, boss et (en PvP) héros adverses vivants à moins de RangeCm du héros ; jamais ceux d'un autre côté du mur. */
	TArray<ACharacter*> FoeBodies(double RangeCm, bool bBosses, bool bRivals) const;

	/** Part de foule en cours (0 à 1) et décalage d'épaule (cm). */
	float GetCrowdWeight() const { return Crowd.Weight; }
	float GetShoulderCm() const { return ShoulderCm; }
	const FBSHeroCameraConfig& GetCameraConfig() const { return CameraConfig; }

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Contrôleur du joueur de cette machine ; nul pour un allié ou un bot. */
	class APlayerController* LocalPlayer() const;
	/** Objectif de cette image : position et axe, d'après le regard du moment. */
	bool Lens(FVector& OutAt, FVector& OutAxis) const;
	/** Ennemis et boss vivants ; bBosses faux : la foule seule. */
	TArray<FVector> Foes(double RangeCm, double HeightCm, bool bBosses, bool bRivals = false) const;
	void TickShoulder(float Dt, USpringArmComponent& Boom);
	void TickCrowd(float Dt, USpringArmComponent& Boom, APlayerController& Player);
	void TickRevival(float Dt, USpringArmComponent& Boom, APlayerController& Player);
	void TickCast(float Dt, USpringArmComponent& Boom);
	UFUNCTION() void HandleSevereCast(const FBSSevereEventInfo& CastEvent);

	FBSHeroKitPort Kit;
	FBSHeroAimConfig AimConfig;
	FBSHeroCameraConfig CameraConfig;
	FBSHeroCastConfig CastConfig;
	FBSHeroCastCamera CastShot;
	FBSHeroCrowdPull Crowd;
	TWeakObjectPtr<USpringArmComponent> Arm;
	TWeakObjectPtr<UCameraComponent> Eye;

	bool bLoaded = false;
	float ShoulderCm = 0.f;
	float AimDropDeg = 0.f;
	float CrowdTarget = 0.f;
	/** Tangage que l'aide de foule a ajouté au regard du joueur (degrés). */
	float PitchAddDeg = 0.f;
	int32 ScanFrame = 0;
	FVector ScanAt = FVector::ZeroVector;

	/** Réapparition : le regard d'avant la mort et la longueur du bras reviennent sans saut. */
	bool bWasDead = false;
	float KeptPitchDeg = 0.f;
	/** Tangage encore à rendre au joueur. */
	float PitchLeftDeg = 0.f;
	float ReturnS = 0.f;
	float LastArmCm = 0.f;
	float ArmCarryCm = 0.f;
};
