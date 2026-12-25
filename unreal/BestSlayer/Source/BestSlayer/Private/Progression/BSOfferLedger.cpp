#include "Progression/BSOfferLedger.h"

int32 FBSOfferLedger::Register(int32 Slot, const TArray<FBSItemDef>& Cards, bool bBoss, int32 Level, const FString& MinRarity, const FString& Payback)
{
	FBSLootOffer& O = Offers.AddDefaulted_GetRef();
	O.Id = NextId++;
	O.Slot = Slot;
	O.Cards = Cards;
	O.bBoss = bBoss;
	O.Level = Level;
	O.MinRarity = MinRarity;
	O.Payback = Payback;
	return O.Id;
}

const FBSLootOffer* FBSOfferLedger::Find(int32 OfferId) const
{
	for (const FBSLootOffer& O : Offers)
	{
		if (O.Id == OfferId) { return &O; }
	}
	return nullptr;
}

FBSLootOffer* FBSOfferLedger::FindOpen(int32 Slot, int32 OfferId)
{
	for (FBSLootOffer& O : Offers)
	{
		if (O.Id == OfferId && O.Slot == Slot && !O.bResolved) { return &O; }
	}
	return nullptr;
}

EBSOfferRefusal FBSOfferLedger::Refusal(int32 Slot, int32 OfferId) const
{
	const FBSLootOffer* O = Find(OfferId);
	if (!O) { return EBSOfferRefusal::UnknownOffer; }
	if (O->Slot != Slot) { return EBSOfferRefusal::WrongSlot; }
	return O->bResolved ? EBSOfferRefusal::AlreadyResolved : EBSOfferRefusal::None;
}

FBSOfferAnswer FBSOfferLedger::Choose(int32 Slot, int32 OfferId, int32 Index)
{
	FBSOfferAnswer A;
	A.Refusal = Refusal(Slot, OfferId);
	if (!A.IsOk())
	{
		return A;
	}
	FBSLootOffer* O = FindOpen(Slot, OfferId);
	if (!O || !O->Cards.IsValidIndex(Index))
	{
		A.Refusal = EBSOfferRefusal::BadIndex;
		return A;
	}
	O->bResolved = true;
	A.Item = O->Cards[Index];
	return A;
}

bool FBSOfferLedger::Replace(int32 Slot, int32 OfferId, const TArray<FBSItemDef>& Cards)
{
	FBSLootOffer* O = FindOpen(Slot, OfferId);
	if (O) { O->Cards = Cards; }
	return O != nullptr;
}

TArray<int32> FBSOfferLedger::Queue(int32 Slot) const
{
	TArray<int32> Out;
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (const FBSLootOffer& O : Offers)
		{
			if (O.Slot == Slot && !O.bResolved && O.bBoss == (Pass == 0)) { Out.Add(O.Id); }
		}
	}
	return Out;
}

int32 FBSOfferLedger::OpenCount(int32 Slot, bool bBossOnly) const
{
	int32 N = 0;
	for (const FBSLootOffer& O : Offers)
	{
		if (O.Slot == Slot && !O.bResolved && (O.bBoss || !bBossOnly)) { ++N; }
	}
	return N;
}

void FBSOfferLedger::CancelAll()
{
	for (FBSLootOffer& O : Offers) { O.bResolved = true; }
}

void FBSOfferLedger::CancelSlot(int32 Slot)
{
	for (FBSLootOffer& O : Offers)
	{
		if (O.Slot == Slot) { O.bResolved = true; }
	}
}

void FBSOfferLedger::Reset()
{
	Offers.Reset();
	NextId = 1;
}

void FBSRerollState::Reset(int32 InPerGame)
{
	PerGame = FMath::Max(InPerGame, 0);
	Entries.Reset();
}

const FBSRerollState::FEntry* FBSRerollState::Find(int32 Slot) const
{
	for (const FEntry& E : Entries)
	{
		if (E.Slot == Slot) { return &E; }
	}
	return nullptr;
}

FBSRerollState::FEntry& FBSRerollState::Entry(int32 Slot)
{
	for (FEntry& E : Entries)
	{
		if (E.Slot == Slot) { return E; }
	}
	FEntry& E = Entries.AddDefaulted_GetRef();
	E.Slot = Slot;
	return E;
}

int32 FBSRerollState::Bonus(int32 Slot) const
{
	const FEntry* E = Find(Slot);
	return E ? E->Bonus : 0;
}

int32 FBSRerollState::Remaining(int32 Slot, bool bWithBonus) const
{
	const FEntry* E = Find(Slot);
	return FMath::Max(PerGame - (E ? E->Used : 0), 0) + (bWithBonus ? Bonus(Slot) : 0);
}

int32 FBSRerollState::GrantBonus(int32 Slot, int32 Count, int32 MaxStored)
{
	FEntry& E = Entry(Slot);
	E.Bonus = FMath::Clamp(E.Bonus + FMath::Max(Count, 0), 0, FMath::Max(MaxStored, 0));
	return E.Bonus;
}

bool FBSRerollState::Consume(int32 Slot, bool bLevelOffer)
{
	if (!CanReroll(Slot, bLevelOffer))
	{
		return false;
	}
	FEntry& E = Entry(Slot);
	if (bLevelOffer && E.Bonus > 0) { --E.Bonus; } else { ++E.Used; }
	return true;
}

void FBSRerollState::SetRemaining(int32 Slot, int32 Value)
{
	FEntry& E = Entry(Slot);
	E.Used = PerGame - FMath::Clamp(Value, 0, PerGame);
	E.Bonus = 0;
}
