#include "Items/BSItemBudget.h"

#include "BSItemsJson.h"

#include <cmath>

namespace BSItemBudgetRules
{
	/** GDD F3 : un malus ne rend que la moitié de sa valeur ; un point en couche mult coûte 1,5 fois une unité. */
	constexpr double PenaltyShare = 0.5;
	constexpr double MultCost = 1.5;
	/** Unité de repli d'une clé mult sans unité (item_budget.gd > mult_for_points). */
	constexpr double DefaultUnit = 0.15;
	constexpr double Slack = 0.0001;

	FString BaseStat(const FString& Key)
	{
		return Key.EndsWith(TEXT("_x")) ? Key.Mid(0, Key.Len() - 2) : Key;
	}

	double Sign(double V) { return V > 0.0 ? 1.0 : (V < 0.0 ? -1.0 : 0.0); }
}

bool FBSItemBudget::Load(const FBSFlatJson& LootItems, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	Units = BSItemsJson::Numbers(LootItems, TEXT("budget.unit"));
	EffectPoints = BSItemsJson::Numbers(LootItems, TEXT("budget.effect_points"));
	RarityPoints = BSItemsJson::Numbers(LootItems, TEXT("budget.rarity_points"));
	Exempt = LootItems.Texts(TEXT("budget.exempt"));
	Tolerance = BSItemsJson::Num(LootItems, TEXT("loot_items.json"), TEXT("budget.tolerance"), OutErrors);
	if (Units.IsEmpty()) { OutErrors.Add(TEXT("loot_items.json > budget.unit : section absente")); }
	if (RarityPoints.IsEmpty()) { OutErrors.Add(TEXT("loot_items.json > budget.rarity_points : section absente")); }
	for (const FBSItemStat& U : Units)
	{
		if (U.Value == 0.0) { OutErrors.Add(FString(TEXT("loot_items.json > budget.unit.")) + U.Key + TEXT(" : unité nulle")); }
	}
	return OutErrors.Num() == Before;
}

double FBSItemBudget::StatPoints(const FString& Key, double Value) const
{
	using namespace BSItemBudgetRules;
	FString Base = BaseStat(Key);
	if (Base == TEXT("max_health") && BSItemsJson::FindStat(Units, Base) == nullptr)
	{
		Base = TEXT("max_health_add");
	}
	const FBSItemStat* BaseUnit = BSItemsJson::FindStat(Units, Base);
	if (BaseUnit == nullptr)
	{
		return 0.0;
	}
	const double Unit = BSItemsJson::ValueOr(Units, Key, BaseUnit->Value);
	if (Unit == 0.0)
	{
		return 0.0;
	}
	// Une recharge × 0,8 est un gain : l'unité négative retourne le signe
	const double P = Key.EndsWith(TEXT("_x")) ? MultCost * (Value - 1.0) * Sign(Unit) / std::fabs(Unit) : Value / Unit;
	return P >= 0.0 ? P : P * PenaltyShare;
}

double FBSItemBudget::Points(const FBSItemDef& Item) const
{
	double Total = 0.0;
	for (const FBSItemStat& S : Item.Stats)
	{
		Total += StatPoints(S.Key, S.Value);
	}
	return Item.Special.IsEmpty() ? Total : Total + BSItemsJson::ValueOr(EffectPoints, Item.Special, 0.0);
}

double FBSItemBudget::Target(const FString& Rarity) const
{
	return BSItemsJson::ValueOr(RarityPoints, Rarity, 0.0);
}

double FBSItemBudget::Deviation(const FBSItemDef& Item) const
{
	const double Wanted = Target(Item.Rarity);
	if (Wanted <= 0.0)
	{
		return 0.0;
	}
	const double Gap = Points(Item) - Wanted;
	return (Item.IsUnique() ? FMath::Max(0.0, Gap) : std::fabs(Gap)) / Wanted;
}

bool FBSItemBudget::WithinBudget(const FBSItemDef& Item) const
{
	return Exempt.Contains(Item.Id) || Deviation(Item) <= Tolerance + BSItemBudgetRules::Slack;
}

double FBSItemBudget::MultForPoints(const FString& Key, double PointCount) const
{
	using namespace BSItemBudgetRules;
	FString Base = BaseStat(Key);
	if (Base == TEXT("max_health")) { Base = TEXT("max_health_add"); }
	const double Unit = BSItemsJson::ValueOr(Units, Key, BSItemsJson::ValueOr(Units, Base, DefaultUnit));
	return 1.0 + Sign(Unit) * PointCount * std::fabs(Unit) / MultCost;
}
