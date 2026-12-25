#include "Progression/BSRunProgression.h"
#include "Core/BSLangue.h"

#include "Core/BSRunSave.h"
#include "Progression/BSProgressionNum.h"

namespace BSRunProgressionDetail
{
	/** Tirages au plus pour remplacer une carte devenue invalide ; au-delà, elle est retirée. */
	constexpr int32 ReplaceTries = 8;

	FString LevelSource(int32 Level) { return FString(TEXT("level:")) + FString::FromInt(Level); }
	FString ItemSource(const FBSItemDef& Item) { return FString(TEXT("item:")) + Item.Id; }

	/** Coupe Text au caractère Sep ; morceaux vides ignorés. */
	void SplitInto(const FString& Text, TCHAR Sep, TArray<FString>& Out)
	{
		const TCHAR* Chars = *Text;
		int32 From = 0;
		for (int32 i = 0; i <= Text.Len(); ++i)
		{
			if (i == Text.Len() || Chars[i] == Sep)
			{
				if (i > From) { Out.Add(Text.Mid(From, i - From)); }
				From = i + 1;
			}
		}
	}

	bool HasCard(const TArray<FBSItemDef>& Cards, const FString& Id)
	{
		for (const FBSItemDef& Card : Cards)
		{
			if (Card.Id == Id) { return true; }
		}
		return false;
	}
}

bool FBSProgressionData::Load(const FBSFlatJson& LootItems, const FBSFlatJson& Progression, const FBSFlatJson& Currencies,
	const FBSFlatJson& MutatorsJson, const FBSFlatJson& StatsJson, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	Items.Load(LootItems, OutErrors);
	Offers.Load(Progression, OutErrors);
	Xp.Load(Progression, OutErrors);
	Wallet.Load(Currencies, OutErrors);
	Drops.Load(Currencies, OutErrors);
	Mutators.Load(MutatorsJson, OutErrors);
	Stats = StatsJson;
	if (!Stats.HasObject(TEXT("item_stat_map"))) { OutErrors.Add(TEXT("stats.json > item_stat_map : absent")); }
	return OutErrors.Num() == Before;
}

bool FBSProgressionData::LoadDuel(const IBSPvpNumbers& PvpItems, TArray<FString>& OutErrors)
{
	const bool bOk = Duel.Load(PvpItems, OutErrors);
	Items.DuelItems.Reset();
	for (const FBSPvpCards::FBase& C : Duel.GetBase()) { Items.DuelItems.Add(C.Item); }
	for (const FBSPvpCards::FSpecial& C : Duel.GetSpecials()) { Items.DuelItems.Add(C.Item); }
	return bOk;
}

void FBSRunProgression::Begin(uint64 Seed, const FString& Mode)
{
	bDuelCards = Data->Duel.bOn && Mode == TEXT("debordement");
	Players.Reset();
	LootShare = 0;
	Ledger.Reset();
	Rerolls.Reset(Data->Offers.RerollsPerGame);
	Rng.BeginMatch(Seed);
	bRunning = true;
	TArray<FString> Ids;
	if (FBSGameRng* Stream = Rng.Stream(TEXT("mutators"))) { Ids = Data->Mutators.Draw(Mode, *Stream, LockedMutators); }
	ActiveMutators = FBSMutatorSet(Data->Mutators, Ids);
}

void FBSRunProgression::End()
{
	bRunning = false;
	Ledger.CancelAll();
	for (FBSPlayerProgress& P : Players) { P.Wallet.Clear(); }
	Rng.EndMatch();
}

void FBSRunProgression::SetMutators(const TArray<FString>& Ids)
{
	for (FBSPlayerProgress& P : Players)
	{
		if (P.Stats) { ActiveMutators.RemoveFrom(*P.Stats); }
	}
	ActiveMutators = FBSMutatorSet(Data->Mutators, Ids);
	for (FBSPlayerProgress& P : Players)
	{
		if (P.Stats) { ActiveMutators.ApplyTo(*P.Stats, EBSMutatorSide::Players); }
	}
}

