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
	FLinearColor Edge = FLinearColor(0.f, 0.f, 0.f), Hot = FLinearColor(0.f, 0.f, 0.f), Char = FLinearColor(0.f, 0.f, 0.f), SmokeColor = FLinearColor(0.f, 0.f, 0.f);
	int32 Embers = 6, Smoke = 4;
	float EmberSize = 0.9f, SmokeAlpha = 0.35f;
	/** Le corps s'enfonce de cette hauteur pendant qu'il part (m). */
	float SinkM = 0.12f;
	/** Son du départ (audio.json) ; vide : aucun. */
	FString Sound;

	void Load(const FBSFlatJson& Feedback, const FBSFlatJson& Presentation);
	/** Début de la dissolution (s) pour un clip de mort de cette durée. */
	float StartAt(float DeathClipS) const { return FMath::Max(DeathClipS, 0.f) * FMath::Clamp(StartFrac, 0.f, 1.f); }
	/** Fin : le corps a disparu. */
	float EndAt(float DeathClipS) const { return StartAt(DeathClipS) + FMath::Max(DurationS, 0.05f); }
	/** Seuil du matériau (même règle que setup_materials.py) : un point de valeur plus basse a disparu. */
	float Threshold(float Progress) const { return FMath::Lerp(-(EdgeWidth + CharWidth), 1.f, FMath::Clamp(Progress, 0.f, 1.f)); }
	/** Part de la hauteur du corps où se trouve le front de matière qui part : 1 à la tête, 0 aux pieds. */
	float FrontAt(float Progress) const { return FMath::Clamp(1.f - FMath::Clamp(Progress, 0.f, 1.f), 0.f, 1.f); }
	/**
	 * Pièce portée (lanterne, plaque) : part qui reste quand le front, de la tête vers les pieds, l'atteint. Height : sa
	 * hauteur sur le corps, 0 aux pieds, 1 à la tête ou au-dessus.
	 */
	float PartLeft(float Progress, float Height) const
	{
		constexpr float Bite = 0.25f;
		const float Reached = (1.f - Bite) * (1.f - FMath::Clamp(Height, 0.f, 1.f));
		return 1.f - FMath::Clamp((FMath::Clamp(Progress, 0.f, 1.f) - Reached) / Bite, 0.f, 1.f);
	}
	/** Part de la teinte de l'ennemi dans le cœur du liseré ; 0 : la braise pâle commune à tous. */
	float HotTint = 0.f;
	/** Liseré d'un ennemi : la braise de son type, ou la braise pâle teintée de la couleur de son corps. */
	FLinearColor TintOf(const FString& EnemyId) const;
	/** Cœur du liseré pour un corps de cette teinte. */
	FLinearColor HotOf(const FLinearColor& Tint) const { return BSVfxMath::Mix(Hot, Tint, FMath::Clamp(HotTint, 0.f, 1.f)); }

private:
	struct FTint { FString Id; FLinearColor Color = FLinearColor(0.f, 0.f, 0.f); };
	TArray<FTint> Tints, Coals;
};

namespace BSDissolve
{
	/** Braises et suie arrachées au front de matière : Share est la part du souffle entier à lâcher ici. */
	BESTSLAYER_API void Ash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSDissolveLook& Look, const FVector& Middle, float SizeCm, const FLinearColor& Tint, float Share = 1.f);
}
