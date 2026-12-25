#include "Items/BSWeaponForge.h"

#include "Items/BSItemGesture.h"

#include "BSItemsJson.h"
#include "Core/BSLangue.h"

#include <cmath>

namespace BSForgeRules
{
	/** Comparaison de Godot (`is_equal_approx`) : écart relatif d'un cent-millième. */
	bool NearlySame(float A, float B)
	{
		const float Tolerance = FMath::Max(0.00001f * FMath::Abs(A), 0.00001f);
		return A == B || FMath::Abs(A - B) < Tolerance;
	}

	const TCHAR* const Reroll = TEXT("reroll");
	const TCHAR* const Debt = TEXT("debt");
	const TCHAR* const Pact = TEXT("pact");
	/** Au-delà, le prix de la relance ne grandit plus : il tient dans un entier. */
	constexpr int32 MaxGrowth = 24;

	FBSResourceAmount Price(const TCHAR* Id, int32 Amount)
	{
		FBSResourceAmount P;
		P.Id = Id;
		P.Amount = Amount;
		return P;
	}
}

bool FBSForgeConfig::Load(const FBSFlatJson& ForgeJson, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	const FString File = TEXT("forge.json");
	MaxRank = BSItemsJson::Int(ForgeJson, File, TEXT("max_rank"), OutErrors);
	GoldBase = BSItemsJson::Num(ForgeJson, File, TEXT("cost.gold_base"), OutErrors);
	GoldGrowth = BSItemsJson::Num(ForgeJson, File, TEXT("cost.gold_growth"), OutErrors);
	LateFrom = ForgeJson.IntOr(TEXT("cost.late_from"), 0);
	LateMult = BSProgressionNum::Exact(ForgeJson.NumberOr(TEXT("cost.late_mult"), 1.f));
	MasteryStats = BSItemsJson::Numbers(ForgeJson, TEXT("mastery.stats"));
	MasteryLine = ForgeJson.TextOr(TEXT("mastery.line"), FString());
	MutationGold = BSItemsJson::Int(ForgeJson, File, TEXT("mutations.gold"), OutErrors);
	MutationBones = BSItemsJson::Int(ForgeJson, File, TEXT("mutations.bones"), OutErrors);
	MutationRanks.Reset();
	for (const float R : ForgeJson.Numbers(TEXT("mutations.ranks")))
	{
		MutationRanks.Add(BSProgressionNum::Round(R));
	}
	if (MutationRanks.IsEmpty()) { OutErrors.Add(TEXT("forge.json > mutations.ranks : liste vide ou absente")); }
	Mutations.Reset();
	for (const FString& Id : BSItemsJson::Children(ForgeJson, TEXT("mutations.list")))
	{
		const FString Root = FString(TEXT("mutations.list.")) + Id;
		FBSForgeMutation M;
		M.Id = Id;
		M.Label = ForgeJson.TextOr(Root + TEXT(".label"), Id);
		M.Stats = BSItemsJson::Numbers(ForgeJson, Root + TEXT(".stats"));
		M.Desc = ForgeJson.TextOr(Root + TEXT(".desc"), FString());
		M.Hero = ForgeJson.TextOr(Root + TEXT(".hero"), FString());
		M.Pair = ForgeJson.TextOr(Root + TEXT(".pair"), FString());
		M.Special = ForgeJson.TextOr(Root + TEXT(".special"), FString());
		M.Toll = ForgeJson.TextOr(Root + TEXT(".toll"), FString());
		Mutations.Add(M);
	}
	const auto Whole = [&ForgeJson](const TCHAR* Key)
	{
		TArray<int32> Out;
		for (const float N : ForgeJson.Numbers(Key)) { Out.Add(BSProgressionNum::Round(N)); }
		return Out;
	};
	MutationMax = ForgeJson.IntOr(TEXT("mutations.max"), 0);
	MutationGolds = Whole(TEXT("mutations.gold_each"));
	RerollRank = ForgeJson.IntOr(TEXT("reroll.rank"), 0);
	RerollGold = BSProgressionNum::Exact(ForgeJson.NumberOr(TEXT("reroll.gold"), 0.f));
	RerollGrowth = BSProgressionNum::Exact(ForgeJson.NumberOr(TEXT("reroll.growth"), 1.f));
	DebtDust = Whole(TEXT("debt.dust"));
	DebtHealth = BSProgressionNum::Exact(ForgeJson.NumberOr(TEXT("debt.max_health_x"), 1.f));
	DebtSpecial = ForgeJson.TextOr(TEXT("debt.special"), FString());
	PactSpecial = ForgeJson.TextOr(TEXT("debt.pact.special"), FString());
	PactLabel = ForgeJson.TextOr(TEXT("debt.pact.label"), FString());
	PactDesc = ForgeJson.TextOr(TEXT("debt.pact.desc"), FString());
	PactStats = BSItemsJson::Numbers(ForgeJson, TEXT("debt.pact.stats"));
	BurnAsh = Whole(TEXT("burn.ash"));
	BurnRarities = ForgeJson.Texts(TEXT("burn.rarities"));
	Embers.Reset();
	EmberNames.Reset();
	EmberTexts.Reset();
	for (const FString& Family : BSItemsJson::Children(ForgeJson, TEXT("burn.embers")))
	{
		FBSTextPair P;
		P.Key = Family;
		const FString Root = FString(TEXT("burn.embers.")) + Family;
		P.Value = ForgeJson.TextOr(Root + TEXT(".special"), FString());
		Embers.Add(P);
		P.Value = ForgeJson.TextOr(Root + TEXT(".label"), Family);
		EmberNames.Add(P);
		P.Value = ForgeJson.TextOr(Root + TEXT(".desc"), FString());
		EmberTexts.Add(P);
	}
	Heroes.Reset();
	for (const FString& HeroId : BSItemsJson::Children(ForgeJson, TEXT("heroes")))
	{
		const FString Root = FString(TEXT("heroes.")) + HeroId;
		FBSForgeHero H;
		H.HeroId = HeroId;
		H.Weapon = ForgeJson.TextOr(Root + TEXT(".weapon"), HeroId);
		const int32 Count = ForgeJson.ArrayNum(Root + TEXT(".tracks"));
		for (int32 i = 0; i < Count; ++i)
		{
			const FString TrackRoot = FBSFlatJson::Key(Root + TEXT(".tracks"), i);
			FBSForgeTrack T;
			T.Id = ForgeJson.TextOr(TrackRoot + TEXT(".id"), FString());
			T.Label = ForgeJson.TextOr(TrackRoot + TEXT(".label"), T.Id);
			T.Desc = ForgeJson.TextOr(TrackRoot + TEXT(".desc"), FString());
			T.Stats = BSItemsJson::Numbers(ForgeJson, TrackRoot + TEXT(".stats"));
			T.MaxRank = BSItemsJson::Int(ForgeJson, File, TrackRoot + TEXT(".max"), OutErrors);
			if (T.Id.IsEmpty()) { OutErrors.Add(File + TEXT(" > ") + TrackRoot + TEXT(".id : texte manquant")); }
			H.Tracks.Add(T);
		}
		Heroes.Add(H);
	}
	if (Heroes.IsEmpty()) { OutErrors.Add(TEXT("forge.json > heroes : section absente")); }
	Enchants.Load(ForgeJson, OutErrors);
	return OutErrors.Num() == Before;
}

