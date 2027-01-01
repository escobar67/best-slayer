#pragma once

#include "CoreMinimal.h"
#include "Combat/BSFrameMotion.h"
#include "Hero/Common/BSHeroReflexEvents.h"
#include "Combat/BSCombatConfig.h"
#include "Combat/BSFeedbackModels.h"
#include "Combat/BSEnemyHit.h"
#include "Combat/BSFantassinKit.h"
#include "Combat/BSHeroCombat.h"
#include "Combat/BSHittable.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "Math/RandomStream.h"
#include "BSHeroCombatComponent.generated.h"

class ACharacter;
class USkeletalMeshComponent;
class UBSHeroCombatComponent;


DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnCombatEvent, const FBSCombatEventData& /*Event*/);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FBSOnHeroHitLanded, AActor* /*Target*/, const FBSHitPacket& /*Packet*/, int32 /*FinalDamage*/);
/** Lame boomerang, Emprise, ultime (positions en m, comme FBSCombatEventData). */
DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnFantassinEvent, const FBSFantassinEventData& /*Event*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnHitFeedback, const FBSHitFeedback& /*Feedback*/);

/** Événement du combat (miroir Blueprint de EBSCombatEvent, même ordre). */
UENUM(BlueprintType)
enum class EBSCombatEventKind : uint8
{
	SwingStart, SwingActive, SwingEnd, DashStart, DashEnd, LungeStart, LungeSweep, LungeEnd,
	PlungeStart, PlungeDive, PlungeLand, Jump, FollowUpOpened, AttackCancelled,
	ChargeStart, ChargeReady, ChargeFull, ChargeCancel, RisingSlash, DashCatch, ReturnCutReady, ReturnCutSpent
};
static_assert(static_cast<uint8>(EBSCombatEventKind::ReturnCutSpent) == static_cast<uint8>(EBSCombatEvent::ReturnCutSpent),
	"EBSCombatEventKind doit suivre l'ordre de EBSCombatEvent");

/** Nature d'un coup (miroir Blueprint de EBSHitTag, même ordre). */
UENUM(BlueprintType)
enum class EBSHitKind : uint8 { Combo, Finisher, Moulinet, DashAttack, PlungeStab, PlungeWave,
	ChargeThrust, RisingSlash, Devour, Blade, BladeUlt, RustBurst };
static_assert(static_cast<uint8>(EBSHitKind::RustBurst) == static_cast<uint8>(EBSHitTag::RustBurst),
	"EBSHitKind doit suivre l'ordre de EBSHitTag");

/** Événement du combat pour l'animation, les sons et les VFX (positions en cm). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSCombatEventInfo
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") EBSCombatEventKind Kind = EBSCombatEventKind::SwingStart;
	/** Coup du combo (0, 1, 2 = finisher) ; −1 pour la percée. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") int32 Step = -1;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") bool bFinisher = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") bool bMoulinet = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") int32 ActiveIndex = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") int32 ActiveCount = 0;
	/** Axe du coup à plat (unitaire). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") FVector Direction = FVector::ForwardVector;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") FVector From = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") FVector To = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") float ReachCm = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") float HalfAngleDeg = 0.f;
	/** Inclinaison du coup vers le viseur (degrés, positif = vers le haut) : traînée de lame inclinée. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") float PitchDeg = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") bool bDisc = false;
	/** Ruée de l'Estoc chargé, et sa part de charge (0 à 1). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") bool bCharge = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") float Ratio = 0.f;

	/** Premier tick actif du coup : ActiveIndex compte à partir de 1. À tester pour ce qui part une fois par coup (traînée, son). */
	bool IsFirstActive() const { return ActiveIndex == 1; }
};

