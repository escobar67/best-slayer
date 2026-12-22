#include "Progression/BSItemCatalog.h"

#include "Hero/Common/BSFlatJson.h"
#include "Progression/BSProgressionNum.h"

namespace BSItemCatalogDetail
{
	/** Coupe « items.12.stats.armor » après Prefix au point suivant : Head = « 12 », Tail = « stats.armor ». */
	bool Split(const FString& Text, int32 From, FString& Head, FString& Tail)
	{
		const TCHAR* Chars = *Text;
		int32 Dot = Text.Len();
		for (int32 i = From; i < Text.Len(); ++i)
		{
			if (Chars[i] == TEXT('.')) { Dot = i; break; }
		}
		Head = Text.Mid(From, Dot - From);
		Tail = Dot < Text.Len() ? Text.Mid(Dot + 1, Text.Len() - Dot - 1) : FString();
		return !Head.IsEmpty();
	}

	/** Entrée « <Section>.<reste> » : renvoie le début du reste, −1 si l'entrée est ailleurs. */
	int32 After(const FString& Key, const FString& Section)
	{
		return Key.Len() > Section.Len() + 1 && Key.StartsWith(Section) && (*Key)[Section.Len()] == TEXT('.') ? Section.Len() + 1 : -1;
	}

	void ReadPairs(const FBSFlatJson& Json, const FString& Section, TArray<FBSTextPair>& Out)
	{
		Out.Reset();
		for (const FBSFlatJson::FEntry& E : Json.Entries)
		{
			const int32 From = After(E.Key, Section);
			if (From >= 0 && !E.bIsNumber)
			{
				FBSTextPair P;
				P.Key = E.Key.Mid(From, E.Key.Len() - From);
				P.Value = E.Text;
				Out.Add(P);
			}
		}
	}

	FString Signed(int32 V)
	{
		return V >= 0 ? FString(TEXT("+")) + FString::FromInt(V) : FString::FromInt(V);
	}

	/** Deux décimales au plus, virgule française, comme `Loc.decimal(String.num(v, 2))` : 1,25 ; 1,2 ; 2,0. */
	FString Decimal2(double V)
	{
		const int32 Cents = BSProgressionNum::Round(std::fabs(V) * 100.0);
		const int32 Rest = Cents % 100;
		FString Out = V < 0.0 && Cents > 0 ? FString(TEXT("-")) : FString();
		Out = Out + FString::FromInt(Cents / 100) + TEXT(",") + FString::FromInt(Rest / 10);
		return Rest % 10 != 0 ? Out + FString::FromInt(Rest % 10) : Out;
	}
}

bool FBSItemDef::HasStat(const FString& Key) const
{
	for (const FBSItemStat& S : Stats)
	{
		if (S.Key == Key) { return true; }
	}
	return false;
}

int32 FBSItemDef::RarityRank() const
{
	return FBSItemCatalog::RarityRank(Rarity);
}

int32 FBSInventory::Count(const FString& Id) const
{
	for (const FEntry& E : Entries)
	{
		if (E.Id == Id) { return E.Count; }
	}
	return 0;
}

int32 FBSInventory::Add(const FString& Id, int32 N)
{
	for (FEntry& E : Entries)
	{
		if (E.Id == Id)
		{
			E.Count += N;
			return E.Count;
		}
	}
	FEntry E;
	E.Id = Id;
	E.Count = N;
	Entries.Add(E);
	return N;
}

int32 FBSInventory::UniquesOwned() const
{
	int32 N = 0;
	for (const FEntry& E : Entries)
	{
		if (E.Id.StartsWith(TEXT("unique:"))) { N += E.Count; }
	}
	return N;
}

double FBSHeroAffinity::WeightOf(const FString& Family) const
{
	if (Family.IsEmpty())
	{
		return 1.0;
	}
	for (const FEntry& E : Families)
	{
		if (E.Family == Family) { return FMath::Clamp(E.Weight, 0.25, 3.0); }
	}
	return 1.0;
}

FString FBSItemCatalog::RarityId(int32 Rank)
{
	static const TCHAR* const Ids[RarityCount] = {TEXT("commun"), TEXT("rare"), TEXT("super_rare"), TEXT("epique"),
		TEXT("legendaire"), TEXT("unique")};
	return Rank >= 0 && Rank < RarityCount ? FString(Ids[Rank]) : FString();
}

int32 FBSItemCatalog::RarityRank(const FString& Id)
{
	for (int32 i = 0; i < RarityCount; ++i)
	{
		if (Id == RarityId(i)) { return i; }
	}
	return -1;
}

