#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroReflexEvents.h"
#include "Combat/BSEnemyHit.h"
#include "Combat/BSFeedbackModels.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "Hero/Common/BSFlatJson.h"
#include "Hero/Common/BSHeroWorld.h"
#include "Hero/Demain9/BSDemain9CastCamera.h"
#include "Hero/Demain9/BSDemain9Kit.h"
#include "Math/RandomStream.h"
#include "BSDemain9KitComponent.generated.h"

class ACharacter;
class AController;
class USkeletalMeshComponent;

/** Événement du kit de Demain-9 (miroir Blueprint de EBSDemain9Event, même ordre). */
UENUM(BlueprintType)
enum class EBSDemain9EventKind : uint8
{
	SwingStart, SwingActive, SwingEnd, OrbReflected, AttackCancelled, DashStart, DashEnd, Jump, LungeStart, LungeEnd,
	ChargeStart, ChargeReady, ChargeFull, ChargeRelease, ChargeCancel, DiveStart, DiveBounce, DiveLand, DiveEnd,
	EchoScheduled, EchoFired, EchoesCleared, AnchorPlaced, AnchorCleared, Step, Return, MarkPlaced, MarkCleared, Impact, UltimateWindup, UltimateRelease, UltimateStrike,
	UltimateEcho, ZeroPoint, UltimateLand, UltimateCancel, UltimateReady, Cue
};
static_assert(static_cast<uint8>(EBSDemain9EventKind::Cue) == static_cast<uint8>(EBSDemain9Event::Cue),
	"EBSDemain9EventKind doit suivre l'ordre de EBSDemain9Event");

/** Repère de combo (miroir Blueprint de EBSDemain9Cue, même ordre). */
UENUM(BlueprintType)
enum class EBSDemain9CueKind : uint8
{
	None, TempoCut, HeelRefund, CounterTime, Paradox, ReverseElan, AnchoredDive, AnchoredDiveRefund, DashFollowUp,
	ChargeFollowUp, EchoMarksReset, ReserveRefill, EchoRipe
};
static_assert(static_cast<uint8>(EBSDemain9CueKind::EchoRipe) == static_cast<uint8>(EBSDemain9Cue::EchoRipe),
	"EBSDemain9CueKind doit suivre l'ordre de EBSDemain9Cue");

/** Couche d'un modificateur de stat (miroir Blueprint de EBSStatLayer, même ordre) : (base + Flat) × (1 + Add) × Mult. */
UENUM(BlueprintType)
enum class EBSDemain9StatLayer : uint8 { Flat, Add, Mult };
static_assert(static_cast<uint8>(EBSDemain9StatLayer::Mult) == static_cast<uint8>(EBSStatLayer::Mult),
	"EBSDemain9StatLayer doit suivre l'ordre de EBSStatLayer");

/** Événement du kit pour l'animation, les sons, les VFX et le HUD (positions en cm). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSDemain9EventInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") EBSDemain9EventKind Kind = EBSDemain9EventKind::SwingStart;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") EBSDemain9CueKind Cue = EBSDemain9CueKind::None;
	/** Coup du combo (0, 1, 2 = finisher) ; −1 hors combo. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") int32 Step = -1;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") bool bFinisher = false;
	/** Talon à retardement (clic, clic, pause, clic). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") bool bPause = false;
	/** Ruée de l'Élan (et non percée). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") bool bCharge = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") bool bDisc = false;
	/** Au moins un critique dans le groupe (Impact). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") bool bCrit = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") int32 ActiveIndex = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") int32 ActiveCount = 0;
	/** Durée en ticks de 60 Hz (écho posé, ancre, marque). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") int32 Ticks = 0;
	/** Cibles touchées (Impact, écho, retour), orbes renvoyées, ou 1 si la marque est consommée (MarkCleared). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") int32 Count = 0;
	/** Axe à plat (unitaire). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") FVector Direction = FVector::ForwardVector;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") FVector From = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") FVector To = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") float ReachCm = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") float HalfAngleDeg = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") float RadiusCm = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") float PitchDeg = 0.f;
	/** Part de charge de l'Élan relâché, 0..1 (ChargeRelease). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") float ChargeRatio = 0.f;
	/** Cible marquée ou frappée par l'appui de l'ultime. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") TObjectPtr<AActor> TargetActor = nullptr;
	/** Relie un écho posé (EchoScheduled) à sa frappe (EchoFired) : effacer le bon télégraphe. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") int32 EchoId = 0;
	/** Étiquette Godot de l'écho (talon_echo, elan_echo, elan_inverse, paradoxe). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") FName Tag;
	/** Son de l'événement (`heroes/demain_9.json > sfx`, `audio.json`) ; vide = aucun son propre. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") FName SoundEvent;

	/** Premier tick actif du coup : ActiveIndex compte à partir de 1. À tester pour ce qui part une fois par coup (traînée, son). */
	bool IsFirstActive() const { return ActiveIndex == 1; }
};

