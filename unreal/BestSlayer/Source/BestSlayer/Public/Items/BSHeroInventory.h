#pragma once

#include "CoreMinimal.h"
#include "Items/BSItemStatMap.h"
#include "Items/BSTransformations.h"
#include "Progression/BSItemCatalog.h"

/** Compteurs d'effets spéciaux d'un héros (« kill_burst » × 2), objets et transformations confondus. */
class BESTSLAYER_API FBSItemSpecials
{
public:
	/** Exemplaires de l'effet ; 0 s'il n'est pas porté. */
	int32 Count(const FString& Special) const;
	/** Ajoute un exemplaire ; un nom vide est ignoré. */
	void Add(const FString& Special);
	/** Retire un exemplaire, même avant qu'il arrive (objet brûlé puis rejoué) : le compte se rattrape. */
	void Drop(const FString& Special);
	void Reset() { Entries.Reset(); }

private:
	FBSInventory Entries;
};

/** Ce que la prise d'un objet a changé : la présentation (éclat, bannière, son) lit ce résultat et FBSItemsData::FindPickupFx. */
struct BESTSLAYER_API FBSItemPickup
{
	/** Transformations gagnées par cette prise, dans l'ordre. */
	TArray<FBSTransformationDef> Gained;
	/** Clés de stats absentes de `item_stat_map` (erreur de données). */
	TArray<FString> UnknownStats;
	/** Modificateurs posés par l'objet lui-même. */
	int32 AppliedModifiers = 0;
};

/**
 * Objets d'un héros pendant une partie (GDD Objets & raretés R14, R15), portés de `src/gameplay/player/hero_items.gd` :
 * inventaire, stats posées sous « item:<id> », effets spéciaux et transformations de build. Logique pure.
 *
 * Après chaque prise, l'appelant recalcule ce qui dépend des stats : PV max (FBSItemStatMap::HealthAfterMaxChange) et
 * croissants de Sévère.
 */
class BESTSLAYER_API FBSHeroInventory
{
public:
	/** Les réglages doivent vivre plus longtemps que l'inventaire (données de la partie, FBSItemsData). */
	void Configure(const FBSItemStatMap& InStatMap, const FBSTransformations& InTransformations, const FString& InHeroId);

	/**
	 * Prend un objet : stats, effet spécial, puis transformations atteintes. bItemStatsApplied : les stats de l'objet sont
	 * déjà posées sous « item:<id> » (FBSRunProgression le fait avant Events.ItemTaken) ; seules celles des
	 * transformations sont alors ajoutées.
	 */
	FBSItemPickup Add(const FBSItemDef& Item, FBSHeroStats& Stats, bool bItemStatsApplied = false);
	/** Retire tout ce que cet inventaire a posé sur Stats et le vide (nouvelle partie). */
	void Clear(FBSHeroStats& Stats);
	/** Reprise d'une partie suspendue : repart de zéro et reprend les objets dans l'ordre. Repose aussi les stats
	 * « item: » : à appeler après la reprise de Progression/, jamais avant. */
	void Restore(const TArray<FBSItemDef>& Items, FBSHeroStats& Stats);

	const TArray<FBSItemDef>& Picked() const { return PickedItems; }
	const FBSInventory& Counts() const { return Inventory; }
	const FBSItemSpecials& Specials() const { return Effects; }
	/** Identifiants des transformations gagnées, dans l'ordre. */
	const TArray<FString>& Transformations() const { return Gained; }
	const FString& HeroId() const { return Hero; }
	/** Taille du corps due aux transformations (1 = normale). */
	float BodyScale() const { return Scale; }

	/** Dernier exemplaire pris de l'objet ; nullptr s'il n'est pas détenu. */
	const FBSItemDef* Owned(const FString& ItemId) const;
	/** Progression à écrire sur une carte d'offre. */
	FBSTransformationProgress CardProgress(const FBSItemDef& Item) const;

	/** Source des modificateurs d'un objet : « item:<id> ». */
	static FString Source(const FString& ItemId) { return FString(TEXT("item:")) + ItemId; }

private:
	const FBSItemStatMap* StatMap = nullptr;
	const FBSTransformations* Rules = nullptr;
	FString Hero;
	TArray<FBSItemDef> PickedItems;
	FBSInventory Inventory;
	FBSItemSpecials Effects;
	TArray<FString> Gained;
	float Scale = 1.f;
};
