#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSAaaFlip.h"

/** Onde d'air au ras du sol : elle déforme l'image derrière elle, sans trait ni anneau dessiné (`fx_shock.gd`). */
struct BESTSLAYER_API FBSAaaShock
{
	FVector At = FVector::ZeroVector;
	float RadiusCm = 300.f;
	float Life = 0.45f;
	float Strength = 1.f;
	float DelayS = 0.f;
	float Age = 0.f;
	int32 Seed = 0;
	/** Teinte du voile de poussière. */
	FLinearColor Dust = FLinearColor(0.35f, 0.32f, 0.3f);
};

/** Un appel nommé de vfx_aaa.json > shock. */
struct BESTSLAYER_API FBSAaaShockCall
{
	FString Name;
	/** Rayon fixe (cm), ou 0 : RadiusMult × le rayon du coup. */
	float RadiusCm = 0.f;
	float RadiusMult = 1.f;
	float Life = 0.45f;
	float Strength = 1.f;
};

/** Déformations de l'air, sans moteur. */
class BESTSLAYER_API FBSAaaAir
{
public:
	float FrontPow = 2.2f, Width = 0.16f, Distortion = 0.03f, DustMix = 0.08f;
	int32 MaxShocks = 8;
	TArray<FBSAaaShockCall> Calls;

	bool Load(const FBSFlatJson& Aaa, TArray<FString>& OutErrors);
	/** Joue l'appel Name ; HitRadiusCm sert aux appels proportionnels. Faux si le nom est inconnu. */
	bool Play(const FString& Name, const FVector& At, float HitRadiusCm, const FLinearColor& Dust, float DelayS = 0.f);
	void Add(const FBSAaaShock& Shock);
	void Step(float Dt);
	void Clear() { Shocks.Reset(); }
	/** Couleur = teinte du voile, A = opacité ; UV1 = décalage de l'image (part de l'écran). */
	void Build(const FBSAaaView& View, FBSAaaQuads& Out) const;
	int32 Num() const { return Shocks.Num(); }
	/** Rayon du front (part du rayon final) à la part de vie T. */
	float Front(float T) const;

private:
	TArray<FBSAaaShock> Shocks;
	int32 Serial = 0;
};

/** Coup de poing à l'écran de l'ultime de Sévère (`screen_punch.gd`), sans moteur. */
class BESTSLAYER_API FBSAaaPunch
{
public:
	float PinchBarrel = -0.12f, VignetteIn = 0.35f, PunchBarrel = 0.24f, WaveStrength0 = 0.035f, WaveReach = 1.3f, Aberration0 = 0.009f, PunchS = 0.34f, MaxHoldS = 0.6f;
	/** Option « secousses de l'écran » (0 à 1). */
	float Scale = 1.f;

	float Barrel = 0.f, Vignette = 0.f, WaveRadius = 0.f, WaveStrength = 0.f, Aberration = 0.f;

	bool Load(const FBSFlatJson& Severe, TArray<FString>& OutErrors);
	void Charge(float DurationS);
	void Release();
	void Cancel();
	void Step(float Dt);
	bool IsActive() const { return bCharging || bReleased; }

private:
	bool bCharging = false, bReleased = false;
	float Clock = 0.f, ChargeS = 0.3f;
};
