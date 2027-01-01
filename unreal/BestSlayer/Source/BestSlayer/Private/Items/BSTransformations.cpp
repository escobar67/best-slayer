#include "Items/BSTransformations.h"
#include "Core/BSLangue.h"

#include "BSItemsJson.h"

namespace BSTransformationRules
{
	void ReadDefs(const FBSFlatJson& Json, const FString& Section, bool bAwakening, TArray<FBSTransformationDef>& Out,
		TArray<FString>& Errors)
	{
		Out.Reset();
		for (const FString& Owner : BSItemsJson::Children(Json, Section))
		{
			const FString Root = Section + TEXT(".") + Owner + TEXT(".");
			FBSTransformationDef D;
			D.Id = Json.TextOr(Root + TEXT("id"), FString());
			D.Name = Json.TextOr(Root + TEXT("name"), D.Id);
			D.Sub = Json.TextOr(Root + TEXT("sub"), FString());
			D.Look = Json.TextOr(Root + TEXT("look"), FString());
			D.Color = Json.TextOr(Root + TEXT("color"), TEXT("#ffffff"));
			D.Stats = BSItemsJson::Numbers(Json, Root + TEXT("stats"));
			D.Special = Json.TextOr(Root + TEXT("special"), FString());
			D.Scale = Json.NumberOr(Root + TEXT("scale"), 1.f);
			D.Owner = Owner;
			D.bAwakening = bAwakening;
			if (D.Id.IsEmpty()) { Errors.Add(FString(TEXT("loot_items.json > ")) + Root + TEXT("id : texte manquant")); }
			Out.Add(D);
		}
		if (Out.IsEmpty()) { Errors.Add(FString(TEXT("loot_items.json > ")) + Section + TEXT(" : section absente")); }
	}

	const FBSTransformationDef* FindOwner(const TArray<FBSTransformationDef>& Defs, const FString& Owner)
	{
		for (const FBSTransformationDef& D : Defs)
		{
			if (D.Owner == Owner) { return &D; }
		}
		return nullptr;
	}
}

bool FBSTransformations::Load(const FBSFlatJson& LootItems, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	const FString File = TEXT("loot_items.json");
	Threshold = FMath::Max(BSItemsJson::Int(LootItems, File, TEXT("transformations.threshold"), OutErrors), 1);
	AwakeningThreshold = FMath::Max(BSItemsJson::Int(LootItems, File, TEXT("transformations.awakening_threshold"), OutErrors), 1);
	BSTransformationRules::ReadDefs(LootItems, TEXT("transformations.families"), false, Families, OutErrors);
	BSTransformationRules::ReadDefs(LootItems, TEXT("transformations.awakenings"), true, Awakenings, OutErrors);
	Families.Sort([](const FBSTransformationDef& A, const FBSTransformationDef& B) { return BSProgressionNum::Less(A.Owner, B.Owner); });
	FamilyLabels.Reset();
	for (const FString& Family : BSItemsJson::Children(LootItems, TEXT("family_labels")))
	{
		FBSTextPair P;
		P.Key = Family;
		P.Value = LootItems.TextOr(FString(TEXT("family_labels.")) + Family, Family);
		FamilyLabels.Add(P);
	}
	return OutErrors.Num() == Before;
}

int32 FBSTransformations::FamilyCount(const TArray<FBSItemDef>& Picked, const FString& Family)
{
	int32 N = 0;
	for (const FBSItemDef& Item : Picked)
	{
		N += Item.InFamily(Family) && !Item.IsKitItem() ? 1 : 0;
	}
	return N;
}

int32 FBSTransformations::KitCount(const TArray<FBSItemDef>& Picked, const FString& HeroId)
{
	TArray<FString> Ids;
	for (const FBSItemDef& Item : Picked)
	{
		if (Item.IsKitItem() && Item.Hero == HeroId && !Ids.Contains(Item.Id)) { Ids.Add(Item.Id); }
	}
	return Ids.Num();
}

const FBSTransformationDef* FBSTransformations::FamilyDef(const FString& Family) const
{
	return BSTransformationRules::FindOwner(Families, Family);
}

