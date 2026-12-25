#include "Progression/BSPvpCards.h"

#include "Progression/BSGameRng.h"
#include "Progression/BSLootOffer.h"
#include "Progression/BSProgressionNum.h"
#include "PvP/BSPvpConfig.h"

namespace BSPvpCardsDetail
{
	constexpr int32 Ranks = 3;
	constexpr double Nothing = 0.0001;

	double Num(const IBSPvpNumbers& J, const FString& Key, double Default)
	{
		double V = Default;
		return J.Number(Key, V) ? V : Default;
	}

	FString Word(const IBSPvpNumbers& J, const FString& Key)
	{
		FString V;
		return J.Text(Key, V) ? V : FString();
	}

	/** Phrase dont les nombres ne se séparent pas de leur unité en fin de ligne. */
	FString Phrase(const IBSPvpNumbers& J, const FString& Key)
	{
		FString V = Word(J, Key);
		for (int32 Digit = 0; Digit < 10; ++Digit)
		{
			const FString D = FString::FromInt(Digit);
			for (const TCHAR* const Unit : {TEXT("s"), TEXT("m"), TEXT("%")})
			{
				V = V.Replace(*(D + FString(TEXT(" ")) + FString(Unit)), *(D + FString(TEXT("\u00A0")) + FString(Unit)));
			}
		}
		return V;
	}

	template <typename T>
	void SortCards(TArray<T>& List)
	{
		List.Sort([](const T& A, const T& B) { return BSProgressionNum::Less(A.Item.Id, B.Item.Id); });
	}
}

bool FBSPvpCards::Load(const IBSPvpNumbers& Json, TArray<FString>& OutErrors)
{
	using namespace BSPvpCardsDetail;
	const int32 Before = OutErrors.Num();
	Base.Reset();
	Specials.Reset();
	Caps.Reset();
	bOn = Num(Json, TEXT("actif"), 0.0) > 0.0;
	for (int32 I = 0; I < Ranks; ++I)
	{
		Weights[I] = BSProgressionNum::Round(Num(Json, FString(TEXT("offer.rarity_weights.")) + FBSItemCatalog::RarityId(I), 0.0));
	}
	FallbackAfter = BSProgressionNum::Round(Num(Json, TEXT("offer.special_fallback_after"), 2.0));
	SpecialPlace = BSProgressionNum::Round(Num(Json, TEXT("offer.slot_index"), 2.0));
	KitMaxRank = FBSItemCatalog::RarityRank(Word(Json, TEXT("offer.kit_max_rarity")));
	for (const FString& Stat : Json.Children(TEXT("base_caps")))
	{
		FBSItemStat& Cap = Caps.AddDefaulted_GetRef();
		Cap.Key = Stat;
		Cap.Value = Num(Json, FString(TEXT("base_caps.")) + Stat, 0.0);
	}
	for (const FString& Row : Json.Children(TEXT("base_cards")))
	{
		const FString Root = FString(TEXT("base_cards.")) + Row + TEXT(".");
		if (Num(Json, Root + TEXT("pvp_base"), 0.0) <= 0.0) { continue; }
		FBase& Card = Base.AddDefaulted_GetRef();
		Card.Item.Id = Word(Json, Root + TEXT("id"));
		Card.Item.Name = Word(Json, Root + TEXT("name"));
		Card.Item.Rarity = Word(Json, Root + TEXT("rarity"));
		Card.Item.Description = Phrase(Json, Root + TEXT("description"));
		Card.Item.Family = Word(Json, Root + TEXT("family"));
		Card.bAttack = Word(Json, Root + TEXT("pvp_slot")) == TEXT("attaque");
		for (const FString& Stat : Json.Children(Root + TEXT("stats")))
		{
			FBSItemStat& S = Card.Item.Stats.AddDefaulted_GetRef();
			S.Key = Stat;
			S.Value = Num(Json, Root + TEXT("stats.") + Stat, 0.0);
		}
		const int32 Rank = Card.Item.RarityRank();
		if (!IsPvpId(Card.Item.Id) || Rank < 0 || Rank >= Ranks || Card.Item.Stats.Num() == 0)
		{
			OutErrors.Add(FString(TEXT("pvp_items.json > base_cards.")) + Row + TEXT(" : id, rareté ou stats"));
		}
	}
	for (const FString& Id : Json.Children(TEXT("items")))
	{
		const FString Root = FString(TEXT("items.")) + Id + TEXT(".");
		if (Num(Json, Root + TEXT("enabled"), 1.0) <= 0.0) { continue; }
		FSpecial& Card = Specials.AddDefaulted_GetRef();
		Card.Item.Id = Id + TEXT("_pvp");
		Card.Item.Special = Id;
		Card.Item.Name = Word(Json, Root + TEXT("name"));
		Card.Item.Rarity = Word(Json, Root + TEXT("rarity"));
		Card.Item.Description = Phrase(Json, Root + TEXT("description"));
		Card.Item.MaxStacks = BSProgressionNum::Round(Num(Json, Root + TEXT("copies"), 1.0));
		Card.Item.Emblem = Word(Json, Root + TEXT("embleme"));
		Card.Answer = Phrase(Json, Root + TEXT("reponse"));
		Card.NeedsTeam = BSProgressionNum::Round(Num(Json, Root + TEXT("requires_team"), 1.0));
		const int32 Rank = Card.Item.RarityRank();
		if (Rank < 0 || Rank >= Ranks) { OutErrors.Add(FString(TEXT("pvp_items.json > items.")) + Id + TEXT(".rarity : commun, rare ou super_rare")); }
	}
	SortCards(Base);
	SortCards(Specials);
	if (Base.Num() == 0) { OutErrors.Add(TEXT("pvp_items.json > base_cards : aucune carte")); }
	if (SpecialPlace != 2) { OutErrors.Add(TEXT("pvp_items.json > offer.slot_index : la carte spéciale est la troisième")); }
	const bool bOk = OutErrors.Num() == Before;
	bOn = bOn && bOk;
	return bOk;
}

