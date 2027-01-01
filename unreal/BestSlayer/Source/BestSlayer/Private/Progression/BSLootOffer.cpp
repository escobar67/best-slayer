#include "Progression/BSLootOffer.h"

#include "Hero/Common/BSFlatJson.h"
#include "Hero/Common/BSHeroStats.h"
#include "Progression/BSGameRng.h"
#include "Progression/BSProgressionNum.h"
#include "Progression/BSStatTools.h"

namespace BSLootOfferDetail
{
	/** Tirages au plus pour remplir une offre. */
	constexpr int32 MaxTries = 12;

	const FBSItemDef* FindIn(const TArray<FBSItemDef>& Items, const FString& Id)
	{
		for (const FBSItemDef& Item : Items)
		{
			if (Item.Id == Id) { return &Item; }
		}
		return nullptr;
	}

	/** Ordre de Godot (par identifiant) : le tirage ne dépend pas de l'ordre du fichier. */
	void SortById(TArray<int32>& Indices, const TArray<FBSItemDef>& Items)
	{
		Indices.Sort([&Items](int32 A, int32 B) { return BSProgressionNum::Less(Items[A].Id, Items[B].Id); });
	}

	TArray<FString> Without(const TArray<FString>& Offer, int32 Index)
	{
		TArray<FString> Out = Offer;
		Out.RemoveAt(Index);
		return Out;
	}
}

bool FBSOfferTuning::Load(const FBSFlatJson& Progression, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	const FBSFlatReader R(Progression, TEXT("progression.json"), OutErrors);
	ChoicesPerLevel = R.Int(TEXT("choices_per_level"));
	KitOfferChance = BSProgressionNum::Exact(R.Num(TEXT("kit_offer_chance")));
	PityAfterOffers = R.OptInt(TEXT("pity_after_offers"), 0);
	RerollsPerGame = R.Int(TEXT("rerolls_per_game"));
	TurningFromLevel = R.OptInt(TEXT("turning_from_level"), 0);
	return OutErrors.Num() == Before;
}

TArray<int32> BSLootOffer::RarityWeights(const TArray<FBSRarityDef>& Rarities, double Luck, int32 MinRank)
{
	const double L = FMath::Clamp(Luck, 0.0, 1.0);
	TArray<int32> Out;
	for (int32 i = 0; i < Rarities.Num(); ++i)
	{
		const double Base = i < MinRank ? 0.0 : static_cast<double>(BSProgressionNum::Round(Rarities[i].Weight * 10.0));
		Out.Add(BSProgressionNum::Floor(Base * (1.0 + L * static_cast<double>(i)) + 0.5));
	}
	return Out;
}

bool BSLootOffer::IsMaxed(const FBSItemDef& Item, const FBSInventory& Owned)
{
	return Item.MaxStacks > 0 && Owned.Count(Item.Id) >= Item.MaxStacks;
}

TArray<int32> BSLootOffer::Available(const TArray<FBSItemDef>& Items, const FBSInventory& Owned, const TArray<FString>& InOffer)
{
	TArray<FString> Families;
	if (InOffer.Num() > 0)
	{
		for (const FBSItemDef& Item : Items)
		{
			if (Item.Family.IsEmpty() || !InOffer.Contains(Item.Id)) { continue; }
			Families.Add(Item.Family);
			if (Item.IsBlend()) { Families.Add(Item.With); }
		}
	}
	TArray<int32> Out;
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const FBSItemDef& Item = Items[i];
		if (!InOffer.Contains(Item.Id) && !Families.Contains(Item.Family) && !(Item.IsBlend() && Families.Contains(Item.With)) && !IsMaxed(Item, Owned)) { Out.Add(i); }
	}
	return Out;
}

