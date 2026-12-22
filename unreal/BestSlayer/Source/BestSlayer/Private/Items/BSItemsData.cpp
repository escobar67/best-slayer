#include "Items/BSItemsData.h"

#include "BSItemsJson.h"
#include "Hero/Common/BSFlatJson.h"

bool FBSItemsData::Load(const FBSFlatJson& LootItems, const FBSFlatJson& ForgeJson, const FBSFlatJson& StatsJson,
	TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	Catalog.Load(LootItems, OutErrors);
	StatMap.Load(StatsJson, OutErrors);
	Budget.Load(LootItems, OutErrors);
	Uniques.Load(LootItems, Budget, StatMap, Catalog, OutErrors);
	Transformations.Load(LootItems, OutErrors);
	Effects.Load(Catalog, LootItems, OutErrors);
	Forge.Load(ForgeJson, OutErrors);
	PickupFx.Reset();
	const FString File = TEXT("loot_items.json");
	for (const FString& Rarity : BSItemsJson::Children(LootItems, TEXT("pickup_fx")))
	{
		const FString Key = FString(TEXT("pickup_fx.")) + Rarity;
		FBSItemPickupFx Fx;
		Fx.Rarity = Rarity;
		if (!LootItems.Text(Key + TEXT(".sound"), Fx.Sound)) { continue; }   // réglages du texte, pas une rareté
		Fx.Ring = static_cast<float>(BSItemsJson::Num(LootItems, File, Key + TEXT(".ring"), OutErrors));
		Fx.Pillar = static_cast<float>(BSItemsJson::Num(LootItems, File, Key + TEXT(".pillar"), OutErrors));
		Fx.Seconds = static_cast<float>(BSItemsJson::Num(LootItems, File, Key + TEXT(".seconds"), OutErrors));
		PickupFx.Add(Fx);
	}
	return OutErrors.Num() == Before;
}

const FBSItemPickupFx* FBSItemsData::FindPickupFx(const FString& Rarity) const
{
	for (const FBSItemPickupFx& Fx : PickupFx)
	{
		if (Fx.Rarity == Rarity) { return &Fx; }
	}
	return nullptr;
}
