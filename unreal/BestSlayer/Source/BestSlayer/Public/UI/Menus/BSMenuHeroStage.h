#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuCatalog.h"
#include "UI/Menus/BSMenuPage.h"

/**
 * Choix du héros en pied, partagé par l'accueil et le salon en ligne : liste à gauche, portrait au centre, fiche à droite,
 * puis portrait qui glisse à gauche pour laisser la place aux réglages. SANS moteur.
 */
struct FBSMenuHeroStage
{
	const FBSMenuHero* Hero = nullptr;
	/** Héros quitté, sous le nouveau pendant le fondu. */
	const FBSMenuHero* Last = nullptr;
	/** Avancée du fondu entre les deux (0..1). */
	float HeroT = 1.f;
	/** 0 : héros au centre (choix) ; 1 : héros à gauche (réglages). */
	float Slide = 0.f;
};

namespace BSMenuHeroStage
{
	/** Écran plus étroit que 5:3 (4:3, 5:4) : les héros deviennent des vignettes, pour laisser sa place au portrait. */
	inline bool IsNarrow(float Width) { return Width < 1600.f; }
	/** Bord droit de la liste des héros. */
	inline float ListRight(float Width) { return IsNarrow(Width) ? 72.f + 148.f : 72.f + 380.f; }
	inline FBSMenuRect SheetRect(float Width) { return FBSMenuRect{Width - 72.f - 640.f, 0.f, 640.f, 1080.f}; }
	/** Largeur de la colonne de droite des réglages. */
	inline float SetupWidth(float Width) { return FMath::Min(900.f, Width - 640.f); }

	/** Une tuile « hero:<id> » par héros du catalogue. */
	BESTSLAYER_API void BuildTiles(TArray<FBSMenuItem>& Out, const FBSMenuCatalog& Catalog, const FString& Chosen, float Width);
	/** Portrait en pied sur son fond, assombri là où passent les textes. */
	BESTSLAYER_API void PaintArt(IBSMenuCanvas& C, const FBSMenuHeroStage& Stage);
	BESTSLAYER_API void PaintTile(IBSMenuCanvas& C, const FBSMenuItem& Item, const FBSMenuHero& Hero);
	/** Fiche : nom, style, jauges, puis kit ou enchaînements. Swap : avancée du changement de héros. */
	BESTSLAYER_API void PaintSheet(IBSMenuCanvas& C, const FBSMenuRect& R, const FBSMenuHero& Hero, float Swap, bool bCombos, const FBSMenuTexts& Texts, const FBSMenuEnv& Env);
	/** Nom et style posés sous le héros, une fois qu'il a glissé à gauche. */
	BESTSLAYER_API void PaintName(IBSMenuCanvas& C, const FBSMenuHero& Hero);
}
