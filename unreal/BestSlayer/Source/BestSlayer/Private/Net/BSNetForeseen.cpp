#include "Net/BSNetForeseen.h"

namespace BSNetForeseenImpl
{
	FBSNetForeseen* Open = nullptr;
}

FBSNetForeseen::FScope::FScope(FBSNetForeseen& Book, double NowS)
	: Before(BSNetForeseenImpl::Open)
{
	Book.ClockS = NowS;
	BSNetForeseenImpl::Open = &Book;
}

FBSNetForeseen::FScope::~FScope()
{
	BSNetForeseenImpl::Open = Before;
}

bool FBSNetForeseen::IsGuessing()
{
	return BSNetForeseenImpl::Open != nullptr;
}

FBSNetForeseen* FBSNetForeseen::Current()
{
	return BSNetForeseenImpl::Open;
}

bool FBSNetForeseen::IsGesture(const FString& Tag)
{
	static const TCHAR* const Tags[] = { TEXT("combo"), TEXT("finisher"), TEXT("moulinet"), TEXT("dash_attack"), TEXT("plunge"),
		TEXT("estoc_charge"), TEXT("lame_montante"), TEXT("estoc_devorant"), TEXT("couronne"), TEXT("elan"), TEXT("poussee"),
		TEXT("breche_belier"), TEXT("belier_blinde"), TEXT("faille_ligne"), TEXT("remparts"), TEXT("remparts_charges"),
		TEXT("eventail"), TEXT("aller"), TEXT("retour"), TEXT("retour_marque") };
	for (const TCHAR* const Each : Tags)
	{
		if (Tag == FString(Each))
		{
			return true;
		}
	}
	return false;
}

void FBSNetForeseen::Note(uint32 Target, const FString& Tag)
{
	if (Shown.Num() >= Max)
	{
		Shown.RemoveAt(0);
	}
	FShown One;
	One.Target = Target;
	One.Tag = Tag;
	One.AtS = ClockS;
	Shown.Add(One);
}

bool FBSNetForeseen::Confirm(uint32 Target, const FString& Tag, double NowS)
{
	for (int32 I = Shown.Num() - 1; I >= 0; --I)
	{
		if (NowS - Shown[I].AtS > KeepS)
		{
			Shown.RemoveAt(I);
		}
	}
	for (int32 I = 0; I < Shown.Num(); ++I)
	{
		if (Shown[I].Target == Target && Shown[I].Tag == Tag)
		{
			Shown.RemoveAt(I);
			return true;
		}
	}
	return false;
}
