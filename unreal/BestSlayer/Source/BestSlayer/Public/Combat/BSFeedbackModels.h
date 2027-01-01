#pragma once

#include "CoreMinimal.h"

/**
 * Ressenti des coups (GDD Feedback & juice R6, R7, F2, F3) : logique pure, horloges injectées, aucun hasard.
 * Portés de `src/core/feedback/hitstop_model.gd`, `shake_model.gd` et `camera_kick_model.gd`.
 * Réglages : `assets/data/feedback.json` (hitstop_ms, hitstop_budget_ms_per_s, shake, shake_max_offset…).
 */

/**
 * Partage du gel entre coups légers et coups forts (`feedback.json > hitstop_tiers`). StrongFromMs = 0 : un seul budget,
 * premier arrivé premier servi, comme dans Godot.
 */
struct BESTSLAYER_API FBSHitstopTiers
{
	/** Un arrêt au moins aussi long est un coup fort : il dure toujours en entier. */
	int32 StrongFromMs = 0;
	/** Gel des coups légers par seconde : ils ne mangent plus celui du coup fort. */
	int32 LightPerSMs = 0;
	/** Gel total par seconde ; au-delà, un coup fort est rendu comme un coup léger plutôt que coupé. */
	int32 TotalPerSMs = 0;

	template <typename TFeedback>
	void Read(TFeedback&& Feedback)
	{
		StrongFromMs = FMath::RoundToInt(Feedback(TEXT("hitstop_tiers.strong_from_ms"), 0.f));
		LightPerSMs = FMath::RoundToInt(Feedback(TEXT("hitstop_tiers.light_ms_per_s"), 0.f));
		TotalPerSMs = FMath::RoundToInt(Feedback(TEXT("hitstop_tiers.total_ms_per_s"), 0.f));
	}
};

/** Réglages du coup qui se sent, propres au portage (`feedback.json`) ; tout à zéro : le rendu de Godot. */
struct BESTSLAYER_API FBSImpactTuning
{
	FBSHitstopTiers Tiers;
	/** `hitstop_freeze.punch_m` : bond de la cible figée dans l'axe du coup ; 0 = simple tremblement. */
	float PunchM = 0.f;
	/** `shake.along` : part de la secousse d'écran tirée dans l'axe du coup (0 à 1). */
	float Along = 0.f;

	template <typename TFeedback>
	void Read(TFeedback&& Feedback)
	{
		Tiers.Read(Feedback);
		PunchM = Feedback(TEXT("hitstop_freeze.punch_m"), 0.f);
		Along = Feedback(TEXT("shake.along"), 0.f);
	}
};

/**
 * Arrêt sur image. Un nouvel arrêt pendant un autre PROLONGE jusqu'au plus long, sans s'additionner.
 * Budget glissant : au plus BudgetMs gelées par fenêtre de WindowMs ; seule la partie ajoutée consomme le budget.
 * La simulation continue pendant le gel (ADR-0005) : seul l'affichage est figé.
 */
class BESTSLAYER_API FBSHitstopModel
{
public:
	/** Option « Arrêt sur image » du joueur, posée par les réglages : éteinte, aucun gel n'est accordé, à aucun héros. */
	static bool bAllowed;
	int32 BudgetMs = 160;
	int32 WindowMs = 1000;
	FBSHitstopTiers Tiers;
	/** Instant (ms) où l'affichage se libère ; 0 = rien de gelé. */
	int64 EndMs = 0;

	FBSHitstopModel() = default;
	FBSHitstopModel(int32 InBudgetMs, int32 InWindowMs = 1000) : BudgetMs(InBudgetMs), WindowMs(InWindowMs) {}

	/** Demande un arrêt ; renvoie les ms de gel réellement ajoutées (0 = déjà couvert ou budget épuisé). */
	int32 Request(int64 NowMs, int32 DurationMs);
	bool IsFrozen(int64 NowMs) const { return NowMs < EndMs; }
	int32 UsedInWindow(int64 NowMs) const;
	void Reset();

private:
	struct FEntry { int64 AtMs; int32 AddedMs; bool bStrong = false; };
	TArray<FEntry> History;
};

/** Secousse d'écran : décalage = trauma² × force max ; trauma décroît linéairement, plafonné à 1. */
class BESTSLAYER_API FBSShakeModel
{
public:
	float Trauma = 0.f;
	/** Décalage max (m). */
	float MaxOffset = 0.35f;
	float MaxRollDeg = 2.f;
	/** Décroissance du trauma par seconde. */
	float Decay = 2.5f;

	/** Axe du dernier coup à l'écran (X droite, Y haut) et part de la secousse tirée dans cet axe. */
	FVector2D Axis = FVector2D(0, 0);
	float Along = 0.f;

	void Add(float Amount) { Trauma = FMath::Clamp(Trauma + Amount, 0.f, 1.f); }
	void Step(float Dt) { Trauma = FMath::Max(Trauma - Decay * Dt, 0.f); }
	/** Décalage à l'instant T (s) : X, Y en mètres (repère écran), Z = roulis en degrés. Setting = réglage joueur 0..1. */
	FVector Offset(float T, float Setting) const;
	/** Bruit lisse et déterministe dans [-1, 1]. */
	static float Noise(float T, float Phase);
};

/** Coup de caméra directionnel des coups du héros : montée en InS, retour en OutS ; le plus fort l'emporte. */
class BESTSLAYER_API FBSCameraKickModel
{
public:
	float InS = 0.03f;
	float OutS = 0.12f;

	/** Lance un coup de AmountM mètres dans Dir (écran : X droite, Y haut). */
	void Kick(float NowS, float AmountM, const FVector2D& Dir);
	/** Enveloppe 0..1 à T secondes du départ. */
	float Envelope(float T) const;
	/** Décalage écran (m) à NowS pour un réglage joueur 0..1. */
	FVector2D Offset(float NowS, float Setting) const;
	bool IsActive(float NowS) const { return Envelope(NowS - StartS) > 0.f; }

private:
	float StartS = -1.0e9f;
	float Amp = 0.f;
	FVector2D Dir = FVector2D(0, 0);
};

/**
 * Retour en douceur du corps figé par l'arrêt sur image (`feedback.json > hitstop_return`) : le corps affiché a
 * gardé la pose du gel pendant que la simulation avançait ; il rattrape la position simulée en ReturnS (ease-out),
 * ou d'un coup si l'écart dépasse MaxM.
 */
namespace BSHitstopReturn
{
	/**
	 * Écart (m) du corps figé dans l'axe du coup, Elapsed secondes après le début du gel : la cible part de PunchM loin de
	 * la lame puis vibre en s'amortissant. PunchM = 0 : le tremblement régulier de Godot, calé sur Clock.
	 */
	BESTSLAYER_API double Recoil(double Clock, double Elapsed, float PunchM, float ShakeM, float ShakeHz);
	/** Décalage restant (m) entre corps affiché et position simulée, Elapsed secondes après la fin du gel. */
	/** Place (cm) d'un corps figé : là où le gel l'a pris, mais le héros qui file ne traîne jamais à plus de OwnLeadCm de sa
	 * capsule, que la caméra suit ; la cible, elle, reste où elle a pris le coup. */
	constexpr double OwnLeadCm = 40.0;
	BESTSLAYER_API FVector Held(const FVector& FrozenCm, const FVector& SimCm, bool bOwnBody);
	BESTSLAYER_API FVector Remaining(const FVector& GapAtRelease, float Elapsed, float ReturnS, float MaxM);
}