double FBSForgeConfig::PactHealth() const
{
	for (const FBSItemStat& S : PactStats)
	{
		if (S.Key == TEXT("max_health_x")) { return S.Value; }
	}
	return 1.0;
}

const FBSForgeHero* FBSForgeConfig::FindHero(const FString& HeroId) const
{
	for (const FBSForgeHero& H : Heroes)
	{
		if (H.HeroId == HeroId) { return &H; }
	}
	return nullptr;
}

const FBSForgeTrack* FBSForgeConfig::FindTrack(const FString& HeroId, const FString& TrackId) const
{
	if (const FBSForgeHero* H = FindHero(HeroId))
	{
		for (const FBSForgeTrack& T : H->Tracks)
		{
			if (T.Id == TrackId) { return &T; }
		}
	}
	return nullptr;
}

const FBSForgeMutation* FBSForgeConfig::FindMutation(const FString& Id) const
{
	for (const FBSForgeMutation& M : Mutations)
	{
		if (M.Id == Id) { return &M; }
	}
	return nullptr;
}

bool FBSForgeConfig::HasOwnMutations(const FString& HeroId) const
{
	for (const FBSForgeMutation& M : Mutations)
	{
		if (!M.Hero.IsEmpty() && M.Hero == HeroId) { return true; }
	}
	return false;
}

TArray<FBSResourceAmount> FBSForgeConfig::RankCost(int32 Rank) const
{
	TArray<FBSResourceAmount> Out;
	Out.Add(BSForgeRules::Price(TEXT("gold"), BSProgressionNum::Ceil(GoldBase * std::pow(GoldGrowth, Rank) * (LateFrom > 0 && Rank >= LateFrom ? LateMult : 1.0))));
	Out.Add(BSForgeRules::Price(TEXT("ferrite"), Rank + 1));
	return Out;
}

int32 FBSForgeConfig::MutationRankFor(int32 OwnedMutations) const
{
	return MutationRanks.IsEmpty() ? 0 : MutationRanks[FMath::Min(OwnedMutations, MutationRanks.Num() - 1)];
}

