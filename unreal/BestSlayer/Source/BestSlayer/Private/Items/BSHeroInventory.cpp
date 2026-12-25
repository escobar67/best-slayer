#include "Items/BSHeroInventory.h"

int32 FBSItemSpecials::Count(const FString& Special) const
{
	return FMath::Max(Entries.Count(Special), 0);
}

void FBSItemSpecials::Drop(const FString& Special)
{
	if (Special.IsEmpty()) { return; }
	Entries.Add(Special);
	for (FBSInventory::FEntry& Entry : Entries.Entries)
	{
		if (Entry.Id == Special) { Entry.Count -= 2; }
	}
}

void FBSItemSpecials::Add(const FString& Special)
{
	if (!Special.IsEmpty()) { Entries.Add(Special); }
}

void FBSHeroInventory::Configure(const FBSItemStatMap& InStatMap, const FBSTransformations& InTransformations, const FString& InHeroId)
{
	StatMap = &InStatMap;
	Rules = &InTransformations;
	Hero = InHeroId;
}

FBSItemPickup FBSHeroInventory::Add(const FBSItemDef& Item, FBSHeroStats& Stats, bool bItemStatsApplied)
{
	FBSItemPickup Out;
	if (StatMap == nullptr || Rules == nullptr || !Item.IsValid())
	{
		return Out;
	}
	PickedItems.Add(Item);
	Inventory.Add(Item.Id);
	if (!bItemStatsApplied) { Out.AppliedModifiers = StatMap->Apply(Stats, Item.Stats, Source(Item.Id), 1, &Out.UnknownStats); }
	Effects.Add(Item.Special);
	Out.Gained = Rules->NewlyReached(PickedItems, Hero, Gained);
	for (const FBSTransformationDef& T : Out.Gained)
	{
		Gained.Add(T.Id);
		StatMap->Apply(Stats, T.Stats, T.Source(), 1, &Out.UnknownStats);
		Effects.Add(T.Special);
		Scale *= T.Scale;
	}
	return Out;
}

void FBSHeroInventory::Clear(FBSHeroStats& Stats)
{
	for (const FBSInventory::FEntry& E : Inventory.Entries)
	{
		Stats.RemoveSource(Source(E.Id));
	}
	for (const FString& Id : Gained)
	{
		const FBSTransformationDef* T = Rules ? Rules->Find(Id) : nullptr;
		if (T) { Stats.RemoveSource(T->Source()); }
	}
	PickedItems.Reset();
	Inventory.Reset();
	Effects.Reset();
	Gained.Reset();
	Scale = 1.f;
}

void FBSHeroInventory::Restore(const TArray<FBSItemDef>& Items, FBSHeroStats& Stats)
{
	// Copie : Items peut être la liste de cet inventaire, que Clear vide
	const TArray<FBSItemDef> Saved = Items;
	Clear(Stats);
	for (const FBSItemDef& Item : Saved)
	{
		Add(Item, Stats);
	}
}

const FBSItemDef* FBSHeroInventory::Owned(const FString& ItemId) const
{
	for (int32 i = PickedItems.Num() - 1; i >= 0; --i)
	{
		if (PickedItems[i].Id == ItemId) { return &PickedItems[i]; }
	}
	return nullptr;
}

FBSTransformationProgress FBSHeroInventory::CardProgress(const FBSItemDef& Item) const
{
	return Rules ? Rules->CardProgress(PickedItems, Hero, Item) : FBSTransformationProgress();
}
