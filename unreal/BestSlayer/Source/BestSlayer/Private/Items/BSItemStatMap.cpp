#include "Items/BSItemStatMap.h"

#include "BSItemsJson.h"

#include <cmath>

bool FBSItemStatMap::Load(const FBSFlatJson& StatsJson, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	const FString Section = TEXT("item_stat_map");
	Targets.Reset();
	FString Key;
	FString Field;
	for (const FBSFlatJson::FEntry& E : StatsJson.Entries)
	{
		if (E.bIsNumber || !BSItemsJson::Child(E.Key, Section, Key, Field))
		{
			continue;
		}
		if (Targets.IsEmpty() || !(Targets.Last().Key == Key))
		{
			Targets.AddDefaulted_GetRef().Key = Key;
		}
		if (Field == TEXT("stat"))
		{
			Targets.Last().Stat = E.Text;
		}
		else if (Field == TEXT("layer") && !FBSHeroStats::ParseLayer(E.Text, Targets.Last().Layer))
		{
			OutErrors.Add(FString(TEXT("stats.json > ")) + E.Key + TEXT(" : couche inconnue"));
		}
	}
	if (Targets.IsEmpty())
	{
		OutErrors.Add(TEXT("stats.json > item_stat_map : section absente"));
	}
	return OutErrors.Num() == Before;
}

const FBSItemStatTarget* FBSItemStatMap::Find(const FString& Key) const
{
	for (const FBSItemStatTarget& T : Targets)
	{
		if (T.Key == Key) { return &T; }
	}
	return nullptr;
}

FString FBSItemStatMap::StatOf(const FString& Key) const
{
	const FBSItemStatTarget* T = Find(Key);
	return T ? T->Stat : Key;
}

int32 FBSItemStatMap::Apply(FBSHeroStats& Stats, const TArray<FBSItemStat>& ItemStats, const FString& Source, int32 Times,
	TArray<FString>* OutUnknown) const
{
	int32 Applied = 0;
	for (const FBSItemStat& S : ItemStats)
	{
		const FBSItemStatTarget* T = Find(S.Key);
		const double Total = T && T->Layer == EBSStatLayer::Mult ? std::pow(S.Value, Times) : S.Value * Times;
		if (T && Stats.AddModifier(T->Stat, T->Layer, static_cast<float>(Total), Source))
		{
			++Applied;
		}
		else if (OutUnknown)
		{
			OutUnknown->Add(S.Key);
		}
	}
	return Applied;
}

bool FBSItemStatMap::HasSource(const FBSHeroStats& Stats, const TArray<FBSItemStat>& ItemStats, const FString& Source) const
{
	for (const FBSItemStat& S : ItemStats)
	{
		const FBSItemStatTarget* T = Find(S.Key);
		const FBSStatValue* Value = T ? Stats.Find(T->Stat) : nullptr;
		if (Value == nullptr) { continue; }
		for (const FBSStatValue::FMod& M : Value->Mods)
		{
			if (M.Source == Source) { return true; }
		}
	}
	return false;
}

float FBSItemStatMap::HealthAfterMaxChange(float Current, float OldMax, float NewMax)
{
	const float Result = NewMax > OldMax ? Current + (NewMax - OldMax) : FMath::Min(Current, NewMax);
	return FMath::Max(Result, 1.f);
}
