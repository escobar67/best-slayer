#include "Net/BSNetMotion.h"

#include "Hero/Common/BSHeroStats.h"

bool BSNetMotion::IsKitItem(const FString& Source)
{
	// Même règle que UBSMatchHeroRig::SyncStats : un Unique (« item:unique:… ») n'est pas dans loot_items.json
	return Source.StartsWith(TEXT("item:")) && !Source.StartsWith(TEXT("item:unique:"));
}

float BSNetMotion::Share(const FBSHeroStats& Stats, const FString& Stat, bool bKitReadsItems)
{
	const FBSStatValue* Value = Stats.Find(Stat);
	if (!Value)
	{
		return 1.f;
	}
	const float Total = Value->Get();
	if (!bKitReadsItems)
	{
		return Total;
	}
	FBSStatValue Own = *Value;
	Own.Mods.RemoveAll([](const FBSStatValue::FMod& M) { return !IsKitItem(M.Source); });
	const float Known = Own.Get();
	return Known > 0.01f ? Total / Known : Total;
}
