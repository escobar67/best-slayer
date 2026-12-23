#include "Net/BSNetBreach.h"
#include "Net/BSNetConfig.h"

FBSNetBreachNotice::FBSNetBreachNotice(const FBSNetConfig& Config) : Notice(FMath::Clamp(Config.PvpBreachNoticeTicks, ScanTicks, 600)) {}

TArray<FBSNetBreachChange> FBSNetBreachNotice::Watch(int64 Tick, TFunctionRef<FBSNetBreachState(int32)> Ahead)
{
	TArray<FBSNetBreachChange> Out;
	const auto Announce = [this, &Out](const FBSNetBreachState& State, int64 At)
	{
		Sent = State;
		Due = At;
		FBSNetBreachChange C;
		C.State = State;
		C.Due = At;
		Out.Add(C);
	};
	if (Seen < 0)
	{
		Announce(Ahead(0), Tick);   // l'état présent d'abord : l'invité est d'accord dès le départ
	}
	// Watch ne passe qu'aux ticks d'envoi : chaque tick écoulé est relu, pour une date exacte
	for (int64 J = FMath::Max(Seen + 1, Tick - ScanTicks); J <= Tick; ++J)
	{
		const FBSNetBreachState State = Ahead(Notice - static_cast<int32>(Tick - J));
		if (State != Sent)
		{
			Announce(State, J + Notice + 1);
		}
	}
	Seen = Tick;
	return Out;
}

bool FBSNetBreachNotice::Unannounced(int64 Tick, const FBSNetBreachState& State, FBSNetBreachChange& Out)
{
	if (State == Sent && Tick >= Due - EarlyTicks)
	{
		return false;   // annoncé, et arrivé à son tick
	}
	Sent = State;
	Due = Tick + 1;
	Out.State = State;
	Out.Due = Due;
	return true;
}

void FBSNetBreachPlan::Add(const FBSNetBreachChange& Change)
{
	const int64 From = Change.Due;
	Plan.RemoveAll([From](const FBSNetBreachChange& C) { return C.Due >= From; });
	Plan.Add(Change);
}

bool FBSNetBreachPlan::Advance(double HostTick, FBSNetBreachState& Out)
{
	bool bDone = false;
	while (Plan.Num() > 0 && static_cast<double>(Plan[0].Due) <= HostTick)
	{
		Out = Plan[0].State;
		Plan.RemoveAt(0);
		bDone = true;
	}
	return bDone;
}