TArray<FString> BSLootOffer::Generate(FBSGameRng& Rng, const TArray<int32>& Weights, const TArray<FBSItemDef>& Items,
	const FBSInventory& Owned, int32 Count, const FBSHeroAffinity* Affinity)
{
	TArray<FString> Offer;
	for (int32 Try = 0; Offer.Num() < Count && Try < BSLootOfferDetail::MaxTries; ++Try)
	{
		TArray<int32> Pool = Available(Items, Owned, Offer);
		// La rareté d'abord : seules celles qui ont encore un objet proposable gardent leur poids
		TArray<FBSWeighted> Entries;
		for (int32 Rank = 0; Rank < Weights.Num(); ++Rank)
		{
			bool bHasItem = false;
			for (const int32 i : Pool)
			{
				if (Items[i].RarityRank() == Rank) { bHasItem = true; break; }
			}
			FBSWeighted E;
			E.Id = FBSItemCatalog::RarityId(Rank);
			E.Weight = bHasItem ? Weights[Rank] : 0;
			E.Payload = Rank;
			Entries.Add(E);
		}
		const int32 Chosen = Rng.PickWeighted(Entries);
		if (Chosen < 0)
		{
			break;
		}
		const int32 WantedRank = Entries[Chosen].Payload;
		Pool.RemoveAll([&Items, WantedRank](int32 i) { return Items[i].RarityRank() != WantedRank; });
		BSLootOfferDetail::SortById(Pool, Items);
		int32 Picked = -1;
		if (!Affinity || Affinity->Families.Num() == 0)
		{
			Picked = Rng.PickIndex(Pool.Num());
		}
		else
		{
			TArray<FBSWeighted> ByAffinity;
			for (const int32 i : Pool)
			{
				FBSWeighted E;
				E.Id = Items[i].Id;
				E.Weight = BSProgressionNum::Round(Affinity->WeightOf(Items[i]) * 100.0);
				ByAffinity.Add(E);
			}
			Picked = Rng.PickWeighted(ByAffinity);
		}
		if (Picked >= 0) { Offer.Add(Items[Pool[Picked]].Id); }
	}
	return Offer;
}

TArray<FString> BSLootOffer::EnsureKitCard(FBSGameRng& Rng, const TArray<FString>& Offer, const TArray<FBSItemDef>& Items,
	const FBSInventory& Owned, double Chance)
{
	using namespace BSLootOfferDetail;
	for (const FString& Id : Offer)
	{
		const FBSItemDef* Item = FindIn(Items, Id);
		if (Item && Item->IsKitItem()) { return Offer; }
	}
	if (Chance <= 0.0 || !Rng.Chance(Chance))
	{
		return Offer;
	}
	struct FPlace { int32 Index = 0; TArray<int32> Candidates; };
	TArray<FPlace> Places;
	for (int32 i = 0; i < Offer.Num(); ++i)
	{
		const FBSItemDef* Card = FindIn(Items, Offer[i]);
		if (!Card) { continue; }
		FPlace P;
		P.Index = i;
		P.Candidates = Available(Items, Owned, Without(Offer, i));
		const int32 Rank = Card->RarityRank();
		P.Candidates.RemoveAll([&Items, Rank](int32 j) { return !Items[j].IsKitItem() || Items[j].RarityRank() != Rank; });
		SortById(P.Candidates, Items);
		if (P.Candidates.Num() > 0) { Places.Add(P); }
	}
	if (Places.Num() == 0)
	{
		return Offer;
	}
	const FPlace& Place = Places[Rng.PickIndex(Places.Num())];
	TArray<FString> Out = Offer;
	Out[Place.Index] = Items[Place.Candidates[Rng.PickIndex(Place.Candidates.Num())]].Id;
	return Out;
}

bool BSLootOffer::HasGoodCard(const TArray<FString>& Offer, const TArray<FBSItemDef>& Items)
{
	for (const FString& Id : Offer)
	{
		const FBSItemDef* Item = BSLootOfferDetail::FindIn(Items, Id);
		if (Item && Item->RarityRank() >= 1) { return true; }
	}
	return false;
}

bool BSLootOffer::HasGoodCard(const TArray<FBSItemDef>& Cards)
{
	for (const FBSItemDef& Card : Cards)
	{
		if (Card.RarityRank() >= 1) { return true; }
	}
	return false;
}

