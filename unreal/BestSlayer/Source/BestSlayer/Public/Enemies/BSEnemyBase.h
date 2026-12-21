#pragma once

#include "Combat/BSHittable.h"
#include "CoreMinimal.h"
#include "Data/BSGameDataTypes.h"
#include "Enemies/BSEnemyBrains.h"
#include "Enemies/BSEnemyRules.h"
#include "GameFramework/Character.h"
#include "BSEnemyBase.generated.h"

class UMaterialInstanceDynamic;
struct FBSEnemyHitPacket;

/** Hasard des cerveaux branché sur le flux d'IA d'un ennemi (graine posée par les vagues : parties rejouables). */
class FBSStreamDice final : public IBSEnemyDice
{
public:
	explicit FBSStreamDice(FRandomStream& InStream) : Stream(InStream) {}
	virtual float Range(float Lo, float Hi) override { return Stream.FRandRange(Lo, Hi); }
	virtual bool Chance(float P) override { return Stream.FRand() < P; }

private:
	FRandomStream& Stream;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBSEnemyPhaseChanged, ABSEnemyBase*, Enemy, EBSEnemyPhase, NewPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBSEnemyDied, ABSEnemyBase*, Enemy, bool, bKilledByHero);

/**
 * Base des ennemis de la mini-version (GDD IA ennemie ; repris de enemy_base.gd).
 * L'IA avance à pas fixes de 1/60 s (comme le jeu Godot) : mêmes durées en ticks, résultat indépendant des images/s.
 * Chaque type (Faucheur, Tireur, Tank, Pétard) décide dans un cerveau en logique pure (BSEnemyBrains.h, testé dans
 * le cloud) ; l'acteur le fait tourner (RunBrain) et joue ses actions (PerformAction : bond, cône, explosion, tir).
 * Les valeurs viennent de enemies.json (UBSGameDataSubsystem) ; les unités du JSON (m, m/s) sont converties en cm.
 * Présentation (animations, VFX, sons) : événements OnPhaseChanged / BP_OnTelegraph, branchés dans les Blueprints.
 */
UCLASS(Abstract)
class BESTSLAYER_API ABSEnemyBase : public ACharacter, public IBSHittable
{
	GENERATED_BODY()

public:
	ABSEnemyBase();

	/** Coup du héros (combat du Fantassin) : F1 avec l'armure de enemies.json, puis ApplyResolvedHit. */
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual bool CanReceiveHeroHit() const override { return !IsDead() && Phase != EBSEnemyPhase::Spawn; }

	/** Id du type dans enemies.json > types (faucheur, tank, petard). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Ennemi")
	FName EnemyId;

	/** Vitesse de rotation vers la cible (1/s, lissage exponentiel ; enemy_base.gd > turn_speed). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Ennemi")
	float TurnSpeed = 10.f;

	/** Freinage du recul (m/s²) : le recul retombe linéairement (enemy_base.gd > _knockback.move_toward, 30). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Ennemi")
	float KnockbackDecayMS2 = 30.f;

	/** Matériau de surbrillance posé par-dessus le modèle pendant les télégraphes (paramètres Color, Intensity). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Présentation")
	TObjectPtr<UMaterialInterface> TelegraphOverlay;

	/** Graine du flux d'IA de cet ennemi (posée par les vagues avant BeginPlay : parties rejouables à l'identique). */
	UPROPERTY(BlueprintReadWrite, Category = "Best Slayer|Ennemi")
	int32 AISeed = 0;

	/** Montée des vagues (R12, F8), posée par les vagues avant BeginPlay : PV et dégâts × ces valeurs. */
	UPROPERTY(BlueprintReadWrite, Category = "Best Slayer|Ennemi")
	float HealthScale = 1.f;
	UPROPERTY(BlueprintReadWrite, Category = "Best Slayer|Ennemi")
	float DamageScale = 1.f;