// --- Arme ------------------------------------------------------------------------------------------------------------

bool FBSWeaponForge::IsTrack(const FString& Action, FString& OutTrackId)
{
	const FString Prefix = TEXT("track:");
	if (!Action.StartsWith(Prefix))
	{
		return false;
	}
	OutTrackId = Action.Mid(Prefix.Len(), Action.Len() - Prefix.Len());
	return true;
}

int32 FBSWeaponForge::WeaponRank() const
{
	int32 Total = 0;
	for (const FBSForgeSnapshot::FTrack& T : State.Tracks) { Total += T.Rank; }
	return Total;
}

int32 FBSWeaponForge::TrackRank(const FString& TrackId) const
{
	for (const FBSForgeSnapshot::FTrack& T : State.Tracks)
	{
		if (T.Id == TrackId) { return T.Rank; }
	}
	return 0;
}

TArray<FBSResourceAmount> FBSWeaponForge::CostOf(const FString& Action) const
{
	FString TrackId;
	if (IsTrack(Action, TrackId))
	{
		return Config->RankCost(WeaponRank());
	}
	TArray<FBSResourceAmount> Out;
	if (Action == BSForgeRules::Reroll)
	{
		Out.Add(BSForgeRules::Price(TEXT("gold"), BSProgressionNum::Ceil(Config->RerollGold * std::pow(Config->RerollGrowth, FMath::Min(State.Rerolls, BSForgeRules::MaxGrowth)))));
		return Out;
	}
	if (Action == BSForgeRules::Debt || Action == BSForgeRules::Pact)
	{
		if (Config->DebtDust.Num() > 0) { Out.Add(BSForgeRules::Price(TEXT("rift_dust"), Config->DebtDust[FMath::Min(State.Debts, Config->DebtDust.Num() - 1)])); }
		return Out;
	}
	Out.Add(BSForgeRules::Price(TEXT("gold"), Config->MutationGolds.IsEmpty() ? Config->MutationGold : Config->MutationGolds[FMath::Min(State.Mutations.Num(), Config->MutationGolds.Num() - 1)]));
	Out.Add(BSForgeRules::Price(TEXT("bones"), Config->MutationBones));
	return Out;
}

EBSForgeRefusal FBSWeaponForge::Refusal(const FString& Action, const FString& HeroId) const
{
	FString TrackId;
	if (IsTrack(Action, TrackId))
	{
		const FBSForgeTrack* Track = Config->FindTrack(HeroId, TrackId);
		if (Track == nullptr) { return EBSForgeRefusal::Unknown; }
		if (WeaponRank() >= Config->MaxRank) { return EBSForgeRefusal::MaxRank; }
		if (TrackRank(TrackId) >= Track->MaxRank) { return EBSForgeRefusal::TrackMax; }
	}
	else if (Action == BSForgeRules::Reroll)
	{
		if (bBasic || Config->RerollGold <= 0.0) { return EBSForgeRefusal::Unknown; }
		if (WeaponRank() < Config->RerollRankNeeded()) { return EBSForgeRefusal::WeaponUnfinished; }
	}
	else if (Action == BSForgeRules::Debt)
	{
		if (bBasic || Config->DebtDust.IsEmpty()) { return EBSForgeRefusal::Unknown; }
		if (HasPact()) { return EBSForgeRefusal::PathClosed; }
		if (State.Debts >= Config->DebtDust.Num()) { return EBSForgeRefusal::DebtMax; }
	}
	else if (Action == BSForgeRules::Pact)
	{
		if (bBasic || Config->DebtDust.IsEmpty() || Config->PactSpecial.IsEmpty()) { return EBSForgeRefusal::Unknown; }
		if (State.Debts > 0) { return EBSForgeRefusal::PathClosed; }
		if (HasPact()) { return EBSForgeRefusal::DebtMax; }
	}
	else
	{
		const FBSForgeMutation* Wanted = Config->FindMutation(Action);
		if (Wanted == nullptr || !Offers(*Wanted, HeroId)) { return EBSForgeRefusal::Unknown; }
		if (State.Mutations.Contains(Action)) { return EBSForgeRefusal::MutationActive; }
		for (const FString& Id : State.Mutations)
		{
			const FBSForgeMutation* Taken = Config->FindMutation(Id);
			if (Taken && !Taken->Pair.IsEmpty() && Taken->Pair == Wanted->Pair && Taken->Hero == Wanted->Hero) { return EBSForgeRefusal::PathClosed; }
		}
		if (Config->MutationMax > 0 && !bBasic && State.Mutations.Num() >= Config->MutationMax) { return EBSForgeRefusal::MutationMax; }
		if (WeaponRank() < Config->MutationRankFor(State.Mutations.Num())) { return EBSForgeRefusal::RankRequired; }
	}
	return Wallet->CanAfford(CostOf(Action)) ? EBSForgeRefusal::None : EBSForgeRefusal::Cost;
}