/** Coup de Demain-9 qui a porté (chiffres de dégâts, étincelles violettes de la Faille). Le son est porté par l'événement Impact. */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSDemain9HitInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") TObjectPtr<AActor> Target = nullptr;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") int32 FinalDamage = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") bool bCrit = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") bool bKilled = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") bool bArea = false;
	/** Étiquette Godot du coup (combo, finisher, dash_attack, elan, pique, aller, retour, retour_marque, appui, echo, paradoxe…). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") FName Tag;
	/** Type de dégâts (« physique » pour le combo, « faille » pour le kit) : code couleur. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") FName DamageType;
	/** Direction du coup à plat (de l'origine vers la cible). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") FVector Direction = FVector::ForwardVector;
	/** Coup renforcé par une esquive lue. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") bool bEmpowered = false;
	/** Numéro de la frappe (FBSKitHit::Blow) : le même pour tous les ennemis qu'elle touche. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") int32 Blow = 0;
	/** Point d'impact à la surface de la cible, à mi-hauteur du corps (cm). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") FVector ImpactPoint = FVector::ZeroVector;
	/** Corps de la cible au moment du coup : pieds, rayon et hauteur (cm). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") FVector TargetFeet = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") float TargetRadius = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Demain-9") float TargetHeight = 0.f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBSOnDemain9EventBP, const FBSDemain9EventInfo&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBSOnDemain9HitBP, const FBSDemain9HitInfo&, Hit);

class UBSDemain9KitComponent;

/** Seconde fonction de tick, en fin d'image : pose les corps figés par le hit-stop après le déplacement des capsules. */
USTRUCT()
struct FBSDemain9PresentationTick : public FTickFunction
{
	GENERATED_BODY()

	UBSDemain9KitComponent* Target = nullptr;

	virtual void ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread,
		const FGraphEventRef& MyCompletionGraphEvent) override;
	virtual FString DiagnosticMessage() override { return TEXT("UBSDemain9KitComponent::UpdateFrozen"); }
};

template <>
struct TStructOpsTypeTraits<FBSDemain9PresentationTick> : public TStructOpsTypeTraitsBase2<FBSDemain9PresentationTick>
{
	enum { WithCopy = false };
};

