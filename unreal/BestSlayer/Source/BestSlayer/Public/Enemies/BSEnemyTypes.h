#pragma once

#include "CoreMinimal.h"
#include "Enemies/BSEnemyBase.h"
#include "BSEnemyTypes.generated.h"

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

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual FVector Think(float Dt) override;

	float TriggerRangeCm = 0.f;
	float StopDistanceCm = 0.f;
	float WindupBase = 0.f;
	float LungeSpeedCm = 0.f;
	float LungeTime = 0.f;
	float HitRadiusCm = 0.f;
	float LungeKnockback = 0.f;

	float Windup = 0.f;
	FVector LungeDir = FVector::ForwardVector;
	bool bHasHit = false;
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
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Tank") float SlamReachCm() const { return SlamRangeCm + SlamHitMarginCm; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Tank") float GetSlamHalfAngleDeg() const { return SlamHalfAngle; }
	/** Bouclier baissé (récupération) : dos et face exposés. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Tank") bool IsShieldLowered() const { return Phase == EBSEnemyPhase::Recover; }

	/** Le bouclier a bloqué un coup (étincelles, son). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Tank") void BP_OnShieldBlock(FVector From) const;
	/** Le coup tombe (onde, poussière, secousse). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Tank") void BP_OnSlam();

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual FVector Think(float Dt) override;
	virtual float IncomingMultiplier(const FVector& From, bool bArea) const override;

	float TriggerRangeCm = 0.f;
	float WindupBase = 0.f;
	float SlamRangeCm = 0.f;
	float SlamHitMarginCm = 0.f;
	float SlamHalfAngle = 0.f;
	float SlamKnockback = 0.f;
	float SlamTime = 0.f;
	float ShieldHalfAngle = 0.f;
	float ShieldReduction = 0.f;
	float TurnLockFraction = 0.f;

	float Windup = 0.f;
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

	UFUNCTION(BlueprintPure, Category = "Best Slayer|Pétard") float GetBlastRadiusCm() const { return RadiusCm; }

	/** Un tic de mèche (son de minuterie, étincelle) ; bFirst = la mèche s'allume. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Pétard") void BP_OnFuseTick(bool bFirst, float Progress);
	/** Explosion (boule de feu, lumière orange, secousse proche). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Pétard") void BP_OnExplode(FVector At, float Radius);

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual FVector Think(float Dt) override;
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override;
	virtual void OnDeath(bool bKilledByHero) override;

	void Explode();

	float FuseRangeCm = 0.f;
	float FuseTime = 0.f;
	float RadiusCm = 0.f;
	float BlastKnockback = 0.f;

	float Fuse = 0.f;
	float BeepLeft = 0.f;
	int32 BeepCount = 0;
	bool bFuseLit = false;
	bool bExploded = false;
};
