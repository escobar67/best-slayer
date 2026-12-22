#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSVfxConfig.h"

/** Réglages de la dissolution d'un corps (`feedback.json > enemy_dissolve`, teintes de `presentation.json > dissolve`). */
struct BESTSLAYER_API FBSDissolveLook
{
	bool bEnabled = true;
	float StartFrac = 0.3f;
	float DurationS = 0.9f;
	float EdgeWidth = 0.015f, CharWidth = 0.14f, CharStrength = 0.7f, EdgeEnergy = 0.8f;
	float NoiseScale = 1.6f, HeightBias = 0.75f, HeightM = 2.f, InsideDim = 0.3f;
	float BodyMix = 0.85f;
	FLinearColor Edge, Hot, Char, SmokeColor;
	int32 Embers = 6, Smoke = 4;
	float EmberSize = 0.9f, SmokeAlpha = 0.35f;

	void Load(const FBSFlatJson& Feedback, const FBSFlatJson& Presentation);
	/** Début de la dissolution (s) pour un clip de mort de cette durée. */
	float StartAt(float DeathClipS) const { return FMath::Max(DeathClipS, 0.f) * FMath::Clamp(StartFrac, 0.f, 1.f); }
	/** Fin : le corps a disparu. */
	float EndAt(float DeathClipS) const { return StartAt(DeathClipS) + FMath::Max(DurationS, 0.05f); }
	/** Seuil du matériau (même règle que setup_materials.py) : un point de valeur plus basse a disparu. */
	float Threshold(float Progress) const { return FMath::Lerp(-(EdgeWidth + CharWidth), 1.f, FMath::Clamp(Progress, 0.f, 1.f)); }
	/** Liseré d'un ennemi : braise pâle teintée de la couleur de son corps. */
	FLinearColor TintOf(const FString& EnemyId) const;

private:
	struct FTint { FString Id; FLinearColor Color; };
	TArray<FTint> Tints;
};

namespace BSDissolve
{
	/** Souffle de braises et de suie quand un corps commence à se défaire. */
	BESTSLAYER_API void Ash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSDissolveLook& Look, const FVector& Middle, float SizeCm, const FLinearColor& Tint);
}