bool FBSItemCatalog::Load(const FBSFlatJson& LootItems, TArray<FString>& OutErrors)
{
	using namespace BSItemCatalogDetail;
	const int32 ErrorsBefore = OutErrors.Num();
	Items.Reset();
	Rarities.Reset();
	Affinities.Reset();
	SpecialParams.Reset();

	// Un seul passage : les objets se suivent dans l'ordre du fichier, leurs stats aussi
	FString Current;
	for (const FBSFlatJson::FEntry& E : LootItems.Entries)
	{
		FString Head;
		FString Tail;
		int32 From = After(E.Key, TEXT("items"));
		if (From >= 0 && Split(E.Key, From, Head, Tail))
		{
			if (Items.Num() == 0 || !(Head == Current))
			{
				Current = Head;
				Items.AddDefaulted();
			}
			FBSItemDef& Item = Items.Last();
			const int32 StatFrom = After(Tail, TEXT("stats"));
			if (StatFrom >= 0 && E.bIsNumber)
			{
				FBSItemStat S;
				S.Key = Tail.Mid(StatFrom, Tail.Len() - StatFrom);
				S.Value = BSProgressionNum::Exact(E.Number);
				Item.Stats.Add(S);
			}
			else if (Tail == TEXT("id")) { Item.Id = E.Text; }
			else if (Tail == TEXT("name")) { Item.Name = E.Text; }
			else if (Tail == TEXT("rarity")) { Item.Rarity = E.Text; }
			else if (Tail == TEXT("description")) { Item.Description = E.Text; }
			else if (Tail == TEXT("family")) { Item.Family = E.Text; }
			else if (Tail == TEXT("special")) { Item.Special = E.Text; }
			else if (Tail == TEXT("hero")) { Item.Hero = E.Text; }
			else if (Tail == TEXT("kit")) { Item.Kit = E.Text; }
			else if (Tail == TEXT("max_stacks")) { Item.MaxStacks = BSProgressionNum::Round(E.Number); }
			continue;
		}
		From = After(E.Key, TEXT("hero_affinity"));
		if (From >= 0 && E.bIsNumber && Split(E.Key, From, Head, Tail) && !Tail.IsEmpty())
		{
			if (Affinities.Num() == 0 || !(Affinities.Last().Hero == Head))
			{
				Affinities.AddDefaulted_GetRef().Hero = Head;
			}
			FBSHeroAffinity::FEntry F;
			F.Family = Tail;
			F.Weight = BSProgressionNum::Exact(E.Number);
			Affinities.Last().Families.Add(F);
			continue;
		}
		From = After(E.Key, TEXT("special_params"));
		if (From >= 0 && E.bIsNumber)
		{
			FBSItemStat P;
			P.Key = E.Key.Mid(From, E.Key.Len() - From);
			P.Value = BSProgressionNum::Exact(E.Number);
			SpecialParams.Add(P);
		}
	}
	if (Items.Num() == 0)
	{
		OutErrors.Add(TEXT("loot_items.json > items : aucun objet"));
	}
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const FString Where = FString(TEXT("loot_items.json > items.")) + FString::FromInt(i);
		if (Items[i].Id.IsEmpty()) { OutErrors.Add(Where + TEXT(".id : texte manquant")); }
		if (Items[i].RarityRank() < 0) { OutErrors.Add(Where + TEXT(".rarity : rareté inconnue « ") + Items[i].Rarity + TEXT(" »")); }
	}
	for (int32 i = 0; i < RarityCount; ++i)
	{
		const FString Id = RarityId(i);
		const FString Root = FString(TEXT("rarities.")) + Id;
		FBSRarityDef& R = Rarities.AddDefaulted_GetRef();
		R.Id = Id;
		float Weight = 0.f;
		if (!LootItems.Number(Root + TEXT(".weight"), Weight))
		{
			OutErrors.Add(FString(TEXT("loot_items.json > ")) + Root + TEXT(".weight : nombre manquant"));
		}
		R.Weight = BSProgressionNum::Exact(Weight);
		R.Label = LootItems.TextOr(Root + TEXT(".label"), Id);
		R.Color = LootItems.TextOr(Root + TEXT(".color"), TEXT("#ffffff"));
	}
	ReadPairs(LootItems, TEXT("special_heroes"), SpecialHeroes);
	PortGaps.Reset();
	for (const FString& Effect : LootItems.Texts(TEXT("port_gaps.fantassin")))
	{
		FBSTextPair& Gap = PortGaps.AddDefaulted_GetRef();
		Gap.Key = TEXT("fantassin");
		Gap.Value = Effect;
	}
	ReadPairs(LootItems, TEXT("stat_labels"), StatLabels);
	ReadPairs(LootItems, TEXT("special_labels"), SpecialLabels);
	ReadPairs(LootItems, TEXT("family_labels"), FamilyLabels);
	FallbackItem = LootItems.TextOr(TEXT("fallback_item"), FString());
	UniqueMaxPerMatch = LootItems.IntOr(TEXT("unique_generator.max_per_match"), 0);
	if (!FallbackItem.IsEmpty() && Find(FallbackItem) == nullptr)
	{
		OutErrors.Add(FString(TEXT("loot_items.json > fallback_item : objet inconnu « ")) + FallbackItem + TEXT(" »"));
	}
	return OutErrors.Num() == ErrorsBefore;
}

