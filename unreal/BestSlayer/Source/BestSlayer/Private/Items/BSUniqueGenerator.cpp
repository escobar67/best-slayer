#include "Items/BSUniqueGenerator.h"

#include "BSItemsJson.h"

#include <cmath>

namespace BSUniqueRules
{
	constexpr double RoundSlack = 0.0001;

	/** Facteur mult au centième, toujours vers 1 : un Unique ne gagne jamais de points à l'arrondi. */
	double RoundTowardOne(double Factor)
	{
		return Factor >= 1.0 ? std::floor(Factor * 100.0 + RoundSlack) / 100.0 : std::ceil(Factor * 100.0 - RoundSlack) / 100.0;
	}

	/** Valeur au centième, vers zéro. */
	double RoundTowardZero(double Value)
	{
		const double Size = std::floor(std::fabs(Value) * 100.0 + RoundSlack) / 100.0;
		return Value < 0.0 ? -Size : Size;
	}

	bool StartsWithVowel(const FString& Text)
	{
		// Même liste que Godot, majuscules comprises (Godot met le texte en minuscules avant de comparer)
		static const TCHAR* const Vowels[] = {TEXT("a"), TEXT("e"), TEXT("i"), TEXT("o"), TEXT("u"), TEXT("y"), TEXT("h"),
			TEXT("A"), TEXT("E"), TEXT("I"), TEXT("O"), TEXT("U"), TEXT("Y"), TEXT("H"), TEXT("à"), TEXT("â"), TEXT("ä"),
			TEXT("é"), TEXT("è"), TEXT("ê"), TEXT("ë"), TEXT("î"), TEXT("ï"), TEXT("ô"), TEXT("ö"), TEXT("ù"), TEXT("û"),
			TEXT("ü"), TEXT("œ"), TEXT("æ"), TEXT("À"), TEXT("Â"), TEXT("Ä"), TEXT("É"), TEXT("È"), TEXT("Ê"), TEXT("Ë"),
			TEXT("Î"), TEXT("Ï"), TEXT("Ô"), TEXT("Ö"), TEXT("Ù"), TEXT("Û"), TEXT("Ü"), TEXT("Œ"), TEXT("Æ")};
		for (const TCHAR* const V : Vowels)
		{
			if (Text.StartsWith(V)) { return true; }
		}
		return false;
	}

	bool StartsWithArticle(const FString& Text, const TCHAR* Lower, const TCHAR* Capital)
	{
		return Text.StartsWith(Lower) || Text.StartsWith(Capital);
	}
}

bool FBSUniqueGenerator::Load(const FBSFlatJson& LootItems, const FBSItemBudget& InBudget, const FBSItemStatMap& InStatMap,
	const FBSItemCatalog& InCatalog, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	const FString File = TEXT("loot_items.json");
	Budget = InBudget;
	StatMap = InStatMap;
	Catalog = InCatalog;
	BudgetMin = BSItemsJson::Int(LootItems, File, TEXT("unique_generator.budget.0"), OutErrors);
	BudgetMax = BSItemsJson::Int(LootItems, File, TEXT("unique_generator.budget.1"), OutErrors);
	EffectMaxPoints = BSItemsJson::Int(LootItems, File, TEXT("unique_generator.effect_max_points"), OutErrors);
	PrimaryShare = BSItemsJson::Num(LootItems, File, TEXT("unique_generator.primary_share"), OutErrors);
	Prefixes = BSItemsJson::Texts(LootItems, File, TEXT("unique_generator.prefixes"), OutErrors);
	Owners = BSItemsJson::Texts(LootItems, File, TEXT("unique_generator.owners"), OutErrors);
	MainPool = BSItemsJson::Texts(LootItems, File, TEXT("unique_generator.main_pool"), OutErrors);
	SecondaryPool = BSItemsJson::Texts(LootItems, File, TEXT("unique_generator.secondary_pool"), OutErrors);
	ExcludedEffects = LootItems.Texts(TEXT("unique_generator.excluded_effects"));
	SkillEffects.Reset();
	for (const FString& Hero : BSItemsJson::Children(LootItems, TEXT("unique_generator.skill_effects")))
	{
		FBSTextPair P;
		P.Key = Hero;
		P.Value = LootItems.TextOr(FString(TEXT("unique_generator.skill_effects.")) + Hero, FString());
		SkillEffects.Add(P);
	}
	return OutErrors.Num() == Before;
}

FBSItemDef FBSUniqueGenerator::Next(FBSGameRng& Rng, int32 Slot, FBSUniqueState& State, const FString& HeroId,
	const TArray<FString>& BlockedEffects) const
{
	++State.Count;
	return Generate(Rng, Slot, State.Count, State.UsedNames, HeroId, BlockedEffects);
}