TArray<FBSItemStat> FBSWeaponForge::NextRankStats(const FBSForgeTrack& Track) const
{
	TArray<FBSItemStat> Out = Track.Stats;
	if (TrackRank(Track.Id) + 1 == Track.MaxRank)
	{
		for (const FBSItemStat& S : Config->MasteryStats) { Out.Add(S); }
	}
	return Out;
}

const TArray<FBSItemStat>* FBSWeaponForge::StatsOf(const FString& Action, const FString& HeroId) const
{
	FString TrackId;
	if (IsTrack(Action, TrackId))
	{
		const FBSForgeTrack* Track = Config->FindTrack(HeroId, TrackId);
		return Track ? &Track->Stats : nullptr;
	}
	const FBSForgeMutation* Mutation = Config->FindMutation(Action);
	return Mutation ? &Mutation->Stats : nullptr;
}

bool FBSWeaponForge::ChangesSomething(const FString& Action, const FString& HeroId, const FBSHeroStats& Stats) const
{
	// Une mutation qui change un geste sert toujours, même si sa contrepartie n'a plus rien à prendre
	const FBSForgeMutation* Mutation = Config->FindMutation(Action);
	if (Mutation && !Mutation->Special.IsEmpty()) { return true; }
	const TArray<FBSItemStat>* ItemStats = StatsOf(Action, HeroId);
	return ItemStats == nullptr || Moves(*ItemStats, Stats);
}

bool FBSWeaponForge::Moves(const TArray<FBSItemStat>& ItemStats, const FBSHeroStats& Stats) const
{
	if (ItemStats.IsEmpty())
	{
		return true;
	}
	FBSHeroStats Preview = Stats;
	StatMap->Apply(Preview, ItemStats, TEXT("item:forge_preview"));
	for (const FBSItemStat& S : ItemStats)
	{
		const FBSItemStatTarget* T = StatMap->Find(S.Key);
		if (T == nullptr || !BSForgeRules::NearlySame(Stats.Get(T->Stat), Preview.Get(T->Stat)))
		{
			return true;
		}
	}
	return false;
}

EBSForgeRefusal FBSWeaponForge::BuyRefusal(const FString& Action, const FBSForgeAccess& Access, const FString& HeroId,
	const FBSHeroStats& Stats) const
{
	if (!Access.IsOpen())
	{
		return EBSForgeRefusal::Unavailable;
	}
	const EBSForgeRefusal Reason = Refusal(Action, HeroId);
	return Reason == EBSForgeRefusal::None && !ChangesSomething(Action, HeroId, Stats) ? EBSForgeRefusal::NoEffect : Reason;
}

EBSForgeRefusal FBSWeaponForge::Buy(const FString& Action, const FBSForgeAccess& Access, const FString& HeroId, FBSHeroStats& Stats)
{
	const EBSForgeRefusal Reason = BuyRefusal(Action, Access, HeroId, Stats);
	if (Reason != EBSForgeRefusal::None)
	{
		return Reason;
	}
	if (!Wallet->Spend(CostOf(Action)))
	{
		return EBSForgeRefusal::Cost;
	}
	FString TrackId;
	if (IsTrack(Action, TrackId))
	{
		bool bFound = false;
		for (FBSForgeSnapshot::FTrack& T : State.Tracks)
		{
			if (T.Id == TrackId)
			{
				++T.Rank;
				bFound = true;
			}
		}
		if (!bFound)
		{
			FBSForgeSnapshot::FTrack T;
			T.Id = TrackId;
			T.Rank = 1;
			State.Tracks.Add(T);
		}
	}
	else if (Action == BSForgeRules::Reroll)
	{
		++State.Rerolls;
		return EBSForgeRefusal::None;
	}
	else if (Action == BSForgeRules::Debt)
	{
		++State.Debts;
		if (!Config->DebtSpecial.IsEmpty()) { State.Gifts.Add(Config->DebtSpecial); }
	}
	else if (Action == BSForgeRules::Pact) { State.Gifts.Add(Config->PactSpecial); }
	else
	{
		State.Mutations.Add(Action);
		const FBSForgeMutation* Bought = Config->FindMutation(Action);
		if (Bought && !Bought->Special.IsEmpty()) { State.Gifts.Add(Bought->Special); }
	}
	Apply(Stats, HeroId);
	return EBSForgeRefusal::None;
}

// --- Renfort d'un pouvoir ----------------------------------------------------------------------------------------------

