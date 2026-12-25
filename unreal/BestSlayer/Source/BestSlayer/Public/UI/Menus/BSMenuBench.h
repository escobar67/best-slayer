#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuCatalog.h"
#include "UI/Menus/BSMenuHearth.h"
#include "UI/Menus/BSMenuPage.h"

class IBSMenuCanvas;

/**
 * Feuille du Banc d'épreuve : les épreuves, leurs poinçons, et ce qu'ils ouvriraient dans le profil de celui qui regarde.
 * Commune à l'accueil (partie solo) et au salon en ligne, où l'hôte coche et où les invités lisent.
 */
struct BESTSLAYER_API FBSMenuBench
{
	FBSMenuBench(const FBSMenuCatalog& InCatalog, const FBSMenuHearth& InHearth, const TArray<FString>& InTaken, const FString& InMode, const FString& InDifficulty)
		: Catalog(InCatalog), Hearth(InHearth), Taken(InTaken), Mode(InMode), Difficulty(InDifficulty) {}

	const FBSMenuCatalog& Catalog;
	const FBSMenuHearth& Hearth;
	const TArray<FString>& Taken;
	const FString& Mode;
	const FString& Difficulty;
	/** Salon en ligne : les textes parlent à l'équipe. */
	bool bTeam = false;
	/** Invité : l'hôte choisit, la feuille se lit. */
	bool bReadOnly = false;

	/** Poinçons cochés, et ceux qui comptent vraiment (une partie courte en garde moins). */
	int32 Count() const;
	int32 Kept() const;
	/** Pourquoi cette épreuve ne changerait rien ; vide : elle compte. */
	FString WhyIdle(const FBSMenuTrial& Trial) const;
	/** « 5 poinçons en jeu », « Sans épreuve ». */
	FString Tally() const;
	/** « Garde rapprochée, Face cachée ». */
	FString Names() const;
	/** Le prochain palier du profil, atteint ou non par ce choix. */
	FString Aim(bool& bReached) const;
	/** Une tuile par épreuve (« trial:id »), puis le bouton « bench.done ». */
	void Build(TArray<FBSMenuItem>& Out, float X, float W) const;
	void Paint(IBSMenuCanvas& C, const FBSMenuPage& Page, float Time) const;
};
