#include "Progression/BSStatTools.h"

#include "Combat/BSCombatMath.h"
#include "Hero/Common/BSFlatJson.h"

FString BSStatTools::TargetStat(const FBSFlatJson& StatsJson, const FString& ItemKey)
{
	return StatsJson.TextOr(FString(TEXT("item_stat_map.")) + ItemKey + TEXT(".stat"), ItemKey);
}

FBSStatBreakdown BSStatTools::Breakdown(const FBSStatValue& Stat)
{
	FBSStatBreakdown B;
	B.Base = Stat.Def.Base;
	B.Value = Stat.Get();
	B.Mods = Stat.Mods;
	// Tolérance : une somme de float peut finir un cheveu sous la borne (0,1 × 6 < 0,6)
	const float Raw = Stat.Raw();
	B.bAtCap = Raw >= Stat.Def.Max - 1.0e-5f * FMath::Max(1.f, FMath::Abs(Stat.Def.Max));
	B.bAtFloor = Raw <= Stat.Def.Min + 1.0e-5f * FMath::Max(1.f, FMath::Abs(Stat.Def.Min));
	float SumAdd = 0.f;
	for (const FBSStatValue::FMod& M : Stat.Mods)
	{
		if (M.Layer == EBSStatLayer::Add) { SumAdd += M.Value; }
	}
	B.SoftCapDelta = FBSStatValue::SoftCapped(SumAdd, Stat.Def.SoftCap) - SumAdd;
	return B;
}

int32 BSStatTools::ApplyItem(FBSHeroStats& Stats, const FBSFlatJson& StatsJson, const FBSItemDef& Item, const FString& Source,
	TArray<FString>* OutUnknown)
{
	TArray<FString> Keys;
	TArray<float> Values;
	for (const FBSItemStat& S : Item.Stats)
	{
		Keys.Add(S.Key);
		Values.Add(static_cast<float>(S.Value));
	}
	return Stats.ApplyItem(StatsJson, Keys, Values, Source, OutUnknown);
}

TArray<FBSStatDelta> BSStatTools::Preview(const FBSHeroStats& Stats, const FBSFlatJson& StatsJson, const FBSItemDef& Item)
{
	FBSHeroStats Copy = Stats;
	ApplyItem(Copy, StatsJson, Item, TEXT("preview"));
	TArray<FBSStatDelta> Out;
	for (const FBSItemStat& S : Item.Stats)
	{
		FBSStatDelta D;
		D.Stat = TargetStat(StatsJson, S.Key);
		D.Before = Stats.Get(D.Stat);
		D.After = Copy.Get(D.Stat);
		bool bSeen = false;
		for (const FBSStatDelta& Known : Out) { bSeen = bSeen || Known.Stat == D.Stat; }
		if (!bSeen && FMath::Abs(D.After - D.Before) > 1.0e-5f) { Out.Add(D); }
	}
	return Out;
}

float BSStatTools::ArmorReduction(float Armor)
{
	const float A = FMath::Max(Armor, 0.f);
	return FMath::Min(A / (A + BSCombatMath::ArmorK), BSCombatMath::ArmorMax);
}

float BSStatTools::EffectiveHealth(float Health, float Armor)
{
	return Health * (1.f + FMath::Clamp(Armor, 0.f, 150.f) / BSCombatMath::ArmorK);
}

float BSStatTools::ExpectedDamage(float Damage, float CritChance, float CritDamage)
{
	return Damage * (1.f + CritChance * (CritDamage - 1.f));
}

FBSHealthChange BSStatTools::ApplyMaxHealthChange(float Current, float OldMax, float NewMax)
{
	FBSHealthChange R;
	R.Current = FMath::Max(NewMax > OldMax ? Current + (NewMax - OldMax) : FMath::Min(Current, NewMax), 1.f);
	R.Max = NewMax;
	return R;
}

bool FBSTimedModifiers::Add(FBSHeroStats& Stats, const FString& Stat, EBSStatLayer Layer, float Value, const FString& Source, int32 Ticks)
{
	if (Ticks <= 0)
	{
		return false;
	}
	FEntry E;
	E.Source = Source;
	E.Key = Source + TEXT("#") + FString::FromInt(NextId);
	E.Left = Ticks;
	if (!Stats.AddModifier(Stat, Layer, Value, E.Key))
	{
		return false;
	}
	++NextId;
	Entries.Add(E);
	return true;
}

int32 FBSTimedModifiers::Tick(FBSHeroStats& Stats)
{
	for (FEntry& E : Entries)
	{
		if (--E.Left <= 0) { Stats.RemoveSource(E.Key); }
	}
	return Entries.RemoveAll([](const FEntry& E) { return E.Left <= 0; });
}

void FBSTimedModifiers::RemoveSource(FBSHeroStats& Stats, const FString& Source)
{
	for (const FEntry& E : Entries)
	{
		if (E.Source == Source) { Stats.RemoveSource(E.Key); }
	}
	Entries.RemoveAll([&Source](const FEntry& E) { return E.Source == Source; });
}

int32 FBSTimedModifiers::TicksLeft(const FString& Source) const
{
	int32 Left = 0;
	for (const FEntry& E : Entries)
	{
		if (E.Source == Source) { Left = FMath::Max(Left, E.Left); }
	}
	return Left;
}