/**
 * Demain-9 dans Unreal : fait tourner FBSDemain9Kit (logique pure, testée dans le cloud) à 60 Hz fixes et lui sert de
 * monde (IBSHeroWorld) avec de vraies requêtes : recouvrements pour les cibles, rayons pour les murs et le sol, coups par
 * IBSHittable (BSKitHitPacket, critique tiré ici), interruption des préparations par ABSEnemyBase, renvoi des orbes.
 * À poser sur le personnage (ABSDemain9Character). Réglages : `heroes/demain_9.json`, `hero_controller.json`,
 * `feedback.json`, `loot_items.json`, `stats.json` (BSFlatJsonLoader).
 *
 * Entrées : PressAttack / SetAttackHeld (charge de l'Élan) / PressDash / PressJump / PressSkill / PressUltimate,
 * SetMoveInput, SetAimYaw, SetAimPitch. Présentation : OnDemain9EventBP (coups, ancre, échos, ultime…),
 * OnDemain9HitBP, OnHitFeedbackBP, OnHeroHurtBP, OnHeroDiedBP ; la caméra lit GetCameraFeedback.
 *
 * Contrat d'animation (clips à fournir par le fil animation, aucun branchement ici) : SwingStart (Step 0, 1, 2 ;
 * bPause = talon), LungeStart (percée / Élan), ChargeStart → ChargeRelease (pose de charge), DiveStart / DiveBounce /
 * DiveLand / DiveEnd (coupé), AnchorPlaced (saut aller), Return (retour), UltimateWindup / UltimateStrike / UltimateLand /
 * UltimateCancel, DashStart, Jump. AttackCancelled, ChargeCancel, DiveEnd arrivent aussi hors tick (coup reçu, réapparition).
 */
UCLASS(ClassGroup = (BestSlayer), meta = (BlueprintSpawnableComponent))
class BESTSLAYER_API UBSDemain9KitComponent : public UActorComponent, public IBSHeroWorld
{
	GENERATED_BODY()

public:
	UBSDemain9KitComponent();

	/** Étiquette des orbes ennemies : renvoyées d'un coup d'épée, ignorées par l'aide à la visée. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Demain-9")
	FName EnemyProjectileTag = TEXT("EnemyProjectile");

	/** Option « Aide à la visée » : les coups du combo s'aimantent vers l'ennemi proche de l'axe visé. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Demain-9")
	bool bMeleeAimAssist = true;

	/** Réglage joueur Options > Secousse de l'écran (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Demain-9")
	float ScreenShakeSetting = 1.f;

	/** Graine des tirages (critiques, choix au hasard) : parties déterministes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Demain-9")
	int32 RandomSeed = 9;

	/** Règle le personnage (gravité, freinage) pour que la vitesse imposée par le kit soit tenue. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Demain-9")
	bool bConfigureCharacterMovement = true;

	/** Le corps clignote pendant l'invulnérabilité après un coup reçu (`hero_tick.gd`). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Demain-9")
	bool bBlinkOnHurt = true;

	// --- Entrées ---
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Demain-9")
	void PressAttack() { bPendingAttack = true; }
	/** Place devant pour le pas imposé (m, négative sans cible), mesurée ici : l'invité l'envoie dans sa trame. */
	float AskStepRoom(bool bPressed) const { return bPressed || Kit.WantsSwingAim() ? StepRoomMeters(false) : -1.f; }
	/** Héros tenu par le réseau : la place vient de la trame de son joueur ; ce poste la réduit encore, il ne l'agrandit pas. */
	void GiveStepRoom(float RoomM) { bStepGiven = true; GivenStepRoom = RoomM; }
	void ForgetStepRoom() { bStepGiven = false; }
	/** Clic gardé enfoncé (charge de l'Élan) : à tenir à jour à chaque image. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Demain-9")
	void SetAttackHeld(bool bHeld) { bAttackHeldInput = bHeld; }
	/** Perd l'Élan en charge sans rien lancer. */
	void AbandonCharge() { Kit.AbandonCharge(); }
	/** Fin de partie : plus rien ne part, ni appui en attente, ni coup, ni ultime. */
	void StandDown()
	{
		bPendingAttack = bPendingDash = bPendingJump = bPendingSkill = bPendingUltimate = false;
		Kit.StandDown();
	}
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Demain-9")
	void PressDash() { bPendingDash = true; }
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Demain-9")
	void PressJump() { bPendingJump = true; }
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Demain-9")
	void PressSkill() { bPendingSkill = true; }
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Demain-9")
	void PressUltimate() { bPendingUltimate = true; }
	/** Direction voulue dans le monde (à plat, longueur ≤ 1), déjà relative à la caméra. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Demain-9")
	void SetMoveInput(FVector WorldDir) { MoveInput = WorldDir; }
	/** Lacet visé (degrés), celui de la caméra. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Demain-9")
	void SetAimYaw(float YawDeg) { AimYaw = YawDeg; }
	/** Tangage visé (degrés, positif = vers le haut) : les coups du combo s'inclinent vers le viseur. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Demain-9")
	void SetAimPitch(float PitchDeg) { AimPitch = PitchDeg; }

	/** Coup d'un ennemi (IBSHeroDamageable du personnage) ; renvoie les PV retirés. */
	float ReceiveEnemyHit(const FBSEnemyHitPacket& Packet);