void FBSRunProgression::AddTrials(const TArray<FString>& Trials, uint64 Seed, const FString& Mode)
{
	if (Trials.Num() == 0) { return; }
	TArray<FString> All;
	if (Mode.IsEmpty())
	{
		for (const FBSMutatorDef& M : ActiveMutators.Active()) { All.Add(M.Id); }
	}
	else
	{
		TArray<FString> Out = LockedMutators;
		for (const FBSMutatorDef& M : Data->Mutators.Mutators)
		{
			for (const FString& Trial : Trials) { if (Data->Mutators.AreIncompatible(M.Id, Trial)) { Out.Add(M.Id); } }
		}
		FBSRngStreams Fresh;
		Fresh.BeginMatch(Seed);
		if (FBSGameRng* Stream = Fresh.Stream(TEXT("mutators"))) { All = Data->Mutators.Draw(Mode, *Stream, Out); }
	}
	for (const FString& T : Trials) { All.Add(T); }
	SetMutators(All);
}

bool FBSRunProgression::AddPlayer(int32 Slot, const FString& HeroId)
{
	if (!bRunning || Slot < 1 || Slot > FBSRngStreams::MaxSlot || HeroId.IsEmpty() || Player(Slot))
	{
		return false;
	}
	FBSPlayerProgress& P = Players.AddDefaulted_GetRef();
	P.Slot = Slot;
	P.HeroId = HeroId;
	P.Wallet = FBSWallet(Data->Wallet);
	return true;
}

void FBSRunProgression::RemovePlayer(int32 Slot)
{
	Ledger.CancelSlot(Slot);
	Players.RemoveAll([Slot](const FBSPlayerProgress& P) { return P.Slot == Slot; });
}

const FBSPlayerProgress* FBSRunProgression::Player(int32 Slot) const
{
	for (const FBSPlayerProgress& P : Players)
	{
		if (P.Slot == Slot) { return &P; }
	}
	return nullptr;
}

FBSPlayerProgress* FBSRunProgression::FindPlayer(int32 Slot)
{
	for (FBSPlayerProgress& P : Players)
	{
		if (P.Slot == Slot) { return &P; }
	}
	return nullptr;
}

void FBSRunProgression::SetAlive(int32 Slot, bool bAlive)
{
	if (FBSPlayerProgress* P = FindPlayer(Slot)) { P->bAlive = bAlive; }
}

void FBSRunProgression::ApplyLevelBonus(FBSPlayerProgress& P, int32 Level) const
{
	if (!P.Stats)
	{
		return;
	}
	const FString Source = BSRunProgressionDetail::LevelSource(Level);
	P.Stats->RemoveSource(Source);
	P.Stats->AddModifier(TEXT("max_health"), EBSStatLayer::Flat, Data->Xp.LevelBonusHealth, Source);
	P.Stats->AddModifier(TEXT("damage_mult"), EBSStatLayer::Add, Data->Xp.LevelBonusDamageAdd, Source);
}

void FBSRunProgression::AttachStats(int32 Slot, FBSHeroStats* Stats)
{
	FBSPlayerProgress* P = FindPlayer(Slot);
	if (!P)
	{
		return;
	}
	P->Stats = Stats;
	if (!Stats)
	{
		return;
	}
	ActiveMutators.ApplyTo(*Stats, EBSMutatorSide::Players);
	for (int32 L = 2; L <= P->Level; ++L) { ApplyLevelBonus(*P, L); }
	// Retirer d'abord : rebrancher les mêmes stats ne doit rien doubler
	for (const FBSItemDef& Item : P->Picked) { Stats->RemoveSource(BSRunProgressionDetail::ItemSource(Item)); }
	for (const FBSItemDef& Item : P->Picked)
	{
		BSStatTools::ApplyItem(*Stats, Data->Stats, Item, BSRunProgressionDetail::ItemSource(Item));
	}
}

void FBSRunProgression::StripStats()
{
	for (FBSPlayerProgress& P : Players)
	{
		if (!P.Stats) { continue; }
		ActiveMutators.RemoveFrom(*P.Stats);
		for (int32 L = 2; L <= P.Level; ++L) { P.Stats->RemoveSource(BSRunProgressionDetail::LevelSource(L)); }
		for (const FBSItemDef& Item : P.Picked) { P.Stats->RemoveSource(BSRunProgressionDetail::ItemSource(Item)); }
		P.Stats = nullptr;
	}
}

