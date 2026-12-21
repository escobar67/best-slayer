#pragma once

#include "CoreMinimal.h"
#include "Combat/BSCombatConfig.h"
#include "Combat/BSFeedbackModels.h"
#include "Combat/BSHeroCombat.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "Math/RandomStream.h"
#include "BSHeroCombatComponent.generated.h"

class ACharacter;
class USkeletalMeshComponent;
struct FBSHitPacket;

DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnCombatEvent, const FBSCombatEventData& /*Event*/);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FBSOnHeroHitLanded, AActor* /*Target*/, const FBSHitPacket& /*Packet*/, int32 /*FinalDamage*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnHitFeedback, const FBSHitFeedback& /*Feedback*/);

/**
 * Combat du héros dans Unreal : fait tourner FBSHeroCombat à 60 Hz fixes, cherche les cibles à chaque tick actif,
 * applique les coups (IBSHittable), le gel d'image (hit-stop) et prépare secousse et kick de caméra.
 * À poser sur le personnage du héros (ACharacter). Les réglages viennent des JSON (FBSCombatDataLoader).
 *
 * Entrées : PressAttack / PressDash / PressJump (gardés jusqu'au prochain tick), SetMoveInput, SetAimYaw.
 * Animation, VFX et sons s'abonnent à OnCombatEvent (départ de coup, tick actif, dash, percée, plongée…).
 * La caméra lit GetCameraFeedback (secousse + kick, en cm et degrés) : elle n'est jamais figée par le hit-stop.
 */
UCLASS(ClassGroup = (BestSlayer), meta = (BlueprintSpawnableComponent))
class BESTSLAYER_API UBSHeroCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSHeroCombatComponent();

	/** Fiche du héros (`assets/data/heroes/<id>.json`). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Combat")
	FName HeroId = TEXT("fantassin");

	/** Canal de la requête de recouvrement qui ramasse les cibles candidates. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Combat")
	TEnumAsByte<ECollisionChannel> TargetChannel = ECC_Pawn;

	/** Étiquette des acteurs frappables sans IBSHittable (repli). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Combat")
	FName EnemyTag = TEXT("Enemy");

	/** Option « Aide à la visée » : la frappe s'aimante vers l'ennemi proche de l'axe visé. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Combat")
	bool bMeleeAimAssist = true;

	/** Réglage joueur Options > Secousse de l'écran (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Combat")
	float ScreenShakeSetting = 1.f;

	/** Graine du tirage des critiques (déterminisme des parties). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Combat")
	int32 CritSeed = 1;

	/** Règle le personnage (gravité, freinage) pour que la vitesse imposée par le combat soit tenue. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Combat")
	bool bConfigureCharacterMovement = true;

	// --- Entrées ---
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Combat")
	void PressAttack() { bPendingAttack = true; }
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Combat")
	void PressDash() { bPendingDash = true; }
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Combat")
	void PressJump() { bPendingJump = true; }
	/** Direction voulue dans le monde (à plat, longueur ≤ 1), déjà relative à la caméra. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Combat")
	void SetMoveInput(FVector WorldDir) { MoveInput = WorldDir; }
	/** Lacet visé (degrés), celui de la caméra. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Combat")
	void SetAimYaw(float YawDeg) { AimYaw = YawDeg; }

	// --- Lecture (animation, HUD) ---
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	bool IsAttacking() const { return Combat.IsAttacking(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	bool IsDashing() const { return Combat.IsDashing(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	bool IsLunging() const { return Combat.IsLunging(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	bool IsPlunging() const { return Combat.IsPlunging(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	bool IsInvulnerable() const { return Combat.IsInvulnerable(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	int32 GetComboStep() const { return Combat.ComboStep(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	int32 GetNextComboStep() const { return Combat.NextStepPreview(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	float GetDashCooldownRatio() const { return Combat.DashCooldownRatio(); }
	/** Vrai pendant le gel d'image : l'animation du héros est arrêtée. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	bool IsHitstopFrozen() const;
	/** Faux si un JSON manquait (voir le journal LogBestSlayer). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	bool IsConfigured() const { return bConfigured; }

	/**
	 * Décalage de caméra du ressenti des coups pour une caméra orientée CameraRotation :
	 * X = à droite (cm), Y = en haut (cm), Z = roulis (degrés). Secousse × réglage joueur + kick directionnel.
	 */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	FVector GetCameraFeedback(FRotator CameraRotation) const;

	/** Supplément de champ de vision pendant le dash (degrés, `feedback.json > dash_fov_kick`). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	float GetDashFovKick() const { return Combat.IsDashing() ? Config.DashFovKickDeg : 0.f; }

	FBSOnCombatEvent OnCombatEvent;
	FBSOnHeroHitLanded OnHitLanded;
	FBSOnHitFeedback OnHitFeedback;

	/** Logique de combat (tests, débogage). */
	const FBSHeroCombat& GetCombat() const { return Combat; }

	/** Remplace les réglages lus au lancement (tests, réglage en direct). */
	void ApplyConfig(const FBSCombatConfig& InConfig);

	/** Avance d'un tick de simulation (1/60 s) : public pour les tests. */
	void StepSimulation();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Une cible candidate : centre des pieds, rayon et hauteur (m). */
	struct FCandidate
	{
		TWeakObjectPtr<AActor> Actor;
		FVector Feet = FVector::ZeroVector;
		float Radius = 0.f;
		float Height = 0.f;
	};

	/** Corps figé par le gel d'image, puis rendu en douceur à sa place. */
	struct FFrozenMesh
	{
		TWeakObjectPtr<USkeletalMeshComponent> Mesh;
		FVector FrozenWorld = FVector::ZeroVector;
		FVector RelativeLocation = FVector::ZeroVector;
		FVector ShakeDir = FVector::ZeroVector;
		bool bShake = false;
		bool bReleased = false;
		FVector GapAtRelease = FVector::ZeroVector;
		double ReleasedAt = 0.0;
	};

	FVector FeetMeters() const;
	TArray<FCandidate> GatherCandidates(const FVector& CenterMeters, float RadiusMeters) const;
	float AssistedAimYaw() const;
	void ProcessEvent(const FBSCombatEventData& Event);
	int32 ApplyHit(const FCandidate& Target, const FBSHitSpec& Spec, const FVector& FromMeters, bool& bOutCrit);
	void Feedback(EBSHitSource Source, int32 Count, bool bAnyCrit, const TArray<AActor*>& HitActors);
	void FreezeActor(AActor* Actor, bool bShake, const FVector& ShakeDir);
	void UpdateFrozen();
	void UpdateFacing(float DeltaTime);
	double NowSeconds() const;

	FBSCombatConfig Config;
	FBSHeroCombat Combat;
	FBSHitstopModel Hitstop;
	FBSShakeModel Shake;
	FBSCameraKickModel Kick;
	FVector KickWorldDir = FVector::ZeroVector;
	FRandomStream CritStream;
	TArray<FFrozenMesh> Frozen;

	TWeakObjectPtr<ACharacter> Character;
	bool bConfigured = false;
	double Accumulator = 0.0;

	bool bPendingAttack = false;
	bool bPendingDash = false;
	bool bPendingJump = false;
	FVector MoveInput = FVector::ZeroVector;
	float AimYaw = 0.f;
};
