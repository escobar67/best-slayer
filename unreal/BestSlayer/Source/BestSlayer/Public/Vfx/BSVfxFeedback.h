#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"

/**
 * Règles de ressenti partagées, sans moteur (portées de src/core/feedback) : budget de lisibilité, limite de flashs du
 * mode photosensible, vibrations de manette. Toutes les heures sont en secondes, données par l'appelant.
 */

/** Budget de lisibilité (`readability_model.gd`, feedback.json > readability). Priorités : 1 vital … 4 ambiance. */
class BESTSLAYER_API FBSVfxReadability
{
public:
	float Weight2 = 2.f, Weight3 = 1.f, Weight4 = 0.5f;
	/** Durées comptées pour un coup (feedback.json > impact, slash). */
	float HitLightS = 0.1f, HitHeavyS = 0.14f, HitAreaS = 0.12f, HitSlashS = 0.13f;
	float ReduceAbove = 60.f, CutAbove = 90.f, RecoverBelow = 50.f;

	bool Load(const FBSFlatJson& Feedback, TArray<FString>& OutErrors);
	/** Déclare un effet qui vivra DurationS ; rend son échelle : 1, 0,5 ou 0 (ne pas l'afficher). */
	float Register(int32 Priority, double NowS, float DurationS);
	/** Coup du héros (`feedback_service.gd > _impact`, `_slash`) : éclat, et entaille hors coup de zone, en priorité 3. Rend l'échelle de l'éclat. */
	float RegisterHit(double NowS, bool bHeavy, bool bArea);
	int32 Update(double NowS);
	float ScaleFor(int32 Priority) const;
	float LoadAt(double NowS) const;
	int32 GetLevel() const { return Level; }
	void Reset();

private:
	struct FActive { double EndS = 0.0; float Weight = 0.f; };
	TArray<FActive> Active;
	int32 Level = 0;
};

/** Flashs et photosensibilité (`flash_gate.gd`, feedback.json > flash). */
class BESTSLAYER_API FBSVfxFlashGate
{
public:
	bool bPhotosensitive = false;
	int32 MaxPerS = 3;
	float SoftMix = 0.45f;
	bool bRimFallback = true;
	float RimMix = 0.3f;
	int32 RimMaxPerS = 6;

	/** Comment montrer un coup : Mix 0 = rien ; bPeak = pic blanc permis ; bRimOnly = liseré seul. */
	struct FShow { float Mix = 0.f; bool bPeak = false; bool bRimOnly = false; };

	bool Load(const FBSFlatJson& Feedback, TArray<FString>& OutErrors);
	/** Intensité accordée (0 = refusé). Plein écran : jamais en mode photosensible. */
	float Request(double NowS, bool bFullscreen = false);
	FShow Resolve(float Granted, double NowS);
	void Reset();

private:
	TArray<double> History;
	TArray<double> RimHistory;
};

/** Vibrations de la manette (`haptics_model.gd`, feedback.json > haptics). */
class BESTSLAYER_API FBSVfxHaptics
{
public:
	struct FPulse { float Weak = 0.f; float Strong = 0.f; float DurationS = 0.f; bool IsPlayed() const { return DurationS > 0.f; } };

	bool bEnabled = true;
	float MinTrauma = 0.12f, WeakK = 0.9f, StrongFrom = 0.35f, StrongK = 1.f, MinS = 0.06f, MaxS = 0.22f;

	bool Load(const FBSFlatJson& Feedback, TArray<FString>& OutErrors);
	/** Impulsion d'un trauma 0..1 à l'échelle des Options 0..1 ; durée 0 = rien. */
	FPulse Pulse(float Trauma, float Scale) const;
	/** Garde la plus forte et la plus longue, jamais une somme ; durée 0 si l'impulsion en cours la couvre. */
	FPulse Request(double NowS, float Trauma, float Scale);
	void Reset();

private:
	double EndS = -1.0;
	float Weak = 0.f, Strong = 0.f;
};