int32 FBSRunProgression::AddXp(int32 Slot, int32 Amount)
{
	FBSPlayerProgress* P = FindPlayer(Slot);
	if (!bRunning || !P || (!P->bAlive && Data->Xp.DownedShare <= 0.f) || Amount <= 0)
	{
		return 0;
	}
	const int32 From = P->Level;
	const FBSXpGain Gain = Data->Xp.Add(P->Level, P->Xp, Amount);
	P->Level = Gain.Level;
	P->Xp = Gain.Xp;
	for (int32 L = From + 1; L <= Gain.Level; ++L) { ApplyLevelBonus(*P, L); }
	// L'état est complet avant d'appeler qui que ce soit : un écouteur peut ouvrir une offre
	for (int32 L = From + 1; L <= Gain.Level; ++L)
	{
		if (Events.LeveledUp) { Events.LeveledUp(Slot, L); }
	}
	if (Events.XpChanged) { Events.XpChanged(Slot); }
	return Gain.LevelsGained;
}

int32 FBSRunProgression::XpNeeded(int32 Slot) const
{
	const FBSPlayerProgress* P = Player(Slot);
	return P ? Data->Xp.Cost(P->Level) : 0;
}

float FBSRunProgression::PickupRadiusM(int32 Slot) const
{
	const FBSPlayerProgress* P = Player(Slot);
	return Data->Xp.PickupRadiusM + (P && P->Stats ? P->Stats->Get(TEXT("pickup_radius_add")) : 0.f);
}

TArray<FBSItemDef> FBSRunProgression::Roll(FBSPlayerProgress& P, bool bBoss, const FString& MinRarity, bool bReroll, int32 Count, bool bPayback)
{
	const bool bFull = Count <= 0;
	if (bDuelCards && !bBoss && MinRarity.IsEmpty()) { return RollDuel(P, bReroll, bFull); }
	FBSOfferRequest R;
	R.Slot = P.Slot;
	R.HeroId = P.HeroId;
	R.Inventory = P.Inventory;
	const int32 Choices = FMath::RoundToInt(static_cast<float>(ActiveMutators.Hook(TEXT("offer_choices"), 0.0)));
	R.Count = !bFull ? Count : (Choices > 0 && !bBoss ? Choices : Data->Offers.ChoicesPerLevel);
	R.MinRarity = MinRarity;
	R.PityMisses = P.PityMisses;
	R.bReroll = bReroll;
	R.bPayback = bPayback;
	R.LockedItems = LockedCards;
	if (P.Stats)
	{
		R.Luck = BSProgressionNum::Exact(P.Stats->Get(TEXT("luck")));
		R.ExcludedStats = BSLootOffer::CappedKitStats(Data->Items, P.HeroId, *P.Stats, Data->Stats);
	}
	const TArray<FBSItemDef> Out = BSLootOffer::RollChoices(Data->Items, Data->Offers, Rng, R, bPayback ? FBSUniqueMaker() : MakeUnique); // un Unique avancerait ceux de la partie
	if (bFull && !bBoss && Out.Num() > 0) { P.PityMisses = BSLootOffer::HasGoodCard(Out) ? 0 : P.PityMisses + 1; }
	return Out;
}

