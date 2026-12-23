#include "Match/BSMatchLoot.h"

#include "Progression/BSRunProgression.h"

bool FBSMatchLoot::Load(const FBSFlatJson& LootItems, const FBSFlatJson& ForgeJson, const FBSFlatJson& StatsJson, TArray<FString>& OutErrors)
{
	bLoaded = Data.Load(LootItems, ForgeJson, StatsJson, OutErrors);
	return bLoaded;
}

void FBSMatchLoot::Begin(FBSRunProgression& Run, const FString& HeroId)
{
	if (!bLoaded)
	{
		return;
	}
	Inventory = FBSHeroInventory();
	Inventory.Configure(Data.StatMap, Data.Transformations, HeroId);
	// Copie : la fabrique peut vivre plus longtemps que cet objet
	const FBSUniqueGenerator Generator = Data.Uniques;
	Run.MakeUnique = [Generator](FBSGameRng& Rng, const FBSUniqueRequest& Ask, TArray<FString>& UsedNames)
	{
		return Generator.Generate(Rng, Ask.Slot, Ask.Number, UsedNames, Ask.HeroId, Ask.BlockedEffects);
	};
}

TArray<FBSTransformationDef> FBSMatchLoot::Take(const FBSItemDef& Item, FBSHeroStats& Stats)
{
	return bLoaded ? Inventory.Add(Item, Stats, true).Gained : TArray<FBSTransformationDef>();
}