/** Coup du héros qui a porté. */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSHitLandedInfo
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") TObjectPtr<AActor> Target = nullptr;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") int32 FinalDamage = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") bool bCrit = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") EBSHitKind Kind = EBSHitKind::Combo;
	/** Direction du recul à plat (unitaire). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") FVector Direction = FVector::ForwardVector;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") bool bArea = false;
	/** Coup renforcé par une esquive lue : étincelles or, rendu de coup lourd (read_dodge.hit_sparks). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") bool bEmpowered = false;
};

/** Ressenti d'une série de touches (feedback.json). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSHitFeedbackInfo
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") int32 HitstopMs = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") float Trauma = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") float KickCm = 0.f;
};

/** Coup reçu par le héros (éclair rouge, son « hurt », barre de vie). */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSHeroHurtInfo
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") int32 Taken = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") bool bEvaded = false;
	/** Esquive lue (coup traversé en dash) : éclat or, son « esquive_lue », dash rechargé, prochain coup renforcé. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") bool bReadDodge = false;
	/** Encaissé sous super-armure : dégâts sans recul ni interruption. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") bool bKeptAttack = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") bool bStaggered = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") bool bDied = false;
	/** Brûlure continue (Coulée) : lueur orange seulement, pas d'éclair rouge ni de son « hurt ». */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") bool bSoft = false;
	/** Étiquette de l'attaque reçue (hook, pilon, shockwave, furnace…) : son et réaction. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") FName Tag;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") float Health = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") float MaxHealth = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") TObjectPtr<AActor> Source = nullptr;
	/** Identifiant de l'auteur, même mort (tir en vol, zone au sol). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") FName SourceId;
	/** Recul du coup (m/s, avant résistance) ; 0 si le héros n'est pas repoussé (super-armure, brûlure). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") float Knockback = 0.f;
	/** Le coup a porté, même si un bouclier a tout absorbé (Taken = 0) : éclair et son « hurt » jouent quand même. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") bool bLanded = false;
	/** Force de la secousse demandée par ce coup : la manette vibre pareil (moitié moins en plein combo). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Combat") float Trauma = 0.f;
};

/** Lame en vol, pour l'affichage (cm, monde). */
struct BESTSLAYER_API FBSBladeView
{
	int32 Id = 0;
	FVector Location = FVector::ZeroVector;
	/** Sens du mouvement, unitaire. */
	FVector Heading = FVector::ForwardVector;
	/** Sens du lancer, à plat : le plan de la lame se penche autour de lui et ne bascule pas au retour. */
	FVector Course = FVector::ForwardVector;
	/** Lame de l'ultime : pure énergie, sans modèle 3D. */
	bool bEnergy = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBSOnCombatEventBP, const FBSCombatEventInfo&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBSOnHitLandedBP, const FBSHitLandedInfo&, Hit);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBSOnHitFeedbackBP, const FBSHitFeedbackInfo&, Feedback);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBSOnHeroHurtBP, const FBSHeroHurtInfo&, Hurt);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBSOnHeroDiedBP);
/** Orbes renvoyées par le coup du tick ; SoundEvent = « reflect » (`hero_attack.gd > deal_hits`, Audio.play). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBSOnOrbsReflectedBP, int32, Count, FName, SoundEvent);

/**
 * Seconde fonction de tick du composant, en fin d'image (TG_PostUpdateWork) : pose les corps figés par le hit-stop
 * APRÈS le déplacement des capsules, pour qu'ils ne glissent pas avec elles pendant le gel.
 */
USTRUCT()
struct FBSHitstopPresentationTick : public FTickFunction
{
	GENERATED_BODY()

	UBSHeroCombatComponent* Target = nullptr;

	virtual void ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread,
		const FGraphEventRef& MyCompletionGraphEvent) override;
	virtual FString DiagnosticMessage() override { return TEXT("UBSHeroCombatComponent::UpdateFrozen"); }
};

template <>
struct TStructOpsTypeTraits<FBSHitstopPresentationTick> : public TStructOpsTypeTraitsBase2<FBSHitstopPresentationTick>
{
	enum { WithCopy = false };
};

/**
 * Combat du héros dans Unreal : fait tourner FBSHeroCombat à 60 Hz fixes, cherche les cibles à chaque tick actif,
 * applique les coups (IBSHittable), le gel d'image (hit-stop) et prépare secousse et kick de caméra.
 * À poser sur le personnage du héros (ACharacter). Les réglages viennent des JSON (FBSCombatDataLoader).
 *
 * Entrées : PressAttack / PressDash / PressJump (gardés jusqu'au prochain tick), SetMoveInput, SetAimYaw.
 * Animation, VFX et sons s'abonnent à OnCombatEvent (départ de coup, tick actif, dash, percée, plongée…).
 * La caméra lit GetCameraFeedback (secousse + kick, en cm et degrés) : elle n'est jamais figée par le hit-stop
 * (le jeu Godot a retiré ce gel : audit du 2026-12-04, point 33, `feedback_service.gd`, plus récent que l'ADR-0005).
 * Coups reçus : ReceiveEnemyHit (le personnage du héros le relaie depuis IBSHeroDamageable).
 */
