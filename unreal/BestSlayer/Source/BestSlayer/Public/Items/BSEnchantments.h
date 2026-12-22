#pragma once

#include "CoreMinimal.h"
#include "Progression/BSGameRng.h"
#include "Progression/BSItemCatalog.h"
#include "Progression/BSWallet.h"

class FBSFlatJson;

/**
 * Renfort des pouvoirs (GDD Artisanat d'objets n° 19, R3 et F3), porté de `src/gameplay/items/enchantments.gd`. Un
 * pouvoir détenu reçoit UN bonus : ceux de sa famille, sinon des propositions tirées dans la réserve commune (flux
 * « craft:<emplacement> »). Règles pures : l'état (bonus posés, propositions gardées) vit dans FBSWeaponForge.
 */
struct BESTSLAYER_API FBSEnchantDef
{
	FString Id;
	FString Label;
	FString Desc;
	TArray<FBSItemStat> Stats;
	int32 Weight = 1;
};

class BESTSLAYER_API FBSEnchantments
{
public:
	struct FFamily
	{
		FString Id;
		TArray<FString> Choices;
	};

	bool Load(const FBSFlatJson& ForgeJson, TArray<FString>& OutErrors);

	TArray<FBSEnchantDef> List;
	TArray<FFamily> Families;
	/** Réserve des pouvoirs sans famille (augments de kit, Uniques). */
	TArray<FString> Fallback;
	TArray<FBSResourceAmount> Cost;
	/** Facteur par rareté ; vide dans les données livrées : même force à toutes les raretés. */
	TArray<FBSItemStat> RarityPower;
	int32 Choices = 0;

	const FBSEnchantDef* Find(const FString& Id) const;
	/** Stats posées sur le héros pour un pouvoir de cette rareté. */
	TArray<FBSItemStat> StatsFor(const FString& EnchantId, const FString& Rarity) const;
	/** Propositions d'un pouvoir : celles de sa famille (aucun tirage), sinon Choices bonus distincts tirés dans Fallback. */
	TArray<FString> Draw(FBSGameRng& Rng, const FString& Family) const;
	/** Propositions fixes d'une famille ; vide si elle n'en a pas. */
	TArray<FString> FamilyChoices(const FString& Family) const;

	/** Source des modificateurs d'un bonus : « enchant:<objet> ». */
	static FString Source(const FString& ItemId) { return FString(TEXT("enchant:")) + ItemId; }
};
