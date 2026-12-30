#pragma once

#include "CoreMinimal.h"
#include "Items/BSHeroInventory.h"
#include "Items/BSItemsData.h"

class FBSRunProgression;

/**
 * Objets d'un héros vus par la partie : fabrique d'Uniques branchée sur les offres, et inventaire qui déclenche les
 * transformations (trois objets d'une famille) et l'Éveil (trois augments différents du héros). Logique pure.
 *
 *   Loot.Load(LootItems, Forge, Stats, Errors) && Loot.Begin(Run, TEXT("severe"));
 *   for (const FBSTransformationDef& T : Loot.Take(Item, *Player.Stats)) { … annonce, aura, effet T.Special … }
 */
class BESTSLAYER_API FBSMatchLoot
{
public:
	/** Faux si une donnée manque ; chaque erreur nomme « fichier > clé ». */
	bool Load(const FBSFlatJson& LootItems, const FBSFlatJson& ForgeJson, const FBSFlatJson& StatsJson, TArray<FString>& OutErrors);
	/** Nouvelle partie : inventaire vide, et Run propose des Uniques. */
	void Begin(FBSRunProgression& Run, const FString& HeroId);
	/**
	 * Objet pris, ses stats déjà posées par FBSRunProgression. Pose celles des transformations atteintes, et les renvoie :
	 * chacune n'est gagnée qu'une fois par partie.
	 */
	TArray<FBSTransformationDef> Take(const FBSItemDef& Item, FBSHeroStats& Stats);
	/** Taille du corps due aux transformations (1 = normale). */
	float BodyScale() const { return Inventory.BodyScale(); }
	const FBSHeroInventory& GetInventory() const { return Inventory; }

	/** Objet absent de loot_items.json (Unique fabriqué) : un kit ne peut pas y relire ses stats. */
	static bool IsForged(const FString& ItemId) { return ItemId.StartsWith(TEXT("unique:")) || ItemId.EndsWith(TEXT("_pvp")); }

private:
	FBSItemsData Data;
	FBSHeroInventory Inventory;
	bool bLoaded = false;
};