const FBSTransformationDef* FBSTransformations::AwakeningDef(const FString& HeroId) const
{
	return BSTransformationRules::FindOwner(Awakenings, HeroId);
}

const FBSTransformationDef* FBSTransformations::Find(const FString& Id) const
{
	for (const FBSTransformationDef& D : Families)
	{
		if (D.Id == Id) { return &D; }
	}
	for (const FBSTransformationDef& D : Awakenings)
	{
		if (D.Id == Id) { return &D; }
	}
	return nullptr;
}

TArray<FBSTransformationDef> FBSTransformations::NewlyReached(const TArray<FBSItemDef>& Picked, const FString& HeroId,
	const TArray<FString>& Gained) const
{
	TArray<FBSTransformationDef> Out;
	for (const FBSTransformationDef& D : Families)
	{
		if (!Gained.Contains(D.Id) && FamilyCount(Picked, D.Owner) >= Threshold) { Out.Add(D); }
	}
	const FBSTransformationDef* Awakening = AwakeningDef(HeroId);
	if (Awakening && !Gained.Contains(Awakening->Id) && KitCount(Picked, HeroId) >= AwakeningThreshold)
	{
		Out.Add(*Awakening);
	}
	return Out;
}

FBSTransformationProgress FBSTransformations::CardProgress(const TArray<FBSItemDef>& Picked, const FString& HeroId,
	const FBSItemDef& Item) const
{
	FBSTransformationProgress Out;
	if (Item.IsBlend())
	{
		// Une carte croisée avance deux transformations : elle dit les deux, et d'abord celle qu'elle achève
		FBSItemDef Half = Item;
		Half.With = FString();
		FBSItemDef Other = Half;
		Other.Family = Item.With;
		const FBSTransformationProgress A = CardProgress(Picked, HeroId, Half);
		const FBSTransformationProgress B = CardProgress(Picked, HeroId, Other);
		if (A.bCompletes || B.Text.IsEmpty()) { return A; }
		if (B.bCompletes || A.Text.IsEmpty()) { return B; }
		const auto Short = [&](const FString& Family)
		{
			const int32 Have = FamilyCount(Picked, Family);
			const FString Label = FBSItemCatalog::TextOf(FamilyLabels, Family, Family);
			return Have >= Threshold ? BS_PACK("%s ✓", Label) : BS_PACK("%s %d/%d", Label, Have + 1, Threshold);
		};
		Out.Text = BS_PACK("%s  +  %s", Short(Item.Family), Short(Item.With));
		Out.Look = A.Look; // les deux comptes d'abord, puis la première des deux promesses
		Out.Color = A.Color;
		return Out;
	}
	const bool bKit = Item.IsKitItem() && Item.Hero == HeroId;
	const FBSTransformationDef* Def = bKit ? AwakeningDef(HeroId) : FamilyDef(Item.Family);
	if (Def == nullptr)
	{
		return Out;
	}
	const int32 Have = bKit ? KitCount(Picked, HeroId) : FamilyCount(Picked, Item.Family);
	const int32 Need = bKit ? AwakeningThreshold : Threshold;
	const FString Label = bKit ? FString(BS_N("Éveil")) : FBSItemCatalog::TextOf(FamilyLabels, Item.Family, Item.Family);
	Out.Color = Def->Color;
	if (Have >= Need)
	{
		Out.Text = BS_PACK("%s ✓", Def->Name);
		return Out;
	}
	// Écart voulu avec Godot : un augment déjà possédé ne compte pas deux fois (R15), la carte ne le promet donc pas
	bool bAlreadyCounted = false;
	for (const FBSItemDef& Owned : Picked)
	{
		bAlreadyCounted = bAlreadyCounted || (bKit && Owned.Id == Item.Id);
	}
	const int32 After = bAlreadyCounted ? Have : Have + 1;
	Out.bCompletes = After >= Need;
	Out.Gain = Def->Name;
	Out.Look = Def->Look;
	Out.Text = Out.bCompletes ? BS_PACK("%s %d/%d → TRANSFORMATION : %s !", Label, After, Need, Def->Name) : BS_PACK("%s %d/%d → %s", Label, After, Need, Def->Name);
	return Out;
}