TArray<FString> BSLootOffer::ApplyPity(FBSGameRng& Rng, const TArray<FString>& Offer, const TArray<FBSItemDef>& Items,
	const FBSInventory& Owned, int32 Misses, int32 Threshold)
{
	using namespace BSLootOfferDetail;
	if (Threshold <= 0 || Misses < Threshold || Offer.Num() == 0 || HasGoodCard(Offer, Items))
	{
		return Offer;
	}
	const int32 Place = Rng.IntRange(0, Offer.Num() - 1);
	TArray<int32> Candidates = Available(Items, Owned, Without(Offer, Place));
	Candidates.RemoveAll([&Items](int32 i) { return Items[i].RarityRank() < 1 || Items[i].IsKitItem(); });
	if (Candidates.Num() == 0)
	{
		return Offer;
	}
	SortById(Candidates, Items);
	TArray<FString> Out = Offer;
	Out[Place] = Items[Candidates[Rng.PickIndex(Candidates.Num())]].Id;
	return Out;
}

bool BSLootOffer::ChangesPlay(const FBSItemDef& Item)
{
	return !Item.Special.IsEmpty() || Item.Id == UniqueSlotId();
}

TArray<FString> BSLootOffer::EnsureTurning(FBSGameRng& Rng, const TArray<FString>& Offer, const TArray<FBSItemDef>& Items, const FBSInventory& Owned)
{
	using namespace BSLootOfferDetail;
	TArray<int32> Plain, Kit;
	for (int32 i = 0; i < Offer.Num(); ++i)
	{
		const FBSItemDef* Card = FindIn(Items, Offer[i]);
		if (!Card) { continue; }
		if (ChangesPlay(*Card)) { return Offer; }
		(Card->IsKitItem() ? Kit : Plain).Add(i);
	}
	// L'augment du héros reste, tant qu'une autre carte peut céder sa place
	TArray<int32> Places = Plain.Num() > 0 ? Plain : Kit;
	if (Places.Num() == 0) { return Offer; }
	// La moins rare cède : la meilleure carte de l'offre n'est jamais perdue
	int32 Cheapest = 99;
	for (const int32 i : Places) { Cheapest = FMath::Min(Cheapest, FindIn(Items, Offer[i])->RarityRank()); }
	Places.RemoveAll([&](int32 i) { return FindIn(Items, Offer[i])->RarityRank() != Cheapest; });
	const int32 Place = Places[Rng.PickIndex(Places.Num())];
	TArray<int32> Candidates = Available(Items, Owned, Without(Offer, Place));
	const int32 Floor = FindIn(Items, Offer[Place])->RarityRank(); // jamais moins rare que la carte remplacée
	Candidates.RemoveAll([&Items, Floor](int32 i) { return !ChangesPlay(Items[i]) || Items[i].Id == UniqueSlotId() || Items[i].RarityRank() < Floor; });
	int32 Lowest = 99;
	for (const int32 i : Candidates) { Lowest = FMath::Min(Lowest, Items[i].RarityRank()); }
	Candidates.RemoveAll([&Items, Lowest](int32 i) { return Items[i].RarityRank() != Lowest; });
	if (Candidates.Num() == 0) { return Offer; }
	SortById(Candidates, Items);
	TArray<FString> Out = Offer;
	Out[Place] = Items[Candidates[Rng.PickIndex(Candidates.Num())]].Id;
	return Out;
}

