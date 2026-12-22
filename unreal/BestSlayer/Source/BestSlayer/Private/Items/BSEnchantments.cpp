#include "Items/BSEnchantments.h"

#include "BSItemsJson.h"

bool FBSEnchantments::Load(const FBSFlatJson& ForgeJson, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	const FString File = TEXT("forge.json");
	List.Reset();
	Families.Reset();
	Cost.Reset();
	for (const FString& Id : BSItemsJson::Children(ForgeJson, TEXT("enchant.list")))
	{
		const FString Root = FString(TEXT("enchant.list.")) + Id + TEXT(".");
		FBSEnchantDef D;
		D.Id = Id;
		D.Label = ForgeJson.TextOr(Root + TEXT("label"), Id);
		D.Desc = ForgeJson.TextOr(Root + TEXT("desc"), FString());
		D.Stats = BSItemsJson::Numbers(ForgeJson, Root + TEXT("stats"));
		D.Weight = ForgeJson.IntOr(Root + TEXT("weight"), 1);
		List.Add(D);
	}
	if (List.IsEmpty()) { OutErrors.Add(TEXT("forge.json > enchant.list : section absente")); }
	for (const FString& Id : BSItemsJson::Children(ForgeJson, TEXT("enchant.families")))
	{
		FFamily F;
		F.Id = Id;
		for (const FString& Choice : ForgeJson.Texts(FString(TEXT("enchant.families.")) + Id))
		{
			if (Find(Choice) == nullptr) { OutErrors.Add(FString(TEXT("forge.json > enchant.families : bonus inconnu ")) + Choice); }
			else if (!F.Choices.Contains(Choice)) { F.Choices.Add(Choice); }
		}
		Families.Add(F);
	}
	Fallback = BSItemsJson::Texts(ForgeJson, File, TEXT("enchant.fallback"), OutErrors);
	Choices = BSItemsJson::Int(ForgeJson, File, TEXT("enchant.choices"), OutErrors);
	RarityPower = BSItemsJson::Numbers(ForgeJson, TEXT("enchant.rarity_power"));
	for (const FBSItemStat& C : BSItemsJson::Numbers(ForgeJson, TEXT("enchant.cost")))
	{
		if (C.Value >= 1.0) { BSResources::Add(Cost, C.Key, static_cast<int32>(C.Value)); }
	}
	return OutErrors.Num() == Before;
}

const FBSEnchantDef* FBSEnchantments::Find(const FString& Id) const
{
	for (const FBSEnchantDef& D : List)
	{
		if (D.Id == Id) { return &D; }
	}
	return nullptr;
}

TArray<FBSItemStat> FBSEnchantments::StatsFor(const FString& EnchantId, const FString& Rarity) const
{
	TArray<FBSItemStat> Out;
	const double Power = BSItemsJson::ValueOr(RarityPower, Rarity, 1.0);
	if (const FBSEnchantDef* D = Find(EnchantId))
	{
		Out = D->Stats;
		for (FBSItemStat& S : Out) { S.Value *= Power; }
	}
	return Out;
}

TArray<FString> FBSEnchantments::FamilyChoices(const FString& Family) const
{
	for (const FFamily& F : Families)
	{
		if (F.Id == Family) { return F.Choices; }
	}
	return TArray<FString>();
}

TArray<FString> FBSEnchantments::Draw(FBSGameRng& Rng, const FString& Family) const
{
	TArray<FString> Out = FamilyChoices(Family);
	if (!Out.IsEmpty())
	{
		return Out;
	}
	TArray<FBSWeighted> Pool;
	for (const FString& Id : Fallback)
	{
		if (const FBSEnchantDef* D = Find(Id))
		{
			FBSWeighted W;
			W.Id = Id;
			W.Weight = D->Weight;
			Pool.Add(W);
		}
	}
	while (Out.Num() < Choices && !Pool.IsEmpty())
	{
		const int32 Index = Rng.PickWeighted(Pool);
		if (Index < 0) { break; }
		const FString Id = Pool[Index].Id;
		Out.Add(Id);
		Pool.RemoveAll([&Id](const FBSWeighted& W) { return W.Id == Id; });
	}
	return Out;
}