FBSItemDef FBSUniqueGenerator::Generate(FBSGameRng& Rng, int32 Slot, int32 Number, TArray<FString>& UsedNames,
	const FString& HeroId, const TArray<FString>& BlockedEffects) const
{
	FBSItemDef Item;
	Item.Id = FString(TEXT("unique:")) + FString::FromInt(Slot) + TEXT(":") + FString::FromInt(Number);
	Item.Rarity = TEXT("unique");
	Item.MaxStacks = 1;
	Item.Budget = Rng.IntRange(BudgetMin, BudgetMax);

	// L'effet : celui de la compétence du héros s'il en a un, sinon au hasard parmi les effets assez peu chers
	const FString SkillEffect = FBSItemCatalog::TextOf(SkillEffects, HeroId, FString());
	const bool bOwnSkill = !SkillEffect.IsEmpty() && Catalog.AllowsEffect(SkillEffect, HeroId);
	TArray<FBSItemStat> Effects;
	for (const FBSItemStat& E : Budget.EffectPoints)
	{
		if (E.Value <= EffectMaxPoints && !BlockedEffects.Contains(E.Key) && !ExcludedEffects.Contains(E.Key)
			&& Catalog.AllowsEffect(E.Key, HeroId) && (!bOwnSkill || E.Key == SkillEffect))
		{
			Effects.Add(E);
		}
	}
	Effects.Sort([](const FBSItemStat& A, const FBSItemStat& B) { return BSProgressionNum::Less(A.Key, B.Key); });
	int32 EffectCost = 0;
	const int32 EffectIndex = Rng.PickIndex(Effects.Num());
	if (EffectIndex >= 0)
	{
		Item.Special = Effects[EffectIndex].Key;
		EffectCost = static_cast<int32>(Effects[EffectIndex].Value);
	}

	// Le reste du budget : une stat principale en couche mult, une secondaire sur une autre stat du héros
	const int32 Rest = Item.Budget - EffectCost;
	const int32 PrimaryPoints = BSProgressionNum::Ceil(PrimaryShare * Rest);
	const int32 SecondaryPoints = Rest - PrimaryPoints;
	FString PrimaryStat;
	if (!MainPool.IsEmpty() && PrimaryPoints > 0)
	{
		FBSItemStat S;
		S.Key = MainPool[Rng.PickIndex(MainPool.Num())];
		S.Value = BSUniqueRules::RoundTowardOne(Budget.MultForPoints(S.Key, PrimaryPoints));
		PrimaryStat = StatMap.StatOf(S.Key);
		Item.Stats.Add(S);
	}
	TArray<FString> Secondary;
	for (const FString& Key : SecondaryPool)
	{
		if (!(StatMap.StatOf(Key) == PrimaryStat)) { Secondary.Add(Key); }
	}
	if (!Secondary.IsEmpty() && SecondaryPoints > 0)
	{
		FBSItemStat S;
		S.Key = Secondary[Rng.PickIndex(Secondary.Num())];
		S.Value = BSUniqueRules::RoundTowardZero(SecondaryPoints * BSItemsJson::ValueOr(Budget.Units, S.Key, 0.0));
		Item.Stats.Add(S);
	}
	Item.Name = DrawName(Rng, UsedNames);
	Item.Description = Catalog.Describe(Item.Stats, Item.Special);
	return Item;
}

FString FBSUniqueGenerator::DrawName(FBSGameRng& Rng, TArray<FString>& UsedNames) const
{
	TArray<FString> AllNames;
	TArray<FString> FreeNames;
	for (const FString& Prefix : Prefixes)
	{
		for (const FString& Owner : Owners)
		{
			const FString Composed = ComposeName(Prefix, Owner);
			AllNames.Add(Composed);
			if (!UsedNames.Contains(Composed)) { FreeNames.Add(Composed); }
		}
	}
	FString Name;
	if (!FreeNames.IsEmpty())
	{
		Name = FreeNames[Rng.PickIndex(FreeNames.Num())];
	}
	else if (!AllNames.IsEmpty())
	{
		Name = AllNames[Rng.PickIndex(AllNames.Num())] + TEXT(" II");
	}
	if (!UsedNames.Contains(Name)) { UsedNames.Add(Name); }
	return Name;
}

FString FBSUniqueGenerator::ComposeName(const FString& Prefix, const FString& Owner)
{
	if (BSUniqueRules::StartsWithArticle(Owner, TEXT("le "), TEXT("Le ")))
	{
		return Prefix + TEXT(" du ") + Owner.Mid(3, Owner.Len() - 3);
	}
	if (BSUniqueRules::StartsWithArticle(Owner, TEXT("les "), TEXT("Les ")))
	{
		return Prefix + TEXT(" des ") + Owner.Mid(4, Owner.Len() - 4);
	}
	if (BSUniqueRules::StartsWithVowel(Owner))
	{
		return Prefix + TEXT(" d'") + Owner;
	}
	return Prefix + TEXT(" de ") + Owner;
}