const FBSForgeSnapshot::FEnchant* FBSWeaponForge::FindEnchant(const FString& ItemId) const
{
	for (const FBSForgeSnapshot::FEnchant& E : State.Enchants)
	{
		if (E.ItemId == ItemId) { return &E; }
	}
	return nullptr;
}

const FBSForgeSnapshot::FOffer* FBSWeaponForge::FindOffer(const FString& ItemId) const
{
	for (const FBSForgeSnapshot::FOffer& O : State.Offers)
	{
		if (O.ItemId == ItemId) { return &O; }
	}
	return nullptr;
}

TArray<FBSForgeItemRow> FBSWeaponForge::EnchantRows(const FBSHeroInventory& Items) const
{
	TArray<FBSForgeItemRow> Out;
	for (const FBSInventory::FEntry& Entry : Items.Counts().Entries)
	{
		// Le nom et la rareté du premier exemplaire pris, comme Godot
		const FBSItemDef* First = nullptr;
		for (const FBSItemDef& Item : Items.Picked())
		{
			if (Item.Id == Entry.Id) { First = &Item; break; }
		}
		if (First == nullptr || Entry.Count <= 0) { continue; }
		FBSForgeItemRow Row;
		Row.Id = Entry.Id;
		Row.Name = First->Name;
		Row.Rarity = First->Rarity;
		Row.Count = Entry.Count;
		if (const FBSForgeSnapshot::FEnchant* E = FindEnchant(Entry.Id))
		{
			const FBSEnchantDef* Def = Config->Enchants.Find(E->EnchantId);
			Row.EnchantId = E->EnchantId;
			Row.EnchantLabel = Def ? Def->Label : FString();
		}
		Out.Add(Row);
	}
	return Out;
}

TArray<FString> FBSWeaponForge::EnchantChoices(const FString& ItemId, const FBSHeroInventory& Items, FBSGameRng* Rng)
{
	const FBSItemDef* Item = Items.Owned(ItemId);
	if (Item == nullptr || FindEnchant(ItemId) != nullptr)
	{
		return TArray<FString>();
	}
	if (const FBSForgeSnapshot::FOffer* Kept = FindOffer(ItemId))
	{
		return Kept->Choices;
	}
	if (Rng == nullptr)
	{
		return TArray<FString>();
	}
	FBSForgeSnapshot::FOffer Offer;
	Offer.ItemId = ItemId;
	Offer.Choices = Config->Enchants.Draw(*Rng, Item->Family);
	State.Offers.Add(Offer);
	return Offer.Choices;
}

EBSForgeRefusal FBSWeaponForge::EnchantRefusal(const FString& ItemId, const FString& EnchantId, const FBSForgeAccess& Access,
	const FBSHeroInventory& Items) const
{
	if (!Access.IsOpen()) { return EBSForgeRefusal::Unavailable; }
	if (Items.Counts().Count(ItemId) <= 0) { return EBSForgeRefusal::EnchantNotOwned; }
	if (FindEnchant(ItemId) != nullptr) { return EBSForgeRefusal::Enchanted; }
	const FBSForgeSnapshot::FOffer* Offer = FindOffer(ItemId);
	if (Offer == nullptr || !Offer->Choices.Contains(EnchantId)) { return EBSForgeRefusal::EnchantNotOffered; }
	return Wallet->CanAfford(Config->Enchants.Cost) ? EBSForgeRefusal::None : EBSForgeRefusal::Cost;
}

EBSForgeRefusal FBSWeaponForge::EnchantBuyRefusal(const FString& ItemId, const FString& EnchantId, const FBSForgeAccess& Access,
	const FBSHeroInventory& Items, const FBSHeroStats& Stats) const
{
	const EBSForgeRefusal Reason = EnchantRefusal(ItemId, EnchantId, Access, Items);
	if (Reason != EBSForgeRefusal::None)
	{
		return Reason;
	}
	const FBSItemDef* Item = Items.Owned(ItemId);
	return Moves(Config->Enchants.StatsFor(EnchantId, Item ? Item->Rarity : FString(TEXT("commun"))), Stats) ? EBSForgeRefusal::None : EBSForgeRefusal::NoEffect;
}

EBSForgeRefusal FBSWeaponForge::BuyEnchant(const FString& ItemId, const FString& EnchantId, const FBSForgeAccess& Access,
	const FBSHeroInventory& Items, FBSHeroStats& Stats)
{
	const EBSForgeRefusal Reason = EnchantBuyRefusal(ItemId, EnchantId, Access, Items, Stats);
	if (Reason != EBSForgeRefusal::None)
	{
		return Reason;
	}
	if (!Wallet->Spend(Config->Enchants.Cost))
	{
		return EBSForgeRefusal::Cost;
	}
	const FBSItemDef* Item = Items.Owned(ItemId);
	FBSForgeSnapshot::FEnchant E;
	E.ItemId = ItemId;
	E.EnchantId = EnchantId;
	E.Rarity = Item ? Item->Rarity : FString(TEXT("commun"));
	State.Enchants.Add(E);
	State.Offers.RemoveAll([Sold = E.ItemId](const FBSForgeSnapshot::FOffer& O) { return O.ItemId == Sold; });
	Apply(Stats, Items.HeroId());
	return EBSForgeRefusal::None;
}

