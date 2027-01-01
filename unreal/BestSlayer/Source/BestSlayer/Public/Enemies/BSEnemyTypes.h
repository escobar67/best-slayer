#pragma once

#include "CoreMinimal.h"
#include "Enemies/BSEnemyBase.h"
#include "BSEnemyTypes.generated.h"

class ABSEnemyProjectile;

/**
 * Les quatre types de base (les trois autres : BSEnemySpecials.h) ne font qu'appliquer leur cerveau (BSEnemyBrains.h, logique pure testée dans le cloud).
 * Fissureur, Soigneur et Volant : BSEnemySpecials.h.
 */

/**
 * Faucheur : corps à corps (enemy.gd). Poursuit, prévient (surbrillance rouge, il gonfle), puis bondit.
 * Contre : esquiver au dash, ou l'interrompre avec le 3e coup du combo.
 */
UCLASS(Blueprintable)
class BESTSLAYER_API ABSFaucheur : public ABSEnemyBase
{
	GENERATED_BODY()

public:
	ABSFaucheur();

	/** Préparation tirée du bond en cours (s), pour caler l'animation. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Faucheur") float GetWindupTime() const { return Brain.CurrentWindup(); }

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual FVector Think(float Dt) override { return RunBrain(Brain, Dt); }
	virtual void PerformAction(const FBSEnemyIntent& Intent) override;

	/** Le bond a touché un héros (son et éclat de la lame ; enemy_base.gd > on_attack_performed). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation", meta = (DisplayName = "On Lunge Hit"))
	void BP_OnLungeHit();

	FBSFaucheurBrain Brain;
};

/**
 * Tank : bouclier frontal (tank.gd). Avance lentement face au héros, lève le bouclier puis frappe en cône ;
 * vulnérable pendant sa récupération. Orientation figée après TurnLockFraction de la préparation.
 */
UCLASS(Blueprintable)
class BESTSLAYER_API ABSTank : public ABSEnemyBase
{
	GENERATED_BODY()

public:
	ABSTank();

	/** Portée réelle du coup (cm) : celle du cône touché et du télégraphe affiché. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Tank") float SlamReachCm() const { return Brain.T.SlamReach(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Tank") float GetSlamHalfAngleDeg() const { return Brain.T.SlamHalfAngle; }
	/** Avancement du coup annoncé : 0 à 1 pendant la préparation (le cône se remplit), 1 quand il tombe, 0 sinon. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Tank") float GetSlamProgress() const;
	/** Vrai tant que le cône du coup est annoncé au sol. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Tank") bool IsConeShown() const { return bConeShown; }
	virtual TArray<FBSAttackZone> DangerZones() const override;
	/** Bouclier baissé (récupération, ou garde rompue) : dos et face exposés. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Tank") bool IsShieldLowered() const { return Phase == EBSEnemyPhase::Recover || IsPoiseBroken(); }

	/** Le bouclier a bloqué un coup (étincelles, son). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Tank") void BP_OnShieldBlock(FVector From) const;
	/** Le coup tombe (onde, poussière, secousse). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Tank") void BP_OnSlam();

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual FVector Think(float Dt) override { return RunBrain(Brain, Dt); }
	virtual void PerformAction(const FBSEnemyIntent& Intent) override;
	virtual float IncomingMultiplier(const FVector& From, bool bArea) const override;
	virtual void OnIntent(const FBSEnemyIntent& Intent) override;
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override;
	virtual void DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const override;

	FBSTankBrain Brain;
	bool bConeShown = false;
	/** Relief sous le cône ; relu s'il est poussé. */
	mutable FBSFloorPatch ConeFloor;
};

/**
 * Pétard : kamikaze (petard.gd). Fonce, s'arrête à portée de mèche, clignote de plus en plus vite puis explose :
 * feu sur TOUS (héros et ennemis). Tué avant la mèche : rien ; tué pendant : explosion immédiate. Mèche non interruptible.
 */
UCLASS(Blueprintable)
class BESTSLAYER_API ABSPetard : public ABSEnemyBase
{
	GENERATED_BODY()

public:
	ABSPetard();