	/** Réapparition : PV pleins, kit remis à zéro (la jauge d'ultime est gardée, comme Godot), gel et secousse effacés. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Demain-9")
	void ResetKit();
	/**
	 * Réapparition en partie (`hero_life.gd > respawn`) : ResetKit, vitesse nulle, HealthRatio des PV (1 = tous) et
	 * invulnérabilité pour ne pas être touché aussitôt. À appeler une fois le personnage posé à sa place.
	 */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Demain-9")
	void RespawnKit(float InvulnerabilitySeconds, float HealthRatio = 1.f);

	// --- Augments et objets, par source (nom de la carte ou de l'objet) ---
	/** Ajoute un modificateur de stat (`stats.json`) ; faux si la stat est inconnue. Appliqué tout de suite. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Demain-9")
	bool AddStatModifier(FName StatName, EBSDemain9StatLayer StatLayer, float Amount, FName FromSource);
	/** Ajoute un effet spécial (`echo_marks`, `zero_point`, `unique_anchor_burst`). */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Demain-9")
	void AddSpecialEffect(FName EffectName, FName FromSource);
	/** Retire les modificateurs et les effets spéciaux d'une source. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Demain-9")
	void RemoveAugmentSource(FName FromSource);

	// --- Lecture (animation, HUD) ---
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") bool IsConfigured() const { return bConfigured; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") bool IsAttacking() const { return Kit.IsAttacking(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") bool IsDashing() const { return Kit.IsDashing(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") bool IsLunging() const { return Kit.IsLunging(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") bool IsCharging() const { return Kit.IsCharging(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") bool IsDiving() const { return Kit.IsDiving(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") bool IsCasting() const { return Kit.IsCasting(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") bool IsInvulnerable() const { return Kit.IsInvulnerable(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") bool IsDead() const { return Kit.IsDead(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") bool IsStaggered() const { return Kit.GetBody().IsStaggered(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") float GetHealth() const { return Kit.GetBody().GetHealth(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") float GetMaxHealth() const { return Kit.GetBody().GetMaxHealth(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") int32 GetComboStep() const { return Kit.ComboStep(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") int32 GetNextComboStep() const { return Kit.NextStepPreview(); }
	/** Part de charge de l'Élan (0..1), −1 sous le seuil ou hors charge. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") float GetChargeRatio() const { return Kit.ChargeRatio(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") float GetDashCooldownRatio() const { return Kit.DashCooldownRatio(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") float GetSkillCooldownRatio() const { return Kit.SkillCooldownRatio(); }
	/** La compétence peut-elle repartir maintenant (rappel de l'ancre possible même en recharge) ? */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") bool HasSkillRecast() const { return Kit.HasRecast(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") float GetUltimateRatio() const { return Kit.GetGauge().Ratio(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") bool IsUltimateReady() const { return Kit.GetGauge().IsFull(); }
	/** Prochain coup renforcé par une esquive lue. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") bool IsEmpowered() const { return Kit.GetBody().IsEmpoweredUnspent(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") float GetHealReserveMax() const { return Kit.HealCapacityNow(); }
	/** Réserve de soin de Temps volé (PV). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") float GetHealReserve() const { return Kit.HealReserve(); }
	/** Ancre posée : point au sol (cm) et part du temps qui reste ; faux sans ancre. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") bool GetAnchor(FVector& OutPointCm, float& OutRatio) const;
	/** La cible porte-t-elle une marque de l'Aller-retour ? */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") bool IsMarked(const AActor* Target) const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") int32 GetHurtIframesLeft() const { return Kit.GetBody().HurtIframesLeft(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") bool IsHitstopFrozen() const;
	/** Décalage de caméra (X = droite cm, Y = haut cm, Z = roulis degrés) : secousse × réglage + kick directionnel. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") FVector GetCameraFeedback(FRotator CameraRotation) const;
	/** Supplément de champ de vision pendant le dash (degrés). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") float GetDashFovKick() const { return DashFov; }
	/**
	 * Plan d'ultime (`cast_camera.gd`) à ajouter à la caméra : champ de vision (degrés) et longueur du bras (cm). Tant
	 * qu'il est actif (renvoie vrai), le champ de vision doit suivre vite (Godot : lissage à 40/s), l'éjection est franche.
	 */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Demain-9") bool GetUltimateCamera(float& OutFovDeg, float& OutArmCm) const;

	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Demain-9") FBSOnDemain9EventBP OnDemain9EventBP;
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Demain-9") FBSOnDemain9HitBP OnDemain9HitBP;
	/** Ressenti d'un tick (gel, secousse, kick) : même structure que le Fantassin. */
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Demain-9") FBSOnHitFeedbackBP OnHitFeedbackBP;
	/** Appui gardé rendu, clic juste, Trempe, chaleur perdue : son et étincelles (BSHeroReflex.h). */
	FBSOnHeroReflex OnHeroReflex;
	/** Crans de chaleur de la Frappe au rebond (0 à HeatMax). */
	int32 GetReboundHeat() const { return Kit.GetBody().Reflex.GetHeat(); }
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Demain-9") FBSOnHeroHurtBP OnHeroHurtBP;
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Demain-9") FBSOnHeroDiedBP OnHeroDiedBP;

	/** Logique pure (tests, débogage). */
	const FBSDemain9Kit& GetKit() const { return Kit; }
	/** Logique modifiable, pour les objets (Items/) : à toucher hors du tick du kit seulement. */
	FBSDemain9Kit& MutableKit() { return Kit; }
	/** Remplace les réglages lus au lancement (tests, réglage en direct). */
	void ApplyConfig(const FBSDemain9Config& InConfig);
	/** Avance d'un tick de simulation (1/60 s) : public pour les tests. */
	void StepSimulation();

	/** Pose des corps figés (seconde fonction de tick, fin d'image). */
	void UpdateFrozen();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void RegisterComponentTickFunctions(bool bRegister) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// --- IBSHeroWorld (mètres, pieds) ---
	virtual FVector ClipPath(const FVector& From, const FVector& To) const override;
	virtual FVector FloorPoint(const FVector& P) const override;
	virtual void QueryDisc(const FVector& CenterFeet, float Radius, TArray<uint64>& Out) const override;
	virtual void QuerySweep(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const override;
	virtual void QueryWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, TArray<uint64>& Out) const override;
	virtual void QueryWedgePitched(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, float PitchDeg,
		float PivotHeight, TArray<uint64>& Out) const override;
	virtual void QueryBox(const FVector& OriginFeet, const FVector& Dir, float Length, float HalfWidth, TArray<uint64>& Out) const override;
	virtual bool TargetFeet(uint64 Id, FVector& OutFeet) const override;
	virtual bool TargetCenter(uint64 Id, FVector& OutCenter) const override;
	virtual bool IsAlive(uint64 Id) const override;
	virtual bool IsWindingUp(uint64 Id) const override;
	virtual bool InterruptWindup(uint64 Id) override;
	virtual FBSKitHitResult ApplyHit(uint64 Id, const FBSKitHit& Hit) override;
	virtual void Stun(uint64 Id, float Seconds) override;
	virtual void PullToward(uint64 Id, const FVector& Center, float Strength) override;
	virtual void QueryProjectiles(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const override;
	virtual void QueryProjectilesWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg,
		TArray<uint64>& Out) const override;
	virtual bool ReflectProjectile(uint64 Id, const FVector& Dir) override;
	virtual int32 BlockProjectilesInBox(const FVector& OriginFeet, const FVector& Dir, float Width, float HalfThickness) override;
	virtual FVector MoveHero(const FVector& Delta) override;
	virtual float RandomUnit() override;

private:
	/** Une cible candidate : pieds, rayon et hauteur (m). */
	struct FCandidate
	{
		uint64 Key = 0;
		FVector Feet = FVector::ZeroVector;
		float Radius = 0.f;
		float Height = 0.f;
		bool bProjectile = false;
	};

	/** Corps touchés depuis le dernier compte rendu, mesurés avant les dégâts. */
	TMap<uint64, FCandidate> StruckShapes;

	/** Réglages de présentation lus à côté du kit (caméra, gel, rotation). */
	struct FPresentation
	{
		int32 HitstopBudgetMs = 160;
		float ShakeMaxOffset = 0.35f;
		float ShakeMaxRollDeg = 2.f;
		float ShakeDecayPerS = 2.5f;
		float KickInS = 0.03f;
		float KickOutS = 0.12f;
		float DashFovKickDeg = 0.f;
		float DashFovLerpK = 10.f;
		float TurnSpeed = 14.f;
		float HitstopReturnS = 0.f;
		float HitstopReturnMaxM = 0.f;
		float FreezeShakeM = 0.f;
		float FreezeShakeHz = 0.f;
		FBSImpactTuning Impact;
	};

	/** Couvert contre les zones (`enemies.json > ai > area_cover`, `area_cover.gd`), hauteurs et distance en mètres. */
	struct FAreaCover
	{
		bool bEnabled = true;
		float OriginLift = 0.6f;
		float TargetLift = 0.9f;
		float BossTargetLift = 2.f;
		float MinDistance = 0.5f;
		TArray<FString> ExemptTags;
	};

	/** Corps figé par le gel d'image, puis rendu en douceur à sa place (même rendu que le Fantassin). */
	struct FFrozenMesh
	{
		TWeakObjectPtr<USkeletalMeshComponent> Mesh;
		FVector FrozenWorld = FVector::ZeroVector;
		FQuat FrozenRotation = FQuat::Identity;
		FVector RelativeLocation = FVector::ZeroVector;
		FRotator RelativeRotation = FRotator::ZeroRotator;
		FVector ShakeDir = FVector::ZeroVector;
		bool bShake = false;
		bool bReleased = false;
		double FrozenAt = 0.0;
		FVector GapAtRelease = FVector::ZeroVector;
		double ReleasedAt = 0.0;
	};

	/** Cibles (ou orbes) dans la sphère CenterMeters + RadiusMeters (+ 2 m de marge), triées par distance puis clé. */
	void Gather(const FVector& CenterMeters, float RadiusMeters, bool bProjectiles, TArray<FCandidate>& OutCandidates) const;
	template <typename TTest>
	void Collect(const FVector& Ref, float RadiusMeters, bool bProjectiles, TTest Test, TArray<uint64>& Out) const;
	AActor* FindActor(uint64 Key) const;
	/** Pieds, rayon et hauteur (m) d'une cible : sa capsule, sinon ses bornes de collision. */
	static void ShapeOf(const AActor& Target, FCandidate& Out);
	/** Suites d'un lot d'événements (rotation d'un coup, caméra d'ultime), puis diffusion Blueprint. */
	void PublishEvents(const TArray<FBSDemain9EventData>& List);
	FVector FeetMeters() const;
	float AssistedAimYaw() const;
	/** Place libre pour le pas d'attaque (m), murs, vide et zones compris ; négative = pas de cible. bGiven : celle de la trame, si le réseau tient ce héros. */
	float StepRoomMeters(bool bGiven) const;
	bool bStepGiven = false;
	float GivenStepRoom = -1.f;
	FBSDemain9EventInfo ToInfo(const FBSDemain9EventData& E) const;
	FName SoundFor(const FBSDemain9EventData& E) const;
	void PlayFeedback(const FBSDemain9Feedback& Fb);
	void StartHitstop(int32 Ms, const TArray<uint64>& Targets);
	void FreezeActor(AActor* Actor, bool bShakeTarget, const FVector& ShakeDir);
	/** Rend tous les corps figés à leur place (réapparition, fin de partie). */
	void ReleaseFrozen();
	void UpdateFacing(float DeltaTime);
	/** Une zone ne traverse pas le décor : vrai si un mur coupe la ligne du centre du coup au buste de la cible. */
	bool IsBehindCover(const AActor& Target, const FVector& TargetFeetMeters, const FBSKitHit& Hit) const;
	/** Le kit passe après le contrôleur du joueur : les entrées de l'image servent dans la même image. */
	void FollowController();
	void UpdateBlink();
	FVector2D KickScreenDir(const FVector& WorldDir) const;
	double NowSeconds() const;
	bool LoadData(FBSDemain9Config& OutConfig, TArray<FString>& OutErrors);

	FBSDemain9Kit Kit;
	FBSDemain9Config KitConfig;
	/** Effets spéciaux portés : (effet, source). */
	TArray<TPair<FString, FName>> SpecialSources;
	FPresentation Presentation;
	FAreaCover AreaCover;
	TWeakObjectPtr<AController> FollowedController;
	/** Change à chaque réapparition : un lot d'événements en cours de diffusion s'arrête là. */
	int32 ResetCount = 0;
	/** `heroes/demain_9.json > sfx` : clé du jeu → événement sonore (`audio.json`). */
	TMap<FString, FName> Sfx;
	float CritDamage = 2.f;
	float ChainFree = 4.f;
	float ChainSoftCap = 3.f;

	FBSHitstopModel Hitstop;
	FBSShakeModel Shake;
	FBSCameraKickModel Kick;
	FBSDemain9CastCamera CastCamera;
	mutable float LastCameraYaw = 0.f;
	mutable bool bHasCameraYaw = false;
	TArray<FFrozenMesh> Frozen;
	FBSDemain9PresentationTick PresentationTick;

	/** Clé opaque (GetUniqueID) → acteur, remplie par les requêtes. */
	mutable TMap<uint64, TWeakObjectPtr<AActor>> KnownTargets;
	/** Préparations ennemies coupées par le recul d'un coup ce tick (gain « interrupt » après le tick). */
	int32 KnockInterrupts = 0;

	FRandomStream CritStream;
	FRandomStream KitStream;
	TWeakObjectPtr<ACharacter> Character;
	bool bConfigured = false;
	bool bSnapFacing = false;
	/** Direction de l'action qui vient de partir : le corps s'y tourne d'un coup, puis reprend sa rotation lissée. */
	FVector SnapDirection = FVector::ForwardVector;
	bool bDeathAnnounced = false;
	bool bBlinkHidden = false;
	float DashFov = 0.f;
	double Accumulator = 0.0;
	FVector SubTickOffset = FVector::ZeroVector;
	/** Plusieurs ticks dans une image : CharacterMovement reçoit leur vitesse moyenne, le kit garde la dernière. */
	FVector FrameVelocitySum = FVector::ZeroVector;
	int32 FrameTicks = 0;
	FVector SentVelocity = FVector::ZeroVector;
	FVector KitVelocity = FVector::ZeroVector;
	bool bSentAverage = false;

	bool bPendingAttack = false;
	bool bAttackHeldInput = false;
	bool bPendingDash = false;
	bool bPendingJump = false;
	bool bPendingSkill = false;
	bool bPendingUltimate = false;
	FVector MoveInput = FVector::ZeroVector;
	float AimYaw = 0.f;
	float AimPitch = 0.f;
};
