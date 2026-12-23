#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"

/**
 * Penché du héros dans son mouvement (hero_lean.gd, `feedback.json > crowd_variety > hero_lean`) : buste vers l'avant à
 * l'élan et en course, en arrière au freinage, sur le côté dans les virages. Présentation seule ; la vitesse est mesurée
 * au déplacement réel, donc un allié ou un bot penche aussi.
 */
class BESTSLAYER_API FBSHeroLean
{
public:
	void Load(const FBSFlatJson& Feedback);
	bool IsEnabled() const { return bEnabled; }

	/**
	 * Une image. PosM : position du héros (m) ; YawDeg : sens du corps ; bAttacking : le geste porte déjà sa pose.
	 * Un saut de plus de 2 m (réapparition) remet le penché à plat au lieu de basculer le corps.
	 */
	void Tick(const FVector& PosM, float YawDeg, bool bDead, bool bAttacking, float Dt);
	/** Degrés : X = vers l'avant, Y = vers la droite. */
	FVector2D GetLeanDeg() const { return FVector2D(static_cast<double>(PitchDeg), static_cast<double>(RollDeg)); }

	/** Penché visé pour une accélération (m/s², repère du corps : X avant, Y droite) et une vitesse (m/s). */
	FVector2D TargetDeg(const FVector2D& AccelLocal, float SpeedMs) const;

private:
	bool bEnabled = false;
	float AccelK = 0.f, AccelSmooth = 12.f, RunPitchDeg = 0.f, RunSpeedMs = 6.f;
	float MaxPitchDeg = 12.f, MaxRollDeg = 10.f, RollMult = 1.f, Spring = 10.f, AttackMult = 0.4f;

	bool bPrimed = false;
	/** Durée (s) sur laquelle vitesse et accélération se mesurent : un pas de simulation. */
	static constexpr float MeasureS = 0.016f;
	float WindowS = 0.f;
	FVector LastPos = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	FVector Accel = FVector::ZeroVector;
	float PitchDeg = 0.f;
	float RollDeg = 0.f;
};
