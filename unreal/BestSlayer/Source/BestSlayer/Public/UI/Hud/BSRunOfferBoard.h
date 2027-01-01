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
	/** Fond peint derrière l'emblème, teinté à la rareté ; vide : fond uni. */
	FString Ground;
	TArray<FBSRunHudPreview> Previews;
	/** « Puissance 2/3 → Bourreau » ; vide : l'objet ne sert aucune transformation. */
	FString Progress;
	/** Ce que cette transformation changera à l'écran : « Ton 3e coup explose. ». */
	FString Look;
	FBSMenuColor ProgressColor;
	/** Carte croisée : ses deux familles, « Puissance  +  Armure ». */
	FString Families;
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
	/** La carte prise était face cachée : le voile tient tant qu'elle se lit. */
	bool bReveal = false;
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
	/** Carte prise face cachée : le temps de lire ce qu'on a gagné, sortie comprise. Un appui passe, une fois ce premier instant écoulé. */
	inline constexpr float RevealS = 1.5f;
	inline constexpr float RevealSkipAfterS = 0.25f;

	/** Avancée de la sortie (0 à 1) à cet âge. Révélée, la carte prise tient seule à l'écran, pleine, avant de partir comme les autres. */
	BESTSLAYER_API float ExitShare(float Age, bool bReveal);
	inline float ExitLength(bool bReveal) { return bReveal ? RevealS : ExitS; }
	/** Âge après un appui : saute à la fin de la lecture, sinon inchangé. */
	BESTSLAYER_API float SkipReveal(float Age, bool bReveal);
	/** La carte prise était face cachée : elle doit se lire avant de partir. */
	BESTSLAYER_API bool IsReveal(const TArray<FBSRunOfferExtra>& Extras, int32 Chosen, bool bBoss);

	/** Identifiant de rareté des données (« super_rare »). */
	BESTSLAYER_API FString RarityId(EBSRarity Rarity);
	/** Place d'une carte sur un écran de cette largeur (base 1080 de haut). */
	BESTSLAYER_API FBSMenuRect CardRect(float Width, int32 Index, int32 Count, float Lift = 0.f);
	BESTSLAYER_API FBSMenuRect RerollRect(float Width);
	/** Carte sans ses mots, pour un autre comptoir (étal du Marchand) : fond, image peinte haute de ArtTall, mot de rareté et ses crans, bords. Aim : 0 à 1. */
	BESTSLAYER_API void PaintBlank(IBSMenuCanvas& C, const FBSMenuRect& R, float ArtTall, EBSRarity Rarity, const FString& Emblem, float Aim, float Clock);
	/** Les cartes seules, sans voile, titre ni relance (tutoriel) ; vrai si la carte visée n'a pas tout pu dire. */
	BESTSLAYER_API bool PaintCards(IBSMenuCanvas& C, const FBSRunOfferView& V);
	BESTSLAYER_API void Paint(IBSMenuCanvas& C, const FBSRunOfferView& V);
}