TArray<FBSItemDef> FBSRunProgression::RollDuel(FBSPlayerProgress& P, bool bReroll, bool bFull)
{
	FBSGameRng* Stream = Rng.Stream(bReroll ? TEXT("loot_reroll") : TEXT("loot"), P.Slot);
	if (!Stream) { return TArray<FBSItemDef>(); }
	FBSPvpOfferRequest Ask;
	Ask.TeamSize = LootHeroes();
	Ask.PityMisses = P.PityMisses;
	Ask.PityAfter = Data->Offers.PityAfterOffers;
	Ask.SpecialMisses = P.SpecialMisses;
	Ask.KitChance = Data->Offers.KitOfferChance;
	const TArray<FString> Useless = P.Stats ? BSLootOffer::CappedKitStats(Data->Items, P.HeroId, *P.Stats, Data->Stats) : TArray<FString>();
	for (const FBSItemDef& Item : Data->Items.ItemsForHero(P.HeroId))
	{
		bool bFree = Item.IsKitItem() && !BSLootOffer::IsMaxed(Item, P.Inventory) && !LockedCards.Contains(Item.Id);
		for (const FString& Stat : Useless) { bFree = bFree && !Item.HasStat(Stat); }
		if (bFree) { Ask.KitItems.Add(Item); }
	}
	bool bSpecial = false;
	const TArray<FBSItemDef> Out = Data->Duel.Roll(*Stream, P.Inventory, P.Picked, Ask, bSpecial);
	if (!bFull)
	{
		// Une seule carte à remplacer : c'est une spéciale arrivée à son maximum
		return Out.Num() > 0 ? TArray<FBSItemDef>{Out.Last()} : Out;
	}
	if (Out.Num() > 0) { P.PityMisses = BSLootOffer::HasGoodCard(Out) ? 0 : P.PityMisses + 1; }
	P.SpecialMisses = bSpecial ? 0 : P.SpecialMisses + 1;
	return Out;
}

void FBSRunProgression::Promise(int32 Slot, const FString& ItemId)
{
	if (FBSPlayerProgress* P = FindPlayer(Slot)) { P->Promised = ItemId; }
}

void FBSRunProgression::KeepPromise(FBSPlayerProgress& P, TArray<FBSItemDef>& Cards, const FString& MinRarity) const
{
	if (P.Promised.IsEmpty() || Cards.Num() == 0 || bDuelCards) { return; }
	const FString Due = P.Promised;
	const FBSItemDef* Card = Data->Items.Find(Due);
	if (Card && Card->RarityRank() < FBSItemCatalog::RarityRank(MinRarity)) { return; } // offre d'un rang plus haut : elle attend la suivante
	P.Promised = FString();
	if (Card) { PutCard(Cards, *Card, P.Inventory); }
}

void FBSRunProgression::PutCard(TArray<FBSItemDef>& Cards, const FBSItemDef& Card, const FBSInventory& Owned)
{
	if (BSLootOffer::IsMaxed(Card, Owned) || Cards.ContainsByPredicate([&Card](const FBSItemDef& One) { return One.Id == Card.Id; })) { return; }
	// À la place de la carte de même famille, sinon de la moins rare : jamais deux fois la même famille dans une offre
	int32 Place = 0;
	for (int32 I = 1; I < Cards.Num(); ++I) { if (Cards[I].RarityRank() < Cards[Place].RarityRank()) { Place = I; } }
	for (int32 I = 0; I < Cards.Num(); ++I)
	{
		if (!Card.Family.IsEmpty() && (Cards[I].Family == Card.Family || Cards[I].With == Card.Family)) { Place = I; }
	}
	Cards[Place] = Card;
}

int32 FBSRunProgression::OpenOffer(int32 Slot, bool bBoss, int32 Level, const FString& MinRarity, const FString& Card)
{
	FBSPlayerProgress* P = FindPlayer(Slot);
	if (!bRunning || !P)
	{
		return -1;
	}
	FString Floor = MinRarity.IsEmpty() && bBoss ? FString(TEXT("epique")) : MinRarity;
	const int32 Least = FMath::RoundToInt(static_cast<float>(ActiveMutators.Hook(TEXT("offer_min_rarity"), 0.0)));
	if (!bBoss && Least > FBSItemCatalog::RarityRank(Floor)) { Floor = FBSItemCatalog::RarityId(Least); }
	const FBSItemDef* Known = Card.IsEmpty() ? nullptr : Data->Items.Find(Card);
	TArray<FBSItemDef> Rolled = Roll(*P, bBoss, Floor, false, 0, Known != nullptr);
	const FBSItemDef* Due = Rolled.Num() == 0 ? nullptr : Known;
	if (Due) { PutCard(Rolled, *Due, P->Inventory); }
	else { KeepPromise(*P, Rolled, Floor); }
	return Rolled.Num() > 0 ? Ledger.Register(Slot, Rolled, bBoss, Level, Floor, Due ? Card : FString()) : -1;
}

