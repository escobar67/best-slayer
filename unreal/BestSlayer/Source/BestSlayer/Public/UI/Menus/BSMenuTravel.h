#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuHome.h"

/** Du choix fait à l'accueil à l'adresse de carte qui lance la partie. Logique pure (testée dans le cloud). */
namespace BSMenuTravel
{
	/** Modes de jeu de partie, tels que l'adresse d'une carte les nomme. */
	BESTSLAYER_API const FString& FullGameMode();
	BESTSLAYER_API const FString& MiniGameMode();

	/** La partie courte a son propre mode de jeu ; tous les autres modes se jouent dans la partie complète. */
	BESTSLAYER_API bool IsFullGame(const FBSMenuLaunch& Launch);

	/**
	 * Options d'adresse d'une partie, ex. : `game=/Script/BestSlayer.BSMatchGameMode?BSHero=severe?BSMode=tranche`.
	 * Un champ vide, ou une graine nulle, n'est pas écrit : la partie prend sa valeur par défaut.
	 */
	BESTSLAYER_API FString Options(const FBSMenuLaunch& Launch);

	/** Adresse qui reprend une partie suspendue : héros et arène pour ouvrir la bonne carte, le reste vient de la partie. */
	BESTSLAYER_API FString ResumeOptions(const FBSMenuLaunch& Launch);

	/** Adresse de la partie complète sans héros : elle attend, derrière l'accueil. */
	BESTSLAYER_API FString WaitingOptions();

	/** Adresse de « Cour des Astres Morts » : l'observatoire et l'Astrarique, sans vagues, comme dans Godot. */
	BESTSLAYER_API FString CourtOptions(const FString& Hero);

	/** Adresse du Débordement (2 contre 2) : son mode de jeu ouvre d'abord le salon. */
	BESTSLAYER_API FString VersusOptions();
}