	UPROPERTY(BlueprintAssignable) FBSEnemyPhaseChanged OnPhaseChanged;
	UPROPERTY(BlueprintAssignable) FBSEnemyDied OnDied;

	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi") EBSEnemyPhase GetPhase() const { return Phase; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi") float GetHealth() const { return Health; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi") float GetMaxHealth() const { return MaxHealth; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi") bool IsDead() const { return Phase == EBSEnemyPhase::Dead; }
	/** Avancement du télégraphe en cours (0..1), pour l'animation et les VFX. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Ennemi") float GetTelegraphAmount() const { return TelegraphAmount; }

	/**
	 * Applique un coup dont les dégâts sont déjà calculés (armure, critique : BSCombatMath, côté combat).
	 * Gère le bouclier (IncomingMultiplier), l'interruption de la préparation (R7), le recul et la mort.
	 * @param KnockbackMS recul brut en m/s (unité des JSON) ; @return dégâts appliqués.
	 */
	float ApplyResolvedHit(float Damage, float KnockbackMS, const FVector& From, bool bArea, AActor* Source);

	/** Étourdit (s) : interrompt tout, prolongé par un nouvel étourdissement. */
	void Stun(float Seconds);

	/** Pas d'IA fixe (1/60 s) ; public pour les tests. */
	void StepAI(float Dt);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	/**
	 * Fait tourner le cerveau du type pour ce pas : perception → Step → orientation, télégraphe, phases, action.
	 * Renvoie la vitesse voulue (cm/s) ; à appeler depuis Think.
	 */
	FVector RunBrain(FBSEnemyBrain& Brain, float Dt);

	/** Action décidée par le cerveau (bond, cône, explosion, tir), jouée après le premier changement de phase. */
	virtual void PerformAction(const FBSEnemyIntent& Intent) {}

	/** Le reste de l'intention propre au type (tics de mèche du Pétard…), après les phases et l'action. */
	virtual void OnIntent(const FBSEnemyIntent& Intent) {}

	/** Ligne de vue vers la cible pour le cerveau (Tireur) ; relevée aux pas de décision seulement (R5). */
	virtual bool SenseLineOfSight(bool bDecisionTick) { return true; }

	/** Lecture des champs propres au type (Numbers de FBSEnemyData). */
	virtual void SetupFromData(const FBSEnemyData& InData) {}

	/** Décision du type pour ce pas : renvoie la vitesse voulue (cm/s, au sol). */
	virtual FVector Think(float Dt) { return FVector::ZeroVector; }

	/** Multiplicateur des dégâts reçus (bouclier du Tank). */
	virtual float IncomingMultiplier(const FVector& From, bool bArea) const { return 1.f; }

	/** Vrai si la préparation en cours peut être interrompue par un gros coup (faux pour la mèche du Pétard). */
	virtual bool IsWindupInterruptible() const { return true; }

	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) {}
	virtual void OnDeath(bool bKilledByHero) {}

	/** Change de phase si la table le permet ; renvoie faux sinon. */
	bool SetPhase(EBSEnemyPhase NewPhase);

	/** Durée de préparation tirée (F2) pour une base en secondes. */
	float PrepTime(float Base);

	/** Tourne vers Dir (au sol) avec TurnSpeed. */
	void Face(const FVector& Dir, float Dt);

	/** Vecteur au sol vers la cible (cm) ; zéro sans cible. */
	FVector TargetOffset() const;
	bool HasTarget() const;
	bool IsDecisionTick() const;

	/** Avant du corps (au sol). */
	FVector Forward() const;

	/** Touche les héros dans une capsule balayée From → To (bond). Renvoie le nombre touché. */
	int32 SweepHeroes(const FVector& From, const FVector& To, float RadiusCm, float Damage, float KnockbackMS);

	/** Touche les héros dans un cône au sol (coup du Tank). */
	int32 WedgeHeroes(float ReachCm, float HalfAngleDeg, float Damage, float KnockbackMS);

	/** Explosion : héros (et ennemis si bHurtEnemies) dans le rayon. */
	void Blast(const FVector& Center, float RadiusCm, float Damage, bool bHurtEnemies, float KnockbackMS);

	/** Surbrillance du télégraphe (0 = éteint, 1 = coup imminent), couleur feedback.json > telegraph > colors. */
	void SetTelegraph(float Amount);

	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation", meta = (DisplayName = "On Telegraph"))
	void BP_OnTelegraph(float Amount, FLinearColor Color);

	void Die(bool bKilledByHero);

	/** Coup ennemi → héros (applique au héros s'il implémente IBSHeroDamageable). */
	float HitHero(AActor* Hero, float Damage, float KnockbackMS, const FVector& From, bool bArea);

	FBSEnemyData Data;
	FBSEnemyAIData AI;
	FLinearColor TelegraphColor = FLinearColor::Red;

	EBSEnemyPhase Phase = EBSEnemyPhase::Spawn;
	float PhaseTime = 0.f;
	int32 TicksAlive = 0;
	float Health = 0.f;
	float MaxHealth = 0.f;
	float MoveSpeedCm = 0.f;
	float StunLeft = 0.f;
	float TelegraphAmount = 0.f;
	/** Position au pas précédent (capsule balayée des bonds). */
	FVector PrevLocation = FVector::ZeroVector;

	TWeakObjectPtr<AActor> Target;
	TWeakObjectPtr<AActor> Killer;
	FRandomStream Rng;

private:
	void AcquireTarget();
	FVector Separation() const;
	void ApplyDesiredVelocity(const FVector& Desired, float Dt);

	float StepAccumulator = 0.f;
	/** Vitesse voulue au dernier pas (cm/s) et recul en cours (cm/s), réappliqués à chaque image. */
	FVector DesiredVelocity = FVector::ZeroVector;
	FVector KnockbackVelocity = FVector::ZeroVector;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> OverlayInstance;
};
