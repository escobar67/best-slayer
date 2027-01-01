#pragma once

#include "CoreMinimal.h"
#include "Progression/BSItemCatalog.h"

#include <functional>

class FBSFlatJson;
class FBSGameRng;
class FBSHeroStats;
class FBSRngStreams;

/**
 * Tirage des cartes d'amélioration (GDD Objets & raretés F1, F2, F2 bis, F6, R9, R13), porté de
 * `src/gameplay/items/loot_offer.gd` et `item_database.gd > roll_choices`. Logique pure : même graine, mêmes cartes que
 * le jeu Godot (offres entières comparées, BSProgressionGolden.h).
 */

/** Réglages des offres (`progression.json`). */
struct BESTSLAYER_API FBSOfferTuning
{
	int32 ChoicesPerLevel = 3;
	/** Chance qu'une offre sans augment de kit en reçoive un. */
	double KitOfferChance = 0.0;
	/** Offres de suite sans carte rare avant la protection contre la malchance ; 0 = désactivée. */
	int32 PityAfterOffers = 0;
	int32 RerollsPerGame = 3;
	/** À partir de ce niveau, chaque offre a au moins une carte qui change la façon de jouer ; 0 = jamais. */
	int32 TurningFromLevel = 0;

	bool Load(const FBSFlatJson& Progression, TArray<FString>& OutErrors);
};

/** Ce qu'il faut savoir du joueur pour lui tirer une offre. */
struct BESTSLAYER_API FBSOfferRequest
{
	int32 Slot = 1;
	FString HeroId;
	FBSInventory Inventory;
	/** Chance du héros (stat « luck », 0 à 1). */
	double Luck = 0.0;
	int32 Count = 3;
	/** Rareté minimale : « epique » pour une récompense de boss, vide sinon. */
	FString MinRarity;
	/** Clés de stats sans effet pour ce héros (BSLootOffer::CappedKitStats). */
	TArray<FString> ExcludedStats;
	/** Cartes que le joueur n'a pas encore ouvertes au Foyer. */
	TArray<FString> LockedItems;
	int32 PityMisses = 0;
	/** Au moins une carte à effet dans l'offre (FBSOfferTuning::TurningFromLevel). */
	bool bTurning = false;
	/** Relance ou carte de remplacement : flux « loot_reroll », sans décaler les offres suivantes. */
	bool bReroll = false;
};

/** Contexte donné au générateur d'Uniques (Items/). */
struct BESTSLAYER_API FBSUniqueRequest
{
	int32 Slot = 1;
	/** Numéro de l'Unique dans la partie, à partir de 1 (id « unique:<emplacement>:<n> »). */
	int32 Number = 1;
	FString HeroId;
	/** Effets réservés à un autre héros. */
	TArray<FString> BlockedEffects;
};

/** Fabrique un Unique dans le flux donné ; ajoute son nom à UsedNames. Fourni par Items/. */
using FBSUniqueMaker = std::function<FBSItemDef(FBSGameRng& Rng, const FBSUniqueRequest& Request, TArray<FString>& UsedNames)>;

namespace BSLootOffer
{
	/** Carte « Unique à fabriquer » pendant le tirage. */
	inline const TCHAR* UniqueSlotId() { return TEXT("__unique__"); }

	/** F1 : poids des 6 raretés (×10) décalés par la Chance, bornée à [0 ; 1]. MinRank : raretés plus basses à 0. */
	BESTSLAYER_API TArray<int32> RarityWeights(const TArray<FBSRarityDef>& Rarities, double Luck, int32 MinRank = 0);

	/** Le joueur a déjà tous les exemplaires permis (max_stacks). */
	BESTSLAYER_API bool IsMaxed(const FBSItemDef& Item, const FBSInventory& Owned);
	/** Indices des objets proposables : ni dans l'offre, ni d'une famille déjà dans l'offre, ni au maximum. */
	BESTSLAYER_API TArray<int32> Available(const TArray<FBSItemDef>& Items, const FBSInventory& Owned, const TArray<FString>& InOffer);

	/** F2 : ids de Count objets distincts (moins si le catalogue est épuisé). Affinity nul : tirage uniforme par rareté. */
	BESTSLAYER_API TArray<FString> Generate(FBSGameRng& Rng, const TArray<int32>& Weights, const TArray<FBSItemDef>& Items,
		const FBSInventory& Owned, int32 Count, const FBSHeroAffinity* Affinity);
	/** F2 bis : met un augment de kit de même rareté à la place d'une carte, avec la probabilité Chance. */
	BESTSLAYER_API TArray<FString> EnsureKitCard(FBSGameRng& Rng, const TArray<FString>& Offer, const TArray<FBSItemDef>& Items,
		const FBSInventory& Owned, double Chance);
	/** Au moins une carte rare ou mieux. */
	BESTSLAYER_API bool HasGoodCard(const TArray<FString>& Offer, const TArray<FBSItemDef>& Items);
	BESTSLAYER_API bool HasGoodCard(const TArray<FBSItemDef>& Cards);
	/** Après Threshold offres sans carte rare (Misses), une carte devient rare ou mieux. Aucun hasard consommé sinon. */
	BESTSLAYER_API TArray<FString> ApplyPity(FBSGameRng& Rng, const TArray<FString>& Offer, const TArray<FBSItemDef>& Items,
		const FBSInventory& Owned, int32 Misses, int32 Threshold);

	/** Retire les cartes croisées dont le joueur ne possède pas encore les deux familles. */
	BESTSLAYER_API void DropUnreadyBlends(TArray<FBSItemDef>& Items, const FBSItemCatalog& Catalog, const FBSInventory& Owned);

	/**
	 * Tirage complet d'une offre dans les flux de la partie (« loot » ou « loot_reroll », et « uniques » du joueur).
	 * Sans générateur, ou à la limite d'Uniques de la partie, la rareté Unique n'est pas tirée et une offre trop courte
	 * est complétée par `fallback_item`. Vide sans autorité ou hors partie.
	 */
	BESTSLAYER_API TArray<FBSItemDef> RollChoices(const FBSItemCatalog& Catalog, const FBSOfferTuning& Tuning, FBSRngStreams& Streams,
		const FBSOfferRequest& Request, const FBSUniqueMaker& MakeUnique);

	/** Carte qui change la façon de jouer : elle porte un effet, pas seulement des pourcentages. */
	BESTSLAYER_API bool ChangesPlay(const FBSItemDef& Item);
	/** Sans carte à effet, la moins rare des cartes ordinaires cède sa place à la moins rare qui en porte un ; tirage sur une copie du flux de l'offre. */
	BESTSLAYER_API TArray<FString> EnsureTurning(FBSGameRng& Rng, const TArray<FString>& Offer, const TArray<FBSItemDef>& Items, const FBSInventory& Owned);

	/**
	 * Clés de stats des augments de kit de HeroId qui n'apporteraient plus rien : la stat visée est à sa borne (plafond
	 * pour un bonus, plancher pour une réduction). StatsJson : `stats.json` aplati (item_stat_map).
	 */
	BESTSLAYER_API TArray<FString> CappedKitStats(const FBSItemCatalog& Catalog, const FString& HeroId, const FBSHeroStats& Stats,
		const FBSFlatJson& StatsJson);
}