	UFUNCTION(BlueprintPure, Category = "Best Slayer|Pétard") float GetBlastRadiusCm() const { return Brain.T.Radius; }
	virtual TArray<FBSAttackZone> DangerZones() const override;
	virtual float GetFuseLeft() const override { return bFuseLit && !IsDead() ? FMath::Max(WindupDuration - PhaseTime, 0.f) : -1.f; }

	/** Un tic de mèche (son de minuterie, étincelle) ; bFirst = la mèche s'allume. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Pétard") void BP_OnFuseTick(bool bFirst, float Progress);
	/** Explosion (boule de feu, lumière orange, secousse proche). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Pétard") void BP_OnExplode(FVector At, float Radius);

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual FVector Think(float Dt) override { return RunBrain(Brain, Dt); }
	virtual void PerformAction(const FBSEnemyIntent& Intent) override;
	virtual void OnIntent(const FBSEnemyIntent& Intent) override;
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual bool CanBeStunned() const override { return !bFuseLit; }
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override;
	virtual void OnDeath(bool bByDamage) override;

	/**
	 * Explosion à At : victimes créditées au tueur (tué pendant la mèche) ou au dernier héros qui l'a poussé dans
	 * credit_window s ; sinon à personne (enemy_rules.gd > blast_credit).
	 */
	void Explode(const FVector& At, bool bKilledDuringFuse);
	virtual void PerformLate(const FBSEnemyIntent& Intent) override;
	/** Quatre mèches : la croix annoncée brûle à la place de la boule de feu. */
	void BurnCross(AActor* Credit);

	FBSPetardBrain Brain;
	bool bFuseLit = false;
	/** La mèche allumée est celle de la croix. */
	bool bCross = false;
	bool bExploded = false;
};


/**
 * Tireur : à distance (enemy_ranged.gd). Garde ses distances, tourne autour du héros, s'illumine en vert acide puis
 * crache un orbe lent (ABSEnemyProjectile). Contre : se décaler, traverser l'orbe en dash, ou le RENVOYER d'un coup
 * d'épée (il frappe alors les ennemis, dégâts doublés). Sans ligne de vue, il contourne puis se rapproche.
 */
UCLASS(Blueprintable)
class BESTSLAYER_API ABSTireur : public ABSEnemyBase
{
	GENERATED_BODY()

public:
	ABSTireur();

	/** Orbe tiré (Blueprint avec le visuel, sinon la classe C++ seule). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Tireur")
	TSubclassOf<ABSEnemyProjectile> ProjectileClass;

	/** Hauteur de la bouche du canon au-dessus des pieds (cm) et avancée devant le corps (enemy_ranged.gd : 1 m, 0,7 m). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Tireur")
	float MuzzleHeightCm = 100.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Tireur")
	float MuzzleForwardCm = 70.f;

	/** Préparation tirée du tir en cours (s). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Tireur") float GetWindupTime() const { return Brain.CurrentWindup(); }

	/** Coup de canon : l'orbe part (recul du canon, éclair vert, son). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Tireur") void BP_OnFire(ABSEnemyProjectile* Orb, FVector Muzzle, FVector Direction);

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual FVector Think(float Dt) override { return RunBrain(Brain, Dt); }
	virtual void PerformAction(const FBSEnemyIntent& Intent) override;
	virtual void PerformLate(const FBSEnemyIntent& Intent) override;
	virtual bool SenseLineOfSight(bool bDecisionTick) override;
	/** Tire une orbe ; GuardCm > 0 : orbe de garde, arrêtée à cette distance de lui. */
	void Fire(const FBSEnemyIntent& Intent, float GuardCm);

	FBSTireurBrain Brain;
	/** Dernière ligne de vue relevée (rayon aux pas de décision seulement, R5 : 20 Hz). */
	bool bLineOfSight = true;
};
