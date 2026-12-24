#pragma once

#include "CoreMinimal.h"

/** Pourquoi le joueur ne tient plus la partie. */
enum class EBSAwayWhy : uint8 { Nothing, Window, Pad };
/** Ce qu'il faut faire tout de suite. Release : lâcher ses touches, la partie en ligne n'attend personne. PadBack : le lui dire. */
enum class EBSAwayAct : uint8 { Nothing, Pause, Release, PadBack };

/**
 * Le joueur a quitté la fenêtre, ou sa manette s'est coupée pendant qu'il s'en servait : en solo la partie se met en pause,
 * en ligne ses touches sont relâchées. Une seule pause par absence : s'il choisit de continuer, elle ne revient pas.
 * Logique pure ; Core/BSAwayGuard lui dit ce que voit Unreal.
 */
struct BESTSLAYER_API FBSAwayRules
{
	struct FNow
	{
		bool bFront = true;
		bool bPadThere = false;
		/** Dernier appareil touché : la manette. */
		bool bOnPad = false;
		bool bOnline = false;
		/** Une partie se joue : ni pause, ni menu, ni fin, ni parvis. */
		bool bFighting = false;
		/** Écran de chargement ou fondu : on attend de voir le jeu pour l'arrêter. */
		bool bVeiled = false;
	};

	EBSAwayAct Update(const FNow& Now);
	/** Raison de la dernière demande, gardée jusqu'à la suivante. */
	EBSAwayWhy Why() const { return Reason; }
	static FString PauseText(EBSAwayWhy Why);
	/** Dit en pleine partie en ligne ; vide pour la fenêtre : il sait bien qu'il l'a quittée. */
	static FString OnlineText(EBSAwayAct Act, EBSAwayWhy Why);

private:
	bool bPadWas = false;
	bool bPadLost = false;
	/** Cette absence a déjà eu sa pause, ou ses touches relâchées. */
	bool bServed = false;
	EBSAwayWhy Reason = EBSAwayWhy::Nothing;
};
