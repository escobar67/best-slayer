#pragma once

#include "CoreMinimal.h"
#include "Progression/BSItemCatalog.h"

class FBSFlatJson;

/**
 * Budget de puissance des objets (GDD Objets & raretés F3, F4), porté de `src/gameplay/items/item_budget.gd`.
 * Couches add et flat : points = valeur / unité. Couche mult (clé « …_x ») : 1,5 × |facteur − 1| / |unité|. Malus comptés
 * à moitié ; un effet spécial a un coût fixe. Calculs en double, comme Godot.
 */
struct BESTSLAYER_API FBSItemBudget
{
	/** Valeur d'un point, par clé de stat (`budget.unit`). */
	TArray<FBSItemStat> Units;
	/** Coût fixe des effets (`budget.effect_points`), dans l'ordre des données. */
	TArray<FBSItemStat> EffectPoints;
	/** Budget visé par rareté (`budget.rarity_points`). */
	TArray<FBSItemStat> RarityPoints;
	/** Objets exemptés du contrôle. */
	TArray<FString> Exempt;
	double Tolerance = 0.0;

	bool Load(const FBSFlatJson& LootItems, TArray<FString>& OutErrors);

	/** Points d'une stat ; 0 si la clé n'a pas d'unité. Exemple : damage_mult 0,15 → 1. */
	double StatPoints(const FString& Key, double Value) const;
	/** Points d'un objet entier (stats et effet). */
	double Points(const FBSItemDef& Item) const;
	double Target(const FString& Rarity) const;
	/** Écart relatif au budget de la rareté ; pour un Unique, seul le dépassement compte. */
	double Deviation(const FBSItemDef& Item) const;
	bool WithinBudget(const FBSItemDef& Item) const;
	/** Facteur mult qui vaut Points pour la clé « …_x » (inverse de StatPoints). */
	double MultForPoints(const FString& Key, double PointCount) const;
};