TArray<FBSItemDef> FBSRunProgression::RollStock(int32 Slot, FBSGameRng& Stream, int32 Count, const FString& MinRarity) const
{
	TArray<FBSItemDef> Out;
	const FBSPlayerProgress* P = Player(Slot);
	if (!bRunning || !P)
	{
		return Out;
	}
	TArray<FBSItemDef> Items = Data->Items.ItemsForHero(P->HeroId);
	Items.RemoveAll([this](const FBSItemDef& Item) { return LockedCards.Contains(Item.Id); });
	BSLootOffer::DropUnreadyBlends(Items, Data->Items, P->Inventory);
	const double Luck = P->Stats ? BSProgressionNum::Exact(P->Stats->Get(TEXT("luck"))) : 0.0;
	const TArray<int32> Weights = BSLootOffer::RarityWeights(Data->Items.Rarities, Luck, FMath::Max(FBSItemCatalog::RarityRank(MinRarity), 0));
	for (const FString& Id : BSLootOffer::Generate(Stream, Weights, Items, P->Inventory, Count, nullptr))
	{
		if (const FBSItemDef* Item = Data->Items.Find(Id)) { Out.Add(*Item); }
	}
	return Out;
}

EBSOfferRefusal FBSRunProgression::OfferRefusal(int32 Slot, int32 OfferId) const
{
	if (!Rng.IsAuthority()) { return EBSOfferRefusal::NotAuthority; }
	if (!bRunning) { return EBSOfferRefusal::MatchOver; }
	const EBSOfferRefusal R = Ledger.Refusal(Slot, OfferId);
	return R == EBSOfferRefusal::None && !Player(Slot) ? EBSOfferRefusal::NoHero : R;
}

void FBSRunProgression::RefreshOffer(int32 Slot, int32 OfferId)
{
	FBSPlayerProgress* P = FindPlayer(Slot);
	const FBSLootOffer* Offer = Ledger.Find(OfferId);
	if (!P || !Offer || OfferRefusal(Slot, OfferId) != EBSOfferRefusal::None)
	{
		return;
	}
	const bool bBoss = Offer->bBoss;
	const FString MinRarity = Offer->MinRarity;
	const bool bPayback = !Offer->Payback.IsEmpty();
	const TArray<FBSItemDef> Old = Offer->Cards;
	TArray<FBSItemDef> Fresh;
	bool bChanged = false;
	for (const FBSItemDef& Card : Old)
	{
		if (!BSLootOffer::IsMaxed(Card, P->Inventory))
		{
			Fresh.Add(Card);
			continue;
		}
		bChanged = true;
		for (int32 Try = 0; Try < BSRunProgressionDetail::ReplaceTries; ++Try)
		{
			const TArray<FBSItemDef> Drawn = Roll(*P, bBoss, MinRarity, true, 1, bPayback);
			if (Drawn.Num() == 0) { break; }
			const FBSItemDef& New = Drawn[0];
			if (!BSRunProgressionDetail::HasCard(Old, New.Id) && !BSRunProgressionDetail::HasCard(Fresh, New.Id)
				&& !BSLootOffer::IsMaxed(New, P->Inventory))
			{
				Fresh.Add(New);
				break;
			}
		}
	}
	if (bChanged) { Ledger.Replace(Slot, OfferId, Fresh); }
}

void FBSRunProgression::Take(FBSPlayerProgress& P, const FBSItemDef& Taken)
{
	const FBSItemDef Item = bDuelCards ? Data->Duel.Clamp(Taken, P.Picked) : Taken;
	P.Picked.Add(Item);
	P.Inventory.Add(Item.Id);
	if (!Item.Special.IsEmpty()) { P.Specials.Add(Item.Special); }
	if (P.Stats) { BSStatTools::ApplyItem(*P.Stats, Data->Stats, Item, BSRunProgressionDetail::ItemSource(Item)); }
	const int32 Slot = P.Slot;
	if (Events.ItemTaken) { Events.ItemTaken(Slot, Item); }
}