const FBSItemDef* FBSPvpCards::Find(const FString& Id) const
{
	for (const FBase& C : Base) { if (C.Item.Id == Id) { return &C.Item; } }
	for (const FSpecial& C : Specials) { if (C.Item.Id == Id) { return &C.Item; } }
	return nullptr;
}

bool FBSPvpCards::IsBase(const FString& Id) const
{
	for (const FBase& C : Base) { if (C.Item.Id == Id) { return true; } }
	return false;
}

FString FBSPvpCards::AnswerTo(const FString& Special) const
{
	for (const FSpecial& C : Specials) { if (C.Item.Special == Special) { return C.Answer; } }
	return FString();
}

FString FBSPvpCards::NameOf(const FString& Special) const
{
	for (const FSpecial& C : Specials) { if (C.Item.Special == Special) { return C.Item.Name; } }
	return Special;
}

FString FBSPvpCards::EmblemOf(const FString& Special) const
{
	for (const FSpecial& C : Specials) { if (C.Item.Special == Special) { return C.Item.Emblem; } }
	return FString();
}

double FBSPvpCards::RoomFor(const FString& Stat, const TArray<FBSItemDef>& Picked) const
{
	for (const FBSItemStat& Cap : Caps)
	{
		if (!(Cap.Key == Stat)) { continue; }
		double Sum = 0.0;
		for (const FBSItemDef& Item : Picked)
		{
			if (!IsBase(Item.Id)) { continue; }
			for (const FBSItemStat& S : Item.Stats) { Sum += S.Key == Stat ? S.Value : 0.0; }
		}
		return FMath::Max(FMath::Abs(Cap.Value) - FMath::Abs(Sum), 0.0);
	}
	return -1.0;
}

FBSItemDef FBSPvpCards::Clamp(const FBSItemDef& Item, const TArray<FBSItemDef>& Picked) const
{
	FBSItemDef Out = Item;
	if (!IsBase(Item.Id)) { return Out; }
	for (FBSItemStat& S : Out.Stats)
	{
		const double Room = RoomFor(S.Key, Picked);
		if (Room >= 0.0 && FMath::Abs(S.Value) > Room) { S.Value = S.Value < 0.0 ? -Room : Room; }
	}
	return Out;
}

TArray<const FBSItemDef*> FBSPvpCards::Pool(EPlace Place, const TArray<FBSItemDef>& Picked, const TArray<FString>& Taken, int32 MinRank) const
{
	TArray<const FBSItemDef*> Out;
	for (const FBase& C : Base)
	{
		if ((Place == EPlace::Attack && !C.bAttack) || (Place == EPlace::Defense && C.bAttack) || Taken.Contains(C.Item.Id) || C.Item.RarityRank() < MinRank) { continue; }
		bool bFull = false;
		for (const FBSItemStat& S : C.Item.Stats)
		{
			const double Room = RoomFor(S.Key, Picked);
			bFull = bFull || (Room >= 0.0 && Room <= BSPvpCardsDetail::Nothing);
		}
		if (!bFull) { Out.Add(&C.Item); }
	}
	return Out;
}

int32 FBSPvpCards::DrawRank(FBSGameRng& Rng) const
{
	TArray<FBSWeighted> Entries;
	for (int32 I = 0; I < BSPvpCardsDetail::Ranks; ++I) { Entries.Add(FBSWeighted{FBSItemCatalog::RarityId(I), Weights[I], I}); }
	const int32 At = Rng.PickWeighted(Entries);
	return At >= 0 ? Entries[At].Payload : 0;
}