// --- Mutations d'un héros, Brasier ----------------------------------------------------------------------------------------

bool FBSWeaponForge::Offers(const FBSForgeMutation& Mutation, const FString& HeroId) const
{
	return !bBasic && Config->HasOwnMutations(HeroId) ? Mutation.Hero == HeroId : Mutation.Hero.IsEmpty();
}

TArray<const FBSForgeMutation*> FBSWeaponForge::MutationsFor(const FString& HeroId) const
{
	TArray<const FBSForgeMutation*> Out;
	for (const FBSForgeMutation& M : Config->Mutations)
	{
		if (Offers(M, HeroId)) { Out.Add(&M); }
	}
	return Out;
}

FString FBSWeaponForge::EmberOf(const FBSItemDef& Item) const
{
	const FBSItemDef* Known = Catalog && !bBasic && Config->BurnAsh.Num() > 0 ? Catalog->Find(Item.Id) : nullptr;
	if (!Known || Item.IsUnique() || Item.IsKitItem() || Item.IsBlend() || !Config->BurnRarities.Contains(Item.Rarity) || Known->Stats.Num() != Item.Stats.Num())
	{
		return FString();
	}
	for (int32 i = 0; i < Known->Stats.Num(); ++i)
	{
		// Chiffres altérés par le Marchand : le Brasier ne saurait pas quoi retirer
		if (!(Known->Stats[i].Key == Item.Stats[i].Key) || FMath::Abs(Known->Stats[i].Value - Item.Stats[i].Value) > 1e-4) { return FString(); }
	}
	return FBSItemCatalog::TextOf(Config->Embers, Item.Family, FString());
}

TArray<FBSResourceAmount> FBSWeaponForge::BurnCost() const
{
	TArray<FBSResourceAmount> Out;
	if (Config->BurnAsh.Num() > 0) { Out.Add(BSForgeRules::Price(TEXT("ash"), Config->BurnAsh[FMath::Min(State.Burned.Num(), Config->BurnAsh.Num() - 1)])); }
	return Out;
}

EBSForgeRefusal FBSWeaponForge::BurnRefusal(const FString& ItemId, const FBSForgeAccess& Access, const FBSHeroInventory& Items) const
{
	if (!Access.IsOpen()) { return EBSForgeRefusal::Unavailable; }
	const FBSItemDef* Item = Items.Owned(ItemId);
	if (Item == nullptr) { return EBSForgeRefusal::EnchantNotOwned; }
	if (IsBurned(ItemId)) { return EBSForgeRefusal::Burned; }
	if (EmberOf(*Item).IsEmpty()) { return EBSForgeRefusal::NotBurnable; }
	return Wallet->CanAfford(BurnCost()) ? EBSForgeRefusal::None : EBSForgeRefusal::Cost;
}

EBSForgeRefusal FBSWeaponForge::Burn(const FString& ItemId, const FBSForgeAccess& Access, const FBSHeroInventory& Items, FBSHeroStats& Stats)
{
	const EBSForgeRefusal Reason = BurnRefusal(ItemId, Access, Items);
	if (Reason != EBSForgeRefusal::None) { return Reason; }
	if (!Wallet->Spend(BurnCost())) { return EBSForgeRefusal::Cost; }
	const FBSItemDef Item = *Items.Owned(ItemId);
	State.Burned.Add(Item.Id);
	if (!Item.Special.IsEmpty()) { State.Gifts.Add(FString(TEXT("-")) + Item.Special); }
	State.Gifts.Add(EmberOf(Item));
	Apply(Stats, Items.HeroId());
	return EBSForgeRefusal::None;
}

FString FBSForgeNote::Told() const
{
	return Toll.IsEmpty() ? Effect : Effect + TEXT(" ") + BS_SAY("En échange : %s.", Toll);
}

