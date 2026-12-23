#include "Hub/BSForgeSeat.h"

namespace BSForgeSeatDetail
{
	bool SameAccess(const FBSForgeAccess& A, const FBSForgeAccess& B)
	{
		return A.bForgeInMatch == B.bForgeInMatch && A.bAuthority == B.bAuthority && A.bMatchOver == B.bMatchOver && A.bBetweenWaves == B.bBetweenWaves
			&& A.bHeroAlive == B.bHeroAlive && A.bSolo == B.bSolo && A.bOfferOpen == B.bOfferOpen;
	}

	template <typename T, typename F>
	bool SameList(const TArray<T>& A, const TArray<T>& B, F Same)
	{
		if (A.Num() != B.Num()) { return false; }
		for (int32 I = 0; I < A.Num(); ++I)
		{
			if (!Same(A[I], B[I])) { return false; }
		}
		return true;
	}

	const FString EnchantHead(TEXT("enchant|"));
}

bool FBSForgeSeatView::operator==(const FBSForgeSeatView& O) const
{
	using namespace BSForgeSeatDetail;
	const auto SameText = [](const FString& A, const FString& B) { return A == B; };
	return SameAccess(Access, O.Access)
		&& SameList(Forge.Tracks, O.Forge.Tracks, [](const FBSForgeSnapshot::FTrack& A, const FBSForgeSnapshot::FTrack& B) { return A.Id == B.Id && A.Rank == B.Rank; })
		&& SameList(Forge.Mutations, O.Forge.Mutations, SameText)
		&& SameList(Forge.Enchants, O.Forge.Enchants, [](const FBSForgeSnapshot::FEnchant& A, const FBSForgeSnapshot::FEnchant& B)
			{ return A.ItemId == B.ItemId && A.EnchantId == B.EnchantId && A.Rarity == B.Rarity; })
		&& SameList(Forge.Offers, O.Forge.Offers, [&SameText](const FBSForgeSnapshot::FOffer& A, const FBSForgeSnapshot::FOffer& B)
			{ return A.ItemId == B.ItemId && SameList(A.Choices, B.Choices, SameText); });
}

FString BSForgeOrder::Enchant(const FString& Item, const FString& Bonus)
{
	return BSForgeSeatDetail::EnchantHead + Item + FString(TEXT("|")) + Bonus;
}

bool BSForgeOrder::ReadEnchant(const FString& Action, FString& OutItem, FString& OutBonus)
{
	const int32 Head = BSForgeSeatDetail::EnchantHead.Len();
	if (!Action.StartsWith(BSForgeSeatDetail::EnchantHead)) { return false; }
	for (int32 I = Head; I < Action.Len(); ++I)
	{
		if (Action.Mid(I, 1) == FString(TEXT("|")))
		{
			const FString Item = Action.Mid(Head, I - Head);
			const FString Bonus = Action.Mid(I + 1, Action.Len() - I - 1);
			if (Item.IsEmpty() || Bonus.IsEmpty() || Bonus.Contains(FString(TEXT("|")))) { return false; }
			OutItem = Item;
			OutBonus = Bonus;
			return true;
		}
	}
	return false;
}

FString BSForgeOrder::Reply(EBSForgeRefusal Reason)
{
	return Reason == EBSForgeRefusal::None ? FString() : FString::FromInt(static_cast<int32>(Reason));
}

EBSForgeRefusal BSForgeOrder::ReadReply(const FString& Told)
{
	for (int32 I = 0; I <= static_cast<int32>(EBSForgeRefusal::EnchantNotOffered); ++I)
	{
		if (Told == Reply(static_cast<EBSForgeRefusal>(I))) { return static_cast<EBSForgeRefusal>(I); }
	}
	return EBSForgeRefusal::Unavailable;
}

void FBSForgeBench::Set(int32 Slot, bool bOpen)
{
	if (!bOpen) { Open.RemoveAll([Slot](const int32 S) { return S == Slot; }); }
	else if (!Open.Contains(Slot)) { Open.Add(Slot); }
}
