#pragma once

#include "CoreMinimal.h"
#include "UI/BSOfferModels.h"
#include "UI/Hud/BSRunHudStats.h"
#include "UI/Menus/BSMenuCanvas.h"

/**
 * Dessin de l'écran des cartes, SANS moteur (levelup_ui.gd, levelup_card.gd) : emblème peint, effet en clair, valeurs
 * avant et après, transformation en cours, relance. UBSOfferScreenWidget tient l'état et les entrées, puis l'appelle.
 */

/** Ce que la partie ajoute à une carte. */
struct FBSRunOfferExtra
{
	FString Emblem;
	TArray<FBSRunHudPreview> Previews;
	/** « Puissance 2/3 → Bourreau » ; vide : l'objet ne sert aucune transformation. */
	FString Progress;
	FBSMenuColor ProgressColor;
	/** Cette carte achève la transformation. */
	bool bCompletes = false;
	/** Ouverte au Foyer depuis peu, jamais prise encore. */
	bool bNew = false;
	/** Épreuve « Face cachée » : seule sa rareté se voit. Sans effet sur la récompense d'un boss. */
	bool bFaceDown = false;
};

struct FBSRunOfferView
{
	TArray<FBSOfferCard> Cards;
	/** Même ordre que Cards ; peut manquer (aperçu sans partie). */
	TArray<FBSRunOfferExtra> Extras;
	bool bBoss = false;
	int32 Level = 1;
	int32 BatchIndex = 1;
	int32 BatchTotal = 0;
	int32 Selected = 0;
	/** Lévitation lissée de chaque carte (0 à 1). */
	TArray<float> Lift;
	float Clock = 0.f;
	float Scrim = 1.f;
	/** Temps depuis l'arrivée des cartes, et depuis l'ouverture de l'écran (s). */
	float SinceCards = 10.f;
	float SinceOpen = 10.f;
	bool bUnlocked = true;
	float LockShare = 1.f;
	/** Le joueur a appuyé pendant le verrou. */
	bool bPressedLocked = false;
	bool bPad = false;
	/** Sortie après un choix : 0 à 1 ; négatif : pas de sortie. */
	float Exit = -1.f;
	int32 Chosen = -1;
	/** Encore des offres après celle-ci : le voile reste. */
	int32 Waiting = 0;
	int32 RefusedIndex = -1;
	float RefusedAge = 100.f;
	/** Relances restantes ; −1 : pas de relance ici. */
	int32 Rerolls = -1;
	bool bRerollHover = false;
	float RerollDeniedAge = 100.f;
	bool bReduceMotion = false;
	bool bPhotosensitive = false;
};

namespace BSRunOfferBoard
{
	inline constexpr float CardW = 340.f;
	inline constexpr float CardH = 616.f;
	inline constexpr float CardTop = 214.f;
	/** Entrée des cartes : chacune 0,07 s après la précédente, en 0,28 s ; sortie en 0,32 s. */
	inline constexpr float StaggerS = 0.07f;
	inline constexpr float AppearS = 0.28f;
	inline constexpr float ExitS = 0.32f;
	inline constexpr float DeniedS = 0.8f;

	/** Identifiant de rareté des données (« super_rare »). */
	BESTSLAYER_API FString RarityId(EBSRarity Rarity);
	/** Place d'une carte sur un écran de cette largeur (base 1080 de haut). */
	BESTSLAYER_API FBSMenuRect CardRect(float Width, int32 Index, int32 Count, float Lift = 0.f);
	BESTSLAYER_API FBSMenuRect RerollRect(float Width);
	BESTSLAYER_API void Paint(IBSMenuCanvas& C, const FBSRunOfferView& V);
}