TArray<FBSForgeNote> FBSWeaponForge::Notes(int32 DebtsSpent) const
{
	TArray<FBSForgeNote> Out;
	const FString Folder = TEXT("../../unreal/BestSlayer/Data/forge/");
	for (const FString& Id : State.Mutations)
	{
		const FBSForgeMutation* M = Config->FindMutation(Id);
		if (M == nullptr) { continue; }
		Out.Add(FBSForgeNote{BSLangue::Tr(M->Label), BSLangue::Tr(M->Desc), M->Toll.IsEmpty() ? FString() : FString(BSLangue::Tr(M->Toll)), BS_TR("Mutation"), Folder + TEXT("mut_") + Id + TEXT(".png")});
	}
	for (const FBSTextPair& Ember : Config->Embers)
	{
		int32 Lit = 0;
		for (const FString& Gift : State.Gifts) { Lit += Gift == Ember.Value ? 1 : 0; }
		if (Lit == 0) { continue; }
		const FString Name = BSLangue::Tr(FBSItemCatalog::TextOf(Config->EmberNames, Ember.Key, Ember.Key));
		Out.Add(FBSForgeNote{Lit > 1 ? Name + TEXT(" ×") + FString::FromInt(Lit) : Name, BSLangue::Tr(FBSItemCatalog::TextOf(Config->EmberTexts, Ember.Key, FString())), FString(), BS_TR("Braise"), Folder + TEXT("braise_") + Ember.Key + TEXT(".png")});
	}
	const auto Price = [](double Kept) { return BS_SAY("−%d %% de PV max", FMath::RoundToInt(100.0 * (1.0 - Kept))); };
	if (State.Debts > 0)
	{
		const int32 Left = FMath::Max(State.Debts - DebtsSpent, 0);
		const FString Fate = Left > 0 ? BS_COUNT(Left, "%d restante : elle efface un coup mortel.", "%d restantes : chacune efface un coup mortel.")
			: FString(State.Debts > 1 ? BS_TR("Soldées : elles t’ont relevé.") : BS_TR("Soldée : elle t’a relevé."));
		Out.Add(FBSForgeNote{State.Debts > 1 ? BS_SAY("Dettes de la Faille ×%d", State.Debts) : FString(BS_TR("Dette de la Faille")), Fate, Price(FMath::Pow(Config->DebtHealth, static_cast<double>(State.Debts))), BS_TR("Dette"), Folder + TEXT("dette.png")});
	}
	if (HasPact()) { Out.Add(FBSForgeNote{BSLangue::Tr(Config->PactLabel), BSLangue::Tr(Config->PactDesc), Price(Config->PactHealth()), BS_TR("Dette"), Folder + TEXT("dette_ombre.png")}); }
	return Out;
}

// --- Commun ------------------------------------------------------------------------------------------------------------

void FBSWeaponForge::Apply(FBSHeroStats& Stats, const FString& HeroId) const
{
	Stats.RemoveSource(Source());
	if (const FBSForgeHero* Hero = Config->FindHero(HeroId))
	{
		for (const FBSForgeTrack& Track : Hero->Tracks)
		{
			const int32 Ranks = TrackRank(Track.Id);
			if (Ranks > 0) { StatMap->Apply(Stats, Track.Stats, Source(), Ranks); }
			if (Ranks > 0 && Ranks >= Track.MaxRank) { StatMap->Apply(Stats, Config->MasteryStats, Source()); }
		}
	}
	for (const FString& Id : State.Mutations)
	{
		if (const FBSForgeMutation* M = Config->FindMutation(Id)) { StatMap->Apply(Stats, M->Stats, Source()); }
	}
	for (const FString& Id : State.Burned)
	{
		// Un exemplaire en moins : l'inverse exact de ce qu'il avait posé
		if (const FBSItemDef* Item = Catalog ? Catalog->Find(Id) : nullptr) { StatMap->Apply(Stats, Item->Stats, Source(), -1); }
	}
	if (HasPact()) { StatMap->Apply(Stats, Config->PactStats, Source()); }
	if (State.Debts > 0)
	{
		FBSItemStat Price;
		Price.Key = TEXT("max_health_x");
		Price.Value = Config->DebtHealth;
		StatMap->Apply(Stats, {Price}, Source(), State.Debts);
	}
	for (const FBSForgeSnapshot::FEnchant& E : State.Enchants)
	{
		const TArray<FBSItemStat> Bonus = Config->Enchants.StatsFor(E.EnchantId, E.Rarity);
		const FString BonusSource = FBSEnchantments::Source(E.ItemId);
		if (!StatMap->HasSource(Stats, Bonus, BonusSource)) { StatMap->Apply(Stats, Bonus, BonusSource); }
	}
}

