#include "Net/BSNetMotion.h"

#include "Hero/Common/BSHeroStats.h"

bool BSNetMotion::IsKitItem(const FString& Source)
{
	// Même règle que UBSMatchHeroRig::SyncStats : un Unique (« item:unique:… ») et une carte du Débordement (« …_pvp ») ne sont pas dans loot_items.json
	return Source.StartsWith(TEXT("item:")) && !Source.StartsWith(TEXT("item:unique:")) && !Source.EndsWith(TEXT("_pvp"));
}

namespace BSNetMotionImpl
{
	constexpr int32 PackStep = 100000;
	constexpr float PackUnits = 1000.f;
}

int32 BSNetMotion::Pack(int32 Index, float Value)
{
	return Index * BSNetMotionImpl::PackStep + FMath::Clamp(FMath::RoundToInt(Value * BSNetMotionImpl::PackUnits), 1, BSNetMotionImpl::PackStep - 1);
}

bool BSNetMotion::Unpack(int32 Packed, int32 Count, int32& OutIndex, float& OutValue)
{
	const int32 Units = Packed > 0 ? Packed % BSNetMotionImpl::PackStep : 0;
	const int32 Index = Packed > 0 ? Packed / BSNetMotionImpl::PackStep : -1;
	if (Index < 0 || Index >= Count || Units <= 0)
	{
		return false;
	}
	OutIndex = Index;
	OutValue = static_cast<float>(Units) / BSNetMotionImpl::PackUnits;
	return true;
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

FVector FBSNetShownBody::Between(double Alpha) const
{
	return Before + (Exact - Before) * FMath::Clamp(Alpha, 0.0, 1.0);
}

FVector FBSNetShownBody::Push(const FVector& Now) const
{
	const FVector Drift = Now - Shown;
	return bShown && !Drift.IsNearlyZero(SlackCm) ? Drift : FVector::ZeroVector;
}