FBSOfferAnswer FBSRunProgression::Choose(int32 Slot, int32 OfferId, int32 Index)
{
	FBSOfferAnswer A;
	A.Refusal = OfferRefusal(Slot, OfferId);
	if (!A.IsOk())
	{
		return A;
	}
	FBSPlayerProgress* P = FindPlayer(Slot);
	const FBSLootOffer* Offer = Ledger.Find(OfferId);
	if (Offer->Cards.IsValidIndex(Index) && BSLootOffer::IsMaxed(Offer->Cards[Index], P->Inventory))
	{
		A.Refusal = EBSOfferRefusal::Maxed;
		return A;
	}
	A = Ledger.Choose(Slot, OfferId, Index);
	if (A.IsOk()) { Take(*P, A.Item); }
	return A;
}

bool FBSRunProgression::GiveItem(int32 Slot, const FBSItemDef& Item)
{
	FBSPlayerProgress* P = FindPlayer(Slot);
	if (!bRunning || !P || !Item.IsValid() || BSLootOffer::IsMaxed(Item, P->Inventory))
	{
		return false;
	}
	Take(*P, Item);
	return true;
}

EBSOfferRefusal FBSRunProgression::Reroll(int32 Slot, int32 OfferId)
{
	const EBSOfferRefusal R = OfferRefusal(Slot, OfferId);
	if (R != EBSOfferRefusal::None)
	{
		return R;
	}
	const bool bBoss = Ledger.Find(OfferId)->bBoss;
	const FString MinRarity = Ledger.Find(OfferId)->MinRarity;
	if (!Rerolls.Consume(Slot, !bBoss))
	{
		return EBSOfferRefusal::NoRerolls;
	}
	FBSPlayerProgress& P = *FindPlayer(Slot);
	const FBSItemDef* Due = Data->Items.Find(Ledger.Find(OfferId)->Payback);
	TArray<FBSItemDef> Fresh = Roll(P, bBoss, MinRarity, true, 0, Due != nullptr);
	if (Due && Fresh.Num() > 0) { PutCard(Fresh, *Due, P.Inventory); } // la relance change les autres, jamais la carte reprise
	Ledger.Replace(Slot, OfferId, Fresh);
	return EBSOfferRefusal::None;
}

TArray<FBSOfferCard> FBSRunProgression::Cards(int32 OfferId) const
{
	TArray<FBSOfferCard> Out;
	const FBSLootOffer* Offer = Ledger.Find(OfferId);
	if (!Offer)
	{
		return Out;
	}
	const FBSPlayerProgress* P = Player(Offer->Slot);
	for (const FBSItemDef& Item : Offer->Cards)
	{
		FBSOfferCard C;
		C.Id = Item.Id;
		C.Name = BSLangue::Tr(Item.Name);
		C.Rarity = static_cast<EBSRarity>(FMath::Max(Item.RarityRank(), 0));
		BSRunProgressionDetail::SplitInto(BSLangue::ShowLines(Item.Description), TEXT('\n'), C.EffectLines);
		for (const FBSItemStat& S : Item.Stats) { BSRunProgressionDetail::SplitInto(S.Key, TEXT('_'), C.Tokens); }
		BSRunProgressionDetail::SplitInto(Item.Special, TEXT('_'), C.Tokens);
		C.KitPiece = Item.Kit;
		C.bHeroAugment = !Item.Hero.IsEmpty();
		C.Owned = P ? P->Inventory.Count(Item.Id) : 0;
		C.bPayback = !Offer->Payback.IsEmpty();
		C.bYours = C.bPayback && Item.Id == Offer->Payback;
		Out.Add(C);
	}
	return Out;
}

TArray<FBSStatDelta> FBSRunProgression::PreviewCard(int32 Slot, const FBSItemDef& Item) const
{
	const FBSPlayerProgress* P = Player(Slot);
	return P && P->Stats ? BSStatTools::Preview(*P->Stats, Data->Stats, Item) : TArray<FBSStatDelta>();
}

void FBSRunProgression::FillSave(int32 Slot, FBSRunSave& Out) const
{
	const FBSPlayerProgress* P = Player(Slot);
	if (!P)
	{
		return;
	}
	Out.Hero = BSSaveJson::ToUtf8(P->HeroId);
	Out.Player.Level = P->Level;
	Out.Player.Xp = P->Xp;
	Out.Player.PityMisses = P->PityMisses;
	Out.Player.Items = P->Picked;
	Out.Wallet = P->Wallet.Snapshot();
	Out.RerollsUsed = Data->Offers.RerollsPerGame - Rerolls.Remaining(Slot, false);
	Out.RerollsBonus = Rerolls.Bonus(Slot);
	Out.Mutators.clear();
	for (const FBSMutatorDef& M : ActiveMutators.Active()) { Out.Mutators.push_back(BSSaveJson::ToUtf8(M.Id)); }
	Out.LootRng = Rng.Snapshot();
}