const FBSItemDef* FBSPvpCards::Draw(FBSGameRng& Rng, const TArray<const FBSItemDef*>& From, int32 ForceRank) const
{
	TArray<const FBSItemDef*> ByRank[BSPvpCardsDetail::Ranks];
	for (const FBSItemDef* Item : From) { ByRank[Item->RarityRank()].Add(Item); }
	int32 Rank = -1;
	if (ForceRank >= 0)
	{
		for (int32 I = ForceRank; I < BSPvpCardsDetail::Ranks && Rank < 0; ++I) { Rank = ByRank[I].Num() > 0 ? I : -1; }
		for (int32 I = ForceRank - 1; I >= 0 && Rank < 0; --I) { Rank = ByRank[I].Num() > 0 ? I : -1; }
	}
	else
	{
		TArray<FBSWeighted> Entries;
		for (int32 I = 0; I < BSPvpCardsDetail::Ranks; ++I)
		{
			if (ByRank[I].Num() > 0) { Entries.Add(FBSWeighted{FBSItemCatalog::RarityId(I), Weights[I], I}); }
		}
		const int32 At = Rng.PickWeighted(Entries);
		Rank = At >= 0 ? Entries[At].Payload : -1;
	}
	return Rank >= 0 ? ByRank[Rank][Rng.PickIndex(ByRank[Rank].Num())] : nullptr;
}

TArray<FBSItemDef> FBSPvpCards::Roll(FBSGameRng& Rng, const FBSInventory& Owned, const TArray<FBSItemDef>& Picked, const FBSPvpOfferRequest& Ask, bool& bOutSpecial) const
{
	TArray<FBSItemDef> Out;
	TArray<FString> Taken;
	const bool bPity = Ask.PityAfter > 0 && Ask.PityMisses >= Ask.PityAfter;
	for (const EPlace Place : {EPlace::Attack, EPlace::Defense})
	{
		const int32 MinRank = bPity && Place == EPlace::Attack ? 1 : 0;
		TArray<const FBSItemDef*> Free = Pool(Place, Picked, Taken, MinRank);
		if (Free.Num() == 0 && MinRank > 0) { Free = Pool(EPlace::Any, Picked, Taken, MinRank); }
		if (Free.Num() == 0) { Free = Pool(EPlace::Any, Picked, Taken, 0); }
		if (const FBSItemDef* Card = Draw(Rng, Free))
		{
			Out.Add(*Card);
			Taken.Add(Card->Id);
		}
	}
	// Un augment de kit peut prendre la place d'une carte de même rareté, jamais celle de la spéciale
	if (Ask.KitItems.Num() > 0 && Ask.KitChance > 0.0 && Out.Num() > 0 && Rng.Chance(Ask.KitChance))
	{
		struct FPlace { int32 Index = 0; TArray<const FBSItemDef*> Cards; };
		TArray<FBSItemDef> Kits = Ask.KitItems;
		Kits.Sort([](const FBSItemDef& A, const FBSItemDef& B) { return BSProgressionNum::Less(A.Id, B.Id); });
		TArray<FPlace> Places;
		for (int32 I = 0; I < Out.Num(); ++I)
		{
			const int32 Rank = Out[I].RarityRank();
			FPlace P;
			P.Index = I;
			for (const FBSItemDef& Kit : Kits) { if (Rank <= KitMaxRank && Kit.RarityRank() == Rank) { P.Cards.Add(&Kit); } }
			if (P.Cards.Num() > 0) { Places.Add(P); }
		}
		if (Places.Num() > 0)
		{
			const FPlace& Place = Places[Rng.PickIndex(Places.Num())];
			Out[Place.Index] = *Place.Cards[Rng.PickIndex(Place.Cards.Num())];
		}
	}
	for (const FBSItemDef& Card : Out) { if (!Taken.Contains(Card.Id)) { Taken.Add(Card.Id); } }
	TArray<const FBSItemDef*> Free;
	for (const FSpecial& C : Specials)
	{
		if (Ask.TeamSize >= C.NeedsTeam && !BSLootOffer::IsMaxed(C.Item, Owned)) { Free.Add(&C.Item); }
	}
	const FBSItemDef* Last = Draw(Rng, Free);
	bOutSpecial = Last != nullptr;
	if (!Last)
	{
		const int32 Rank = DrawRank(Rng) + (Ask.SpecialMisses + 1 >= FallbackAfter ? 1 : 0);
		Last = Draw(Rng, Pool(EPlace::Any, Picked, Taken, 0), FMath::Min(Rank, BSPvpCardsDetail::Ranks - 1));
	}
	if (Last) { Out.Add(*Last); }
	return Out;
}