FString FBSWeaponForge::RefusalText(EBSForgeRefusal Reason, const TArray<FBSResourceAmount>& Cost) const
{
	// Mêmes phrases que assets/i18n/fr.po (forge.*)
	switch (Reason)
	{
	case EBSForgeRefusal::None: return FString();
	case EBSForgeRefusal::Unavailable: break;
	case EBSForgeRefusal::Unknown: return BS_TR("Service inconnu");
	case EBSForgeRefusal::MaxRank: return BS_TR("Arme au rang maximal");
	case EBSForgeRefusal::TrackMax: return BS_TR("Voie au maximum");
	case EBSForgeRefusal::MutationActive: return BS_TR("Mutation active");
	case EBSForgeRefusal::RankRequired:
		return BS_SAY("Arme +%d requise", Config->MutationRankFor(State.Mutations.Num()));
	case EBSForgeRefusal::Cost:
	{
		// Vide si le joueur a gagné de quoi payer depuis le refus : la phrase générale sert alors
		const FString Missing = Wallet->Refusal(Cost);
		if (!Missing.IsEmpty()) { return BSLangue::Show(Missing); }
		break;
	}
	case EBSForgeRefusal::NoEffect: return BS_TR("Sans effet : déjà au maximum");
	case EBSForgeRefusal::EnchantNotOwned: return BS_TR("Objet absent");
	case EBSForgeRefusal::Enchanted: return BS_TR("Déjà enchanté");
	case EBSForgeRefusal::EnchantNotOffered: return BS_TR("Proposition expirée");
	case EBSForgeRefusal::PathClosed: return BS_TR("Tu as pris l’autre voie");
	case EBSForgeRefusal::MutationMax: return BS_TR("Deux mutations par partie");
	case EBSForgeRefusal::WeaponUnfinished: return BS_SAY("Arme +%d requise", Config->RerollRankNeeded());
	case EBSForgeRefusal::DebtMax: return BS_TR("La Faille ne prête plus");
	case EBSForgeRefusal::NotBurnable: return BS_TR("Cet objet ne brûle pas");
	case EBSForgeRefusal::Burned: return BS_TR("Déjà brûlé");
	case EBSForgeRefusal::Count: break;
	}
	return BS_TR("Le forgeron est disponible entre les vagues");
}

void FBSWeaponForge::Restore(const FBSForgeSnapshot& Data)
{
	// Copie : Data peut être l'instantané de cette forge
	const FBSForgeSnapshot Saved = Data;
	State = FBSForgeSnapshot();
	TArray<FBSForgeSnapshot::FTrack> Sorted = Saved.Tracks;
	Sorted.Sort([](const FBSForgeSnapshot::FTrack& A, const FBSForgeSnapshot::FTrack& B) { return BSProgressionNum::Less(A.Id, B.Id); });
	int32 RanksLeft = Config->MaxRank;
	for (FBSForgeSnapshot::FTrack T : Sorted)
	{
		T.Rank = FMath::Clamp(T.Rank, 0, RanksLeft);
		RanksLeft -= T.Rank;
		if (T.Rank > 0) { State.Tracks.Add(T); }
	}
	for (const FString& Id : Saved.Mutations)
	{
		const FBSForgeMutation* Kept = Config->FindMutation(Id);
		bool bOpen = Kept != nullptr && !State.Mutations.Contains(Id) && WeaponRank() >= Config->MutationRankFor(State.Mutations.Num());
		for (int32 i = 0; bOpen && i < State.Mutations.Num(); ++i)
		{
			// Deux voies d'une même paire ne tiennent pas ensemble, même dans une sauvegarde retouchée
			const FBSForgeMutation* Other = Config->FindMutation(State.Mutations[i]);
			bOpen = Kept->Pair.IsEmpty() || !Other || Other->Pair != Kept->Pair || Other->Hero != Kept->Hero;
		}
		if (bOpen)
		{
			State.Mutations.Add(Id);
		}
	}
	for (const FBSForgeSnapshot::FEnchant& E : Saved.Enchants)
	{
		if (Config->Enchants.Find(E.EnchantId) && FindEnchant(E.ItemId) == nullptr) { State.Enchants.Add(E); }
	}
	for (const FBSForgeSnapshot::FOffer& O : Saved.Offers)
	{
		if (FindEnchant(O.ItemId) != nullptr || FindOffer(O.ItemId) != nullptr) { continue; }
		FBSForgeSnapshot::FOffer Kept;
		Kept.ItemId = O.ItemId;
		for (const FString& Id : O.Choices)
		{
			if (Config->Enchants.Find(Id)) { Kept.Choices.Add(Id); }
		}
		State.Offers.Add(Kept);
	}
	State.Rerolls = FMath::Clamp(Saved.Rerolls, 0, 1000);
	State.Debts = FMath::Clamp(Saved.Debts, 0, Config->DebtDust.Num());
	for (const FString& Id : Saved.Burned)
	{
		if (Catalog && Catalog->Find(Id) && !State.Burned.Contains(Id)) { State.Burned.Add(Id); }
	}
	for (const FString& Gift : Saved.Gifts)
	{
		if (Gift.StartsWith(TEXT("-")) || FBSItemGesture::IsGestureTag(Gift) || Gift == Config->DebtSpecial) { State.Gifts.Add(Gift); }
	}
}
