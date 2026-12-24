#include "Net/BSNetPlaces.h"
#include "Net/BSNetTime.h"

namespace BSNetPlaces
{
	FBSNetEvent ToEvent(const TArray<FBSNetPlace>& Places)
	{
		FBSNetEvent E(EBSNetEvent::Places);
		for (int32 I = 0; I < Places.Num() && I < BSNetEvents::GroupMax; ++I)
		{
			const FBSNetPlace& P = Places[I];
			E.Int(P.bSpot ? 1 : 0).Text(P.Title.Mid(0, BSNetEvents::TextMax)).Vec(P.At).Color(P.Color).Num(P.Seconds);
		}
		return E;
	}

	bool FromEvent(const FBSNetEvent& Event, TArray<FBSNetPlace>& Out)
	{
		if (Event.Type != EBSNetEvent::Places || !BSNetEvents::Valid(Event))
		{
			return false;
		}
		Out.Reset();
		for (int32 I = 0; I + 4 < Event.Fields.Num(); I += 5)
		{
			FBSNetPlace P;
			P.bSpot = Event.IntAt(I) == 1;
			P.Title = Event.TextAt(I + 1);
			P.At = Event.VecAt(I + 2);
			P.Color = Event.ColorAt(I + 3);
			P.Seconds = Event.NumAt(I + 4);
			Out.Add(P);
		}
		return true;
	}

	bool SamePlaces(const TArray<FBSNetPlace>& A, const TArray<FBSNetPlace>& B)
	{
		if (A.Num() != B.Num())
		{
			return false;
		}
		for (int32 I = 0; I < A.Num(); ++I)
		{
			if (A[I].bSpot != B[I].bSpot || !(A[I].Title == B[I].Title) || (A[I].At - B[I].At).Size() > 0.5
				|| (A[I].Seconds < 0.f) != (B[I].Seconds < 0.f))
			{
				return false;
			}
		}
		return true;
	}

	void Elapse(TArray<FBSNetPlace>& Places, float Seconds)
	{
		for (FBSNetPlace& P : Places)
		{
			if (P.Seconds > 0.f)
			{
				P.Seconds = FMath::Max(P.Seconds - Seconds, 0.f);
			}
		}
	}
}

bool FBSNetPlaceFeed::Due(const TArray<FBSNetPlace>& Now, int64 Tick)
{
	bool bDue = !BSNetPlaces::SamePlaces(Now, Sent) || (!bAny && Now.Num() > 0);
	const float Since = static_cast<float>(static_cast<double>(Tick - SentTick) * FBSNetClock::TickMs / 1000.0);
	for (int32 I = 0; !bDue && I < Now.Num(); ++I)
	{
		const float Theirs = Sent[I].Seconds < 0.f ? Sent[I].Seconds : FMath::Max(Sent[I].Seconds - Since, 0.f);
		bDue = FMath::Abs(Theirs - Now[I].Seconds) > BSNetPlaces::DriftS;
	}
	if (bDue)
	{
		Sent = Now;
		SentTick = Tick;
		bAny = true;
	}
	return bDue;
}
