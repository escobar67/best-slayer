#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSAaaFlip.h"
#include "Vfx/BSVfxConfig.h"

/** Une gaine du laser (bosses.json > mere_crachat > attacks > jet > beam > layers), dessinée par M_AaaBeam. */
struct BESTSLAYER_API FBSAaaBeamLayer
{
	float Radius = 1.f;
	FLinearColor Tint = FLinearColor(0.f, 0.f, 0.f);
	float Energy = 1.f, EdgePower = 1.f, Streaks = 0.f, Rings = 0.f, Erosion = 0.f, WispStretch = 9.f, WispSpeed = 18.f, Wobble = 0.1f;
};

/** Réglages du laser de la Mère-Crachat. */
struct BESTSLAYER_API FBSAaaLaserConfig
{
	/** Largeur qui frappe (jet.width) : la gaine extérieure la remplit exactement. */
	float WidthCm = 450.f;
	FLinearColor Color = FLinearColor(0.f, 0.f, 0.f), Core = FLinearColor(0.f, 0.f, 0.f), Halo = FLinearColor(0.f, 0.f, 0.f), Lock = FLinearColor(0.f, 0.f, 0.f);
	float OpenBurst = 0.7f, OpenTime = 0.2f;
	float SightCm = 35.f, MuzzleFlare = 1.3f, ImpactFlare = 4.5f, ChargeRadiusCm = 350.f, ChargeLight = 6.f;
	float LightEnergy = 5.f, LightRangeCm = 800.f, GroundLight = 4.f, GroundRangeCm = 600.f;
	int32 GroundLights = 5, ChargeMotes = 70;
	float ReticleEnergy = 2.4f;
	TArray<FBSAaaBeamLayer> Layers;

	bool Load(const FBSFlatJson& Bosses, TArray<FString>& OutErrors);
	float HalfWidthCm() const { return WidthCm * 0.5f; }
};

/** État du laser lu sur le boss à chaque image. */
struct BESTSLAYER_API FBSAaaLaserPose
{
	bool bShown = false;
	/** Verrou posé : la cible et le couloir ne bougent plus. */
	bool bLocked = false;
	bool bFiring = false;
	FVector Mouth = FVector::ZeroVector;
	FVector Dir = FVector(1, 0, 0);
	float LengthCm = 1000.f;
	float FloorZ = 0.f;
	/** Chauffe (0 à 1) puis force du tir (0 à 1). */
	float Charge = 0.f, Fire = 0.f;
	FVector ReticleAt = FVector::ZeroVector;
	float ReticleCm = 100.f;
};

/** Laser de la Mère-Crachat (`laser_beam_fx.gd`), sans moteur : gueule qui chauffe, visée, cible, tir, point d'impact. */
class BESTSLAYER_API FBSAaaLaser
{
public:
	FBSAaaLaserConfig Config;
	/** Photosensible : rien ne bat plus de deux fois par seconde. */
	bool bCalm = false;

	/** Avance d'une image ; Burst reçoit gerbes et lumières. */
	void Step(const FBSAaaLaserPose& NewPose, float Dt, FBSVfxSim& Sim, const FBSVfxConfig& Vfx);
	void Clear();
	/** Visée, cible, cœur de la gueule et sol éclairé (couche Glow). */
	void Build(const FBSAaaView& View, float EnergyRef, FBSVfxMesh& Glow) const;
	/** Lumières tenues de cette image. */
	void Lights(TArray<FBSVfxLight>& Out) const;

	/** Ouverture : le rayon jaillit plus large, puis se tasse. */
	float Open() const;
	/** Rayon (cm) et intensité d'une gaine à cet instant ; 0 = éteinte. */
	float LayerRadius(const FBSAaaBeamLayer& L) const;
	float LayerIntensity(const FBSAaaBeamLayer& L) const;
	const FBSAaaLaserPose& GetPose() const { return Pose; }
	float GetTime() const { return Time; }
	FVector End() const { return Pose.Mouth + Pose.Dir * Pose.LengthCm; }

private:
	FBSAaaLaserPose Pose;
	/** Oscillation 0 à 1 à Hz tours par seconde, ramenée sous 1,5 Hz en mode photosensible. */
	float Beat(float Hz) const;
	/** Boule de plasma : halo rond fondu et langues déchirées qui coulent vers Lean. */
	void Plasma(const FBSAaaView& View, const FVector& At, const FVector& Lean, float SizeCm, float EnergyShare, int32 Seed, FBSVfxMesh& Glow) const;
	float Time = 0.f, FiredT = 0.f, MoteDebt = 0.f, FluxDebt = 0.f, CrackleIn = 0.f;
	int32 Serial = 0;
	bool bWasFiring = false, bWasLocked = false;
	struct FMote { FVector Off = FVector::ZeroVector; float Age = 0.f; };
	TArray<FMote> Motes;
};