UCLASS(ClassGroup = (BestSlayer), meta = (BlueprintSpawnableComponent))
class BESTSLAYER_API UBSHeroCombatComponent : public UActorComponent, public IBSHeroWorld
{
	GENERATED_BODY()

public:
	UBSHeroCombatComponent();

	/** Fiche du héros (`assets/data/heroes/<id>.json`). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Combat")
	FName HeroId = TEXT("fantassin");

	/** Étiquette des acteurs frappables sans IBSHittable (repli). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Combat")
	FName EnemyTag = TEXT("Enemy");

	/** Étiquette des orbes ennemies : renvoyées d'un coup d'épée, ignorées par l'aide à la visée. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Combat")
	FName EnemyProjectileTag = TEXT("EnemyProjectile");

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
	/** Place devant pour le pas imposé (m, négative sans cible), mesurée ici : l'invité l'envoie dans sa trame. */
	float AskStepRoom(bool bPressed) const { return bPressed || Combat.WantsSwingAim() ? StepRoomMeters(false) : -1.f; }
	/** Héros tenu par le réseau : la place vient de la trame de son joueur ; ce poste la réduit encore, il ne l'agrandit pas. */
	void GiveStepRoom(float RoomM) { bStepGiven = true; GivenStepRoom = RoomM; }
	void ForgetStepRoom() { bStepGiven = false; }
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Combat")
	void PressDash() { bPendingDash = true; }
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Combat")
	void PressJump() { bPendingJump = true; }
	/** Clic gardé enfoncé : Estoc chargé. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Combat")
	void SetAttackHeld(bool bHeld) { bAttackHeld = bHeld; }
	/** Perd l'Estoc en charge sans rien lancer. */
	void AbandonCharge() { Combat.AbandonCharge(); }
	/** Fin de partie : plus rien ne part, ni appui en attente, ni coup, ni ultime en préparation. */
	void StandDown()
	{
		bPendingAttack = bPendingDash = bPendingJump = bPendingSkill = bPendingUltimate = false;
		Combat.StandDown();
		Kit.StandDown();
	}
	/** Compétence : lance la lame, ou la rappelle si elle vole. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Combat")
	void PressSkill() { bPendingSkill = true; }
	/** Tempête dévorante, si la jauge est pleine. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Combat")
	void PressUltimate() { bPendingUltimate = true; }
	/** Direction voulue dans le monde (à plat, longueur ≤ 1), déjà relative à la caméra. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Combat")
	void SetMoveInput(FVector WorldDir) { MoveInput = WorldDir; }
	/** Lacet visé (degrés), celui de la caméra. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Combat")
	void SetAimYaw(float YawDeg) { AimYaw = YawDeg; }
	/** Tangage visé (degrés, positif = vers le haut), celui de la caméra : les coups s'inclinent vers le viseur. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Combat")
	void SetAimPitch(float PitchDeg) { AimPitch = PitchDeg; }

	/**
	 * Coup d'un ennemi (IBSHeroDamageable du personnage) : esquive pendant l'invulnérabilité, armure, PV,
	 * super-armure ou recul et étourdissement, gel d'image et secousse. Renvoie les PV retirés.
	 * Contrat : un boss porte l'étiquette d'acteur « Boss » (il coupe toujours le combo) ; un ennemi ordinaire est un
	 * ABSEnemyBase dont EnemyId est comparé à hero_controller.json > super_armor > interrupters.
	 */
	float ReceiveEnemyHit(const FBSEnemyHitPacket& Packet);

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
	bool IsDead() const { return Combat.IsDead(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	bool IsStaggered() const { return Combat.IsStaggered(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	float GetHealth() const { return Combat.GetHealth(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	float GetMaxHealth() const { return Combat.GetMaxHealth(); }
	/** Réapparition : combo et recharges remis à zéro, gel et secousse effacés ; part des PV max et protection (s). */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Combat")
	void ResetCombat(float HealthRatio = 1.f, float InvulnerabilitySeconds = 0.f);
	/** Ticks d'invulnérabilité restants après un coup reçu (le corps clignote). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	int32 GetHurtIframesLeft() const { return Combat.HurtIframesLeft(); }
	/** Coup renforcé par une esquive lue en cours (lueur or de la lame, par exemple). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	bool IsEmpowered() const { return Combat.IsEmpowered(); }

	/** Le corps du héros clignote pendant l'invulnérabilité après un coup (`hero_tick.gd`). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Combat")
	bool bBlinkOnHurt = true;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	int32 GetComboStep() const { return Combat.ComboStep(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	int32 GetNextComboStep() const { return Combat.NextStepPreview(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	float GetDashCooldownRatio() const { return Combat.DashCooldownRatio(); }
	/** Part de recharge restante de la compétence (0 = prête, 1 tant que la lame vole) ; −1 si ce héros n'a pas ce kit. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	float GetSkillCooldownRatio() const { return bKitReady ? Kit.CooldownRatio() : -1.f; }
	/** Jauge d'ultime (0 à 1) ; −1 si ce héros n'a pas ce kit. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	float GetUltimateRatio() const { return bKitReady ? Kit.GetGauge().Ratio() : -1.f; }
	/** La compétence rappellerait la lame (invite « Rappeler la lame »). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Combat")
	bool CanRecallBlade() const { return bKitReady && Kit.HasBladeOut(); }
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
	float GetDashFovKick() const { return DashFov; }

	/** Branchements C++ (tests). Les Blueprints et l'AnimBP utilisent les versions *Event ci-dessous. */
	FBSOnCombatEvent OnCombatEvent;
	FBSOnHeroHitLanded OnHitLanded;
	FBSOnHitFeedback OnHitFeedback;
	/** Appui gardé rendu, clic juste, Trempe, chaleur perdue : son et étincelles (BSHeroReflex.h). */
	FBSOnHeroReflex OnHeroReflex;
	/** Crans de chaleur de la Frappe au rebond (0 à HeatMax). */
	int32 GetReboundHeat() const { return Combat.GetReflex().GetHeat(); }
	/** Lame, Emprise et ultime du Fantassin, après le tick. */
	FBSOnFantassinEvent OnFantassinEvent;

	/** Départ de coup, tick actif, dash, percée, plongée… : animation, sons, traînées. */
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Combat")
	FBSOnCombatEventBP OnCombatEventBP;
	/** Un coup a porté : étincelles, chiffres de dégâts, son d'impact. */
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Combat")
	FBSOnHitLandedBP OnHitLandedBP;
	/** Ressenti d'une série de touches (gel, secousse, kick). */
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Combat")
	FBSOnHitFeedbackBP OnHitFeedbackBP;
	/** Le héros a reçu un coup (ou l'a esquivé). */
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Combat")
	FBSOnHeroHurtBP OnHeroHurtBP;
	/** Le héros vient de mourir (une seule fois jusqu'à ResetCombat). */
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Combat")
	FBSOnHeroDiedBP OnHeroDiedBP;
	/** Le coup a renvoyé une ou plusieurs orbes : son « reflect ». Le gel et la secousse passent par OnHitFeedbackBP. */
	UPROPERTY(BlueprintAssignable, Category = "Best Slayer|Combat")
	FBSOnOrbsReflectedBP OnOrbsReflectedBP;

	/** Logique de combat (tests, débogage). */
	const FBSHeroCombat& GetCombat() const { return Combat; }
	/** Logique modifiable, pour les objets (Items/) : à toucher hors du tick de combat seulement. */
	FBSHeroCombat& MutableCombat() { return Combat; }

	/** Compétence, Emprise et ultime du Fantassin ; à modifier hors du tick de combat seulement. */
	const FBSFantassinKit& GetKit() const { return Kit; }
	FBSFantassinKit& MutableKit() { return Kit; }
	bool HasKit() const { return bKitReady; }
	/** Coup porté par un objet : il remplit la jauge comme les coups du héros. */
	void CreditItemHit(const FString& Tag, bool bKilled);
	/** Pieds (m) des cibles marquées par l'Emprise, avec leur nombre de marques (effets, HUD). */
	void GetMarkedTargets(TArray<AActor*>& OutTargets, TArray<int32>& OutMarks) const;

	/** Lames en vol, à leur place de cette image (entre deux ticks de simulation). */
	void GetBladeViews(TArray<FBSBladeView>& Out) const;

	/** Remplace les réglages lus au lancement (tests, réglage en direct). */
	void ApplyConfig(const FBSCombatConfig& InConfig);
	/** Réglages changés par une carte ou un objet : le coup en cours, les recharges et les PV restent (FBSHeroCombat::Retune). */
	void RetuneConfig(const FBSCombatConfig& InConfig);

	/** Avance d'un tick de simulation (1/60 s) : public pour les tests. */
	void StepSimulation();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void RegisterComponentTickFunctions(bool bRegister) override;

	/** Pose des corps figés (seconde fonction de tick, fin d'image). */
	void UpdateFrozen();

	// --- Le monde du kit (IBSHeroWorld, mètres) : BSHeroCombatWorld.cpp ---
	virtual FVector ClipPath(const FVector& From, const FVector& To) const override;
	virtual FVector FloorPoint(const FVector& P) const override;
	virtual void QueryDisc(const FVector& CenterFeet, float Radius, TArray<uint64>& Out) const override;
	virtual void QuerySweep(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const override;
	virtual void QueryWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, TArray<uint64>& Out) const override;
	virtual void QueryBox(const FVector& OriginFeet, const FVector& Dir, float Length, float HalfWidth, TArray<uint64>& Out) const override;
	virtual bool TargetFeet(uint64 Id, FVector& OutFeet) const override;
	virtual bool TargetCenter(uint64 Id, FVector& OutCenter) const override;
	virtual bool IsAlive(uint64 Id) const override;
	virtual bool IsHero(uint64 Id) const override;
	virtual bool IsWindingUp(uint64 Id) const override;
	virtual bool InterruptWindup(uint64 Id) override;
	virtual FBSKitHitResult ApplyHit(uint64 Id, const FBSKitHit& Hit) override;
	virtual void Stun(uint64 Id, float Seconds) override;
	virtual void PullToward(uint64 Id, const FVector& Center, float Strength) override;
	virtual void QueryProjectiles(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const override;
	virtual bool ReflectProjectile(uint64 Id, const FVector& Dir) override;
	virtual int32 BlockProjectilesInBox(const FVector& OriginFeet, const FVector& Dir, float Width, float HalfThickness) override;
	virtual FVector MoveHero(const FVector& Delta) override;
	virtual float RandomUnit() override;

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

	FVector FeetMeters() const;
	TArray<FCandidate> GatherCandidates(const FVector& CenterMeters, float RadiusMeters) const;
	float AssistedAimYaw() const;
	/** Place libre pour le pas d'attaque (m), murs, vide et zones compris ; négative = pas de cible. bGiven : celle de la trame, si le réseau tient ce héros. */
	float StepRoomMeters(bool bGiven) const;
	bool bStepGiven = false;
	float GivenStepRoom = -1.f;
	void HandleCombatEvent(const FBSCombatEventData& Event);
	/** Coup d'épée en cours : renvoie les orbes de tout son arc (`hero_attack.gd > deal_hits`). */
	void ReflectOrbs();
	FBSKitHitResult ApplyMelee(const FCandidate& Target, const FBSHitSpec& Spec, const FVector& FromMeters);
	/** Annonce un coup qui a porté (effets, sons, objets, relevé). */
	void AnnounceHit(AActor* Target, const FBSHitPacket& Packet, int32 Final, bool bFirstEmpowered);
	void LoadKit();
	void StepKitPulls();
	/** Événements, touches et ressenti de la lame et de l'Emprise, une fois le tick fini. */
	void FlushKit();
	void BroadcastCombatEvent(const FBSCombatEventData& Event);
	AActor* KnownActor(uint64 Id) const;
	bool HasClearShot(const AActor& Target, const FVector& TargetFeetMeters, const FBSKitHit& Hit) const;
	template <typename TTest>
	void CollectTargets(const FVector& Ref, float RadiusMeters, bool bProjectiles, TTest Test, TArray<uint64>& Out) const;
	void Feedback(EBSHitSource Source, int32 Count, bool bAnyCrit, const TArray<AActor*>& HitActors);
	void ApplyFeedback(const FBSHitFeedback& Fb, const TArray<AActor*>& HitActors);
	void FreezeActor(AActor* Actor, bool bShake, const FVector& ShakeDir);
	void StartHitstop(int32 Ms, const TArray<AActor*>& Targets);
	void UpdateBlink();

	/** Touches d'un tick, rendues en une fois. */
	struct FPendingHits
	{
		struct FGroup
		{
			int32 Count = 0;
			/** Orbes renvoyées (pas des touches : ni combo, ni enchaînement). */
			int32 Reflected = 0;
			bool bAnyCrit = false;
			TArray<AActor*> Actors;
		};
		FGroup Swing;
		FGroup Lunge;
		FGroup Plunge;
		FGroup Rising;
		bool bPlungeLanded = false;
	};
	FPendingHits Pending;
	FVector TickFeet = FVector::ZeroVector;
	bool bSnapFacing = false;
	/** Cap du corps au moment du coup : un second pas dans la même image ne doit pas le remettre vers la course. */
	FVector SnapDir = FVector::ForwardVector;
	bool bDeathAnnounced = false;
	/** Supplément de champ de vision du dash, lissé (`hero_camera.gd`, dash.fov_lerp_k). */
	float DashFov = 0.f;
	/** Mesh caché par le clignotement : la visibilité n'est rendue qu'à la fin, sans écraser un autre masquage. */
	bool bBlinkHidden = false;

	FVector2D KickScreenDir(const FVector& WorldDir) const;
	void UpdateFacing(float DeltaTime);
	double NowSeconds() const;

	FBSCombatConfig Config;
	FBSHeroCombat Combat;
	FBSFantassinKit Kit;
	bool bKitReady = false;
	/** Coup de lame ou d'éclat qui a porté pendant le tick : annoncé une fois le tick fini. */
	struct FKitLanded
	{
		TWeakObjectPtr<AActor> Target;
		FBSHitPacket Packet;
		int32 Final = 0;
		bool bFirstEmpowered = false;
	};
	TArray<FKitLanded> KitLanded;
	/** Ennemi tiré vers le héros (Ressac de la Tempête) ; l'élan s'use. */
	struct FKitPull
	{
		uint64 Id = 0;
		FVector Direction = FVector::ZeroVector;
		float Speed = 0.f;
	};
	TArray<FKitPull> KitPulls;
	/** Cibles vues par les requêtes, par identifiant (IBSHeroWorld). */
	mutable TMap<uint64, TWeakObjectPtr<AActor>> KnownTargets;
	/** `enemies.json > ai.area_cover` : un éclat ne traverse pas les murs. */
	struct FCover
	{
		bool bEnabled = true;
		float OriginLift = 0.6f;
		float TargetLift = 0.9f;
		float BossTargetLift = 2.f;
		float MinDistance = 0.5f;
		TArray<FString> ExemptTags;
	};
	FCover Cover;
	/** `stats.json > damage_chain`. */
	float ChainFree = 4.f;
	float ChainSoftCap = 3.f;
	FBSHitstopModel Hitstop;
	FBSShakeModel Shake;
	FBSCameraKickModel Kick;
	FVector KickWorldDir = FVector::ZeroVector;
	/** Lacet de la caméra au dernier GetCameraFeedback : le sens du kick à l'écran est fixé au moment du coup. */
	mutable float LastCameraYaw = 0.f;
	mutable bool bHasCameraYaw = false;
	FBSHitstopPresentationTick PresentationTick;
	/** Avance de la simulation (m) entre deux sous-ticks d'une même image : le moteur n'a pas encore bougé la capsule. */
	FVector SubTickOffset = FVector::ZeroVector;
	/** Même distance à 30, 60 ou 144 images/s (cm/s). */
	FBSFrameMotion Motion;
	FRandomStream CritStream;
	TArray<FFrozenMesh> Frozen;

	TWeakObjectPtr<ACharacter> Character;
	bool bConfigured = false;
	double Accumulator = 0.0;

	bool bPendingAttack = false;
	bool bPendingDash = false;
	bool bPendingJump = false;
	bool bPendingSkill = false;
	bool bPendingUltimate = false;
	bool bAttackHeld = false;
	FVector MoveInput = FVector::ZeroVector;
	float AimYaw = 0.f;
	float AimPitch = 0.f;
};