TArray<FBSItemDef> BSLootOffer::RollChoices(const FBSItemCatalog& Catalog, const FBSOfferTuning& Tuning, FBSRngStreams& Streams,
	const FBSOfferRequest& Request, const FBSUniqueMaker& MakeUnique)
{
	TArray<FBSItemDef> Cards;
	FBSGameRng* Rng = Streams.Stream(Request.bReroll ? TEXT("loot_reroll") : TEXT("loot"), Request.Slot);
	const FString UniqueKey = FBSRngStreams::SlotKey(TEXT("uniques"), Request.Slot);
	FBSGameRng* UniqueRng = Streams.Stream(UniqueKey);
	if (!Rng || !UniqueRng)
	{
		return Cards;
	}
	TArray<FBSItemDef> Items = Catalog.ItemsForHero(Request.HeroId);
	const TArray<FString>& Excluded = Request.ExcludedStats;
	const TArray<FString>& NotYet = Request.LockedItems;
	Items.RemoveAll([&Excluded, &NotYet](const FBSItemDef& Item)
	{
		if (NotYet.Contains(Item.Id)) { return true; }
		for (const FString& Key : Excluded)
		{
			if (Item.HasStat(Key)) { return true; }
		}
		return false;
	});
	DropUnreadyBlends(Items, Catalog, Request.Inventory);
	const bool bUniques = MakeUnique
		&& (Catalog.UniqueMaxPerMatch <= 0 || Request.Inventory.UniquesOwned() < Catalog.UniqueMaxPerMatch);
	if (bUniques)
	{
		FBSItemDef Pending;
		Pending.Id = UniqueSlotId();
		Pending.Rarity = TEXT("unique");
		Items.Add(Pending);
	}
	const TArray<int32> Weights = RarityWeights(Catalog.Rarities, Request.Luck, FMath::Max(FBSItemCatalog::RarityRank(Request.MinRarity), 0));
	TArray<FString> Ids = Generate(*Rng, Weights, Items, Request.Inventory, Request.Count, Catalog.FindAffinity(Request.HeroId));
	Ids = EnsureKitCard(*Rng, Ids, Items, Request.Inventory, Tuning.KitOfferChance);
	Ids = ApplyPity(*Rng, Ids, Items, Request.Inventory, Request.PityMisses, Tuning.PityAfterOffers);
	if (Request.bTurning)
	{
		// Sur une copie du flux : la règle ne décale aucun tirage suivant de la partie
		FBSGameRng Aside = *Rng;
		Ids = EnsureTurning(Aside, Ids, Items, Request.Inventory);
	}

	const auto AddUnique = [&]()
	{
		FBSUniqueState& State = Streams.UniqueState(UniqueKey);
		FBSUniqueRequest Ask;
		Ask.Slot = Request.Slot;
		Ask.Number = ++State.Count;
		Ask.HeroId = Request.HeroId;
		for (const FBSTextPair& P : Catalog.SpecialHeroes)
		{
			if (!Catalog.AllowsEffect(P.Key, Request.HeroId)) { Ask.BlockedEffects.Add(P.Key); }
		}
		FBSItemDef Item = MakeUnique(*UniqueRng, Ask, State.UsedNames);
		if (Item.Description.IsEmpty()) { Item.Description = Catalog.Describe(Item.Stats, Item.Special); }
		Cards.Add(Item);
	};
	for (const FString& Id : Ids)
	{
		if (Id == UniqueSlotId())
		{
			AddUnique();
		}
		else if (const FBSItemDef* Item = Catalog.Find(Id))
		{
			Cards.Add(*Item);
		}
	}
	const FBSItemDef* Fallback = Catalog.Find(Catalog.FallbackItem);
	while (Cards.Num() < Request.Count)
	{
		if (bUniques) { AddUnique(); }
		else if (Fallback) { Cards.Add(*Fallback); }
		else { break; }
	}
	return Cards;
}

void BSLootOffer::DropUnreadyBlends(TArray<FBSItemDef>& Items, const FBSItemCatalog& Catalog, const FBSInventory& Owned)
{
	const auto Holds = [&Catalog, &Owned](const FString& Family)
	{
		for (const FBSInventory::FEntry& E : Owned.Entries)
		{
			const FBSItemDef* Item = E.Count > 0 ? Catalog.Find(E.Id) : nullptr;
			if (Item && Item->InFamily(Family)) { return true; }
		}
		return false;
	};
	Items.RemoveAll([&Holds](const FBSItemDef& Item) { return Item.IsBlend() && !(Holds(Item.Family) && Holds(Item.With)); });
}

TArray<FString> BSLootOffer::CappedKitStats(const FBSItemCatalog& Catalog, const FString& HeroId, const FBSHeroStats& Stats,
	const FBSFlatJson& StatsJson)
{
	TArray<FString> Out;
	for (const FBSItemDef& Item : Catalog.Items)
	{
		if (!Item.IsKitItem() || !(Item.Hero == HeroId) || !Catalog.AllowsEffect(Item.Special, HeroId)) { continue; }
		for (const FBSItemStat& S : Item.Stats)
		{
			const FBSStatValue* Stat = Stats.Find(BSStatTools::TargetStat(StatsJson, S.Key));
			if (!Stat || Out.Contains(S.Key)) { continue; }
			const FBSStatBreakdown B = BSStatTools::Breakdown(*Stat);
			if (S.Value < 0.0 ? B.bAtFloor : B.bAtCap) { Out.Add(S.Key); }
		}
	}
	return Out;
}
