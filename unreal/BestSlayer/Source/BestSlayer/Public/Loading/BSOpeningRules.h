#pragma once

#include "CoreMinimal.h"

/** Où en est l'essai d'ouverture. */
enum class EBSOpeningStep : uint8 { Home, Veil, Arrive, Play, Done };

/** Ce que l'essai demande au jeu. */
enum class EBSOpeningAct : uint8 { Nothing, Launch, Finish };

/**
 * Essai du premier lancement, comme chez un joueur : accueil, « Lancer », voile, puis quelques secondes de vraie partie sans
 * pilote automatique. Les parties d'essai (-BSAutoPlay) sautent tout cela. Logique pure ; le jeu est branché dans BSOpeningProbe.
 */
class BESTSLAYER_API FBSOpeningRules
{
public:
	/** Le jeu à cet instant. */
	struct FNow
	{
		bool bHome = false;
		/** Le voile cache tout l'écran. */
		bool bVeil = false;
		/** Une partie est ouverte (même en pause), et aucun départ n'est en cours. */
		bool bMatch = false;
		/** Un menu la recouvre : elle attend. */
		bool bMenu = false;
		/** Victoire ou défaite. Sans pilote, le héros peut tomber : ce n'est pas un défaut du jeu. */
		bool bOver = false;
		/** La fenêtre a la main : sans elle, le jeu se met en pause et le gardien ne juge rien. */
		bool bFront = true;
		int32 Wave = 0;
		/** Secondes jugées par le gardien de cadence depuis l'ouverture du jeu. */
		float JudgedS = 0.f;
		/** Le banc d'essai a donné un indice de carte. */
		bool bBench = false;
	};

	/** Dt : temps réel de l'image (s). */
	EBSOpeningAct Update(const FNow& Now, float Dt);
	EBSOpeningStep GetStep() const { return Step; }

	/** « verte », « à regarder » ou « rouge », et pourquoi en clair. */
	FString Verdict() const;
	FString Why() const;

	/** Temps jusqu'à chaque étape (s) ; négatif : jamais atteinte. */
	float HomeS = -1.f;
	float VeilS = -1.f;
	float ArriveS = -1.f;
	float JudgedS = 0.f;
	int32 Wave = 0;
	bool bBench = false;
	bool bLostFront = false;

private:
	/** Accueil laissé à l'écran avant de lancer, partie regardée, secondes que le gardien doit avoir jugées. */
	static constexpr float HomeShownS = 3.f;
	static constexpr float PlayS = 25.f;
	static constexpr float JudgedWantedS = 8.f;
	/** Attente au-delà de laquelle une étape est manquée. Le voile, lui, part dès l'appui. */
	static constexpr float HomeMaxS = 90.f;
	static constexpr float VeilMaxS = 10.f;
	static constexpr float ArriveMaxS = 90.f;
	/** Une partie coupée par un menu n'avance plus : la fenêtre perdue finit ainsi. */
	static constexpr float PlayMaxS = 60.f;

	EBSOpeningStep Step = EBSOpeningStep::Home;
	float Total = 0.f;
	float InStep = 0.f;
	float Shown = 0.f;
	float JudgedBefore = 0.f;
	/** Étape où l'essai s'est arrêté faute de réponse. */
	EBSOpeningStep Missed = EBSOpeningStep::Done;
	void Enter(EBSOpeningStep Next);
};