const FBSItemDef* FBSItemCatalog::Find(const FString& Id) const
{
	for (const FBSItemDef& Item : Items)
	{
		if (Item.Id == Id) { return &Item; }
	}
	return nullptr;
}

const FBSHeroAffinity* FBSItemCatalog::FindAffinity(const FString& HeroId) const
{
	for (const FBSHeroAffinity& A : Affinities)
	{
		if (A.Hero == HeroId) { return &A; }
	}
	return nullptr;
}

double FBSItemCatalog::SpecialParam(const FString& Special, const FString& Key, double Default) const
{
	const FString Full = Special + TEXT(".") + Key;
	for (const FBSItemStat& P : SpecialParams)
	{
		if (P.Key == Full) { return P.Value; }
	}
	return Default;
}

void FBSItemCatalog::NotePortGaps(FBSFlatJson& LootItems)
{
	int32 I = 0;
	for (const TCHAR* const Effect : {TEXT("skill_empower"), TEXT("skill_nova"), TEXT("skill_fan"), TEXT("skill_ward"),
		TEXT("skill_dash_reset"), TEXT("hurt_recharge"), TEXT("unique_recall_blades"), TEXT("storm_undertow"), TEXT("twin_boomerang"),
		TEXT("storm_blades"), TEXT("storm_rust")})
	{
		LootItems.AddText(FBSFlatJson::Key(TEXT("port_gaps.fantassin"), I++), Effect);
	}
}

bool FBSItemCatalog::AllowsEffect(const FString& Effect, const FString& HeroId) const
{
	for (const FBSTextPair& Gap : PortGaps)
	{
		if (Gap.Key == HeroId && Gap.Value == Effect) { return false; }
	}
	return Effect.IsEmpty() || TextOf(SpecialHeroes, Effect, HeroId) == HeroId;
}

TArray<FBSItemDef> FBSItemCatalog::ItemsForHero(const FString& HeroId) const
{
	TArray<FBSItemDef> Out;
	for (const FBSItemDef& Item : Items)
	{
		if ((Item.Hero.IsEmpty() || Item.Hero == HeroId) && AllowsEffect(Item.Special, HeroId))
		{
			Out.Add(Item);
		}
	}
	return Out;
}

FString FBSItemCatalog::TextOf(const TArray<FBSTextPair>& Table, const FString& Key, const FString& Default)
{
	for (const FBSTextPair& P : Table)
	{
		if (P.Key == Key) { return P.Value; }
	}
	return Default;
}

FString FBSItemCatalog::Describe(const TArray<FBSItemStat>& Stats, const FString& Special) const
{
	using namespace BSItemCatalogDetail;
	FString Out;
	const auto Line = [&Out](const FString& Text)
	{
		Out = Out.IsEmpty() ? Text : Out + TEXT("\n") + Text;
	};
	for (const FBSItemStat& S : Stats)
	{
		FString Label = TextOf(StatLabels, S.Key, S.Key);
		if (S.Key == TEXT("skill_cooldown_mult")) { Label = TEXT("de temps de recharge de la compétence"); }
		if (S.Key == TEXT("skill_cooldown_mult_x")) { Label = TEXT("temps de recharge de la compétence"); }
		if (S.Key.EndsWith(TEXT("_x")) || S.Key.EndsWith(TEXT("_factor")))
		{
			Line(FString(TEXT("×")) + Decimal2(S.Value) + TEXT(" ") + Label);
		}
		else if (S.Key.EndsWith(TEXT("_mult")) || S.Key == TEXT("crit_chance") || S.Key == TEXT("crit_damage"))
		{
			Line(Signed(BSProgressionNum::Round(S.Value * 100.0)) + TEXT(" % ") + Label);
		}
		else
		{
			Line(Signed(BSProgressionNum::Round(S.Value)) + TEXT(" ") + Label);
		}
	}
	if (!Special.IsEmpty())
	{
		Line(TextOf(SpecialLabels, Special, Special));
	}
	return Out;
}
