#include "PvP/BSPvpAuras.h"

namespace BSPvpAurasImpl
{
	FBSPvpEvent& Said(TArray<FBSPvpEvent>& Out, EBSPvpEventType Type, int32 Slot, const FString& Item)
	{
		FBSPvpEvent& E = Out.AddDefaulted_GetRef();
		E.Type = Type;
		E.Slot = Slot;
		E.Team = BSPvpTeams::ForSlot(Slot);
		E.Kind = Item;
		E.bOn = true;
		return E;
	}
}

void FBSPvpAuras::Wear(int32 Slot, const FString& Kind, float Seconds, int32 By, const FString& Item)
{
	Auras.RemoveAll([Slot, &Kind](const FAura& A) { return A.Slot == Slot && A.Kind == Kind; });
	FAura& A = Auras.AddDefaulted_GetRef();
	A.Slot = Slot;
	A.Kind = Kind;
	A.Left = Seconds > 0.f ? Seconds : Endless;
	A.By = By;
	A.Item = Item;
}

FString FBSPvpAuras::Hear(const FBSPvpEvent& E)
{
	if (E.Type != EBSPvpEventType::ItemMoment) { return FString(); }
	const FString& Moment = E.Text;
	if (Moment == TEXT("fallen")) { Auras.RemoveAll([&E](const FAura& A) { return A.Slot == E.Slot; }); return FString(); }
	// Un rappel nomme celui qui la porte : elle a pu être posée par un autre
	if (E.bOn) { Wear(E.Id, Moment, E.Amount, E.Slot, E.Kind); return FString(); }
	if (Moment == TEXT("shield") || Moment == TEXT("bark") || Moment == TEXT("hooves")) { Wear(E.Slot, Moment, E.Amount, E.Slot, E.Kind); return FString(); }
	if (Moment == TEXT("slow") || Moment == TEXT("cut")) { Wear(E.Id, Moment, E.Amount, E.Slot, E.Kind); return FString(); }
	if (!(Moment == TEXT("broken") || Moment == TEXT("spent"))) { return FString(); }
	// Un bouclier cassé peut venir de deux cartes : son état est le même pour qui regarde
	const FString Kind = E.Kind == TEXT("ecorce_vive") ? TEXT("bark") : (E.Kind == TEXT("sabots_foudre") ? TEXT("hooves") : TEXT("shield"));
	const bool bWas = Auras.RemoveAll([&E, &Kind](const FAura& A) { return A.Slot == E.Slot && A.Kind == Kind; }) > 0;
	return bWas ? Kind : FString();
}

void FBSPvpAuras::Step(float Dt)
{
	for (FAura& A : Auras) { if (A.Left < Endless) { A.Left -= Dt; } }
	Auras.RemoveAll([](const FAura& A) { return A.Left <= 0.f; });
}

bool FBSPvpAuras::Has(int32 Slot, const TCHAR* Kind) const
{
	return Auras.ContainsByPredicate([Slot, Kind](const FAura& A) { return A.Slot == Slot && A.Kind == Kind; });
}

void FBSPvpAuras::RecallItems(int32 Slot, const TArray<FString>& Owned, TArray<FBSPvpEvent>& Out)
{
	BSPvpAurasImpl::Said(Out, EBSPvpEventType::ItemMoment, Slot, FString()).Text = TEXT("fallen");
	TArray<FString> Told;
	for (const FString& Item : Owned)
	{
		if (Told.Contains(Item)) { continue; }
		Told.Add(Item);
		int32 Count = 0;
		for (const FString& Other : Owned) { Count += Other == Item ? 1 : 0; }
		BSPvpAurasImpl::Said(Out, EBSPvpEventType::ItemTaken, Slot, Item).Count = Count;
	}
}

void FBSPvpAuras::Recall(TArray<FBSPvpEvent>& Out) const
{
	for (const FAura& A : Auras)
	{
		FBSPvpEvent& E = BSPvpAurasImpl::Said(Out, EBSPvpEventType::ItemMoment, A.By, A.Item);
		E.Id = A.Slot;
		E.Text = A.Kind;
		E.Amount = A.Left < Endless ? A.Left : 0.f;
	}
}
