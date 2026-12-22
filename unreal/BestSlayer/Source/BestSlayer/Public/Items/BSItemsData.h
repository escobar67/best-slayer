#pragma once

#include "CoreMinimal.h"
#include "Items/BSItemBudget.h"
#include "Items/BSItemEffects.h"
#include "Items/BSItemStatMap.h"
#include "Items/BSTransformations.h"
#include "Items/BSUniqueGenerator.h"
#include "Items/BSWeaponForge.h"
#include "Progression/BSItemCatalog.h"

/** Retour visuel et sonore à la prise d'un objet, par rareté (`loot_items.json > pickup_fx`, GDD Objets R12). */
struct BESTSLAYER_API FBSItemPickupFx
{
	FString Rarity;
	/** Rayon de l'anneau et hauteur du pilier (m) ; pilier 0 = aucun. */
	float Ring = 0.f;
	float Pillar = 0.f;
	float Seconds = 0.f;
	FString Sound;
};

/**
 * Toutes les données d'Items/ chargées d'un coup : `loot_items.json`, `forge.json` et `stats.json` aplatis. À garder une
 * fois pour la partie : inventaires, forges et effets des joueurs pointent dedans.
 *
 * Exemple :
 *   FBSItemsData Data;
 *   if (!Data.Load(Loot, Forge, Stats, Errors)) { … Errors nomme chaque clé fautive … }
 *   Inventory.Configure(Data.StatMap, Data.Transformations, TEXT("fantassin"));
 *   FBSWeaponForge Forge(Data.Forge, Data.StatMap, Wallet);
 *   FBSItemEffects Effects(Host, Data.Effects, Inventory.Specials());
 */
struct BESTSLAYER_API FBSItemsData
{
	FBSItemCatalog Catalog;
	FBSItemStatMap StatMap;
	FBSItemBudget Budget;
	FBSUniqueGenerator Uniques;
	FBSTransformations Transformations;
	FBSItemEffectsConfig Effects;
	FBSForgeConfig Forge;
	TArray<FBSItemPickupFx> PickupFx;

	/** Retour de prise de cette rareté ; nullptr si elle est inconnue. */
	const FBSItemPickupFx* FindPickupFx(const FString& Rarity) const;
	/** Faux si une donnée manque ; chaque erreur nomme « fichier > clé ». */
	bool Load(const FBSFlatJson& LootItems, const FBSFlatJson& ForgeJson, const FBSFlatJson& StatsJson, TArray<FString>& OutErrors);
};