bool FBSRunProgression::Resume(int32 Slot, const FBSRunSave& Save)
{
	FBSPlayerProgress* P = FindPlayer(Slot);
	if (!bRunning || !P)
	{
		return false;
	}
	TArray<FString> Ids;
	for (const std::string& Id : Save.Mutators) { Ids.Add(BSSaveJson::FromUtf8(Id)); }
	SetMutators(Ids);
	P->Level = FMath::Max(Save.Player.Level, 1);
	P->Xp = FMath::Max(Save.Player.Xp, 0);
	P->PityMisses = FMath::Max(Save.Player.PityMisses, 0);
	for (int32 L = 2; L <= P->Level; ++L) { ApplyLevelBonus(*P, L); }
	P->Wallet.Restore(Save.Wallet);
	Rerolls.SetRemaining(Slot, Data->Offers.RerollsPerGame - Save.RerollsUsed);
	Rerolls.GrantBonus(Slot, Save.RerollsBonus, FMath::Max(Save.RerollsBonus, 0));
	// Take et non GiveItem : un maximum abaissé depuis ne retire rien au joueur
	for (const FBSItemDef& Item : Save.Player.Items)
	{
		if (Item.IsValid()) { Take(*P, Item); }
	}
	Rng.Restore(Save.LootRng);
	if (Events.XpChanged) { Events.XpChanged(Slot); }
	if (Events.WalletChanged) { Events.WalletChanged(Slot); }
	return true;
}

FBSGrantResult FBSRunProgression::Grant(int32 Slot, const TArray<FBSResourceAmount>& Gains)
{
	FBSGrantResult Out;
	FBSPlayerProgress* P = FindPlayer(Slot);
	if (!bRunning || !P || !Rng.IsAuthority())
	{
		return Out;
	}
	Out.bOk = true;
	if (Gains.Num() == 0)
	{
		return Out;
	}
	Out.Surplus = P->Wallet.Earn(Gains);
	Out.Xp = P->Wallet.OverflowXp(Out.Surplus);
	if (Out.Xp > 0) { AddXp(Slot, Out.Xp); }
	if (Events.WalletChanged) { Events.WalletChanged(Slot); }
	if (Events.ResourceGained) { Events.ResourceGained(Slot, Gains, Out.Xp); }
	return Out;
}

bool FBSRunProgression::Spend(int32 Slot, const TArray<FBSResourceAmount>& Costs, FString* OutReason)
{
	FBSPlayerProgress* P = FindPlayer(Slot);
	if (!bRunning || !P || !Rng.IsAuthority())
	{
		if (OutReason) { *OutReason = bRunning ? BS_N("Seul le serveur valide les transactions") : BS_N("La partie est terminée"); }
		return false;
	}
	const bool bOk = P->Wallet.Spend(Costs, OutReason);
	if (bOk && Events.WalletChanged) { Events.WalletChanged(Slot); }
	return bOk;
}

TArray<FBSResourceAmount> FBSRunProgression::RollDrops(int32 Slot, const FString& Source, int32 Wave, const FString& Affix)
{
	const FBSPlayerProgress* P = Player(Slot);
	FBSGameRng* Stream = Rng.Stream(TEXT("drops"), Slot);
	if (!bRunning || !P || !Stream)
	{
		return TArray<FBSResourceAmount>();
	}
	FBSDropContext C;
	C.Wave = Wave;
	C.Affix = Affix;
	C.Luck = P->Stats ? BSProgressionNum::Exact(P->Stats->Get(TEXT("luck"))) : 0.0;
	C.Divisor = Data->Drops.Divisor(Source, LootHeroes(), Data->CoopScalePerPlayer);
	return Data->Drops.Roll(Source, C, Stream);
}
