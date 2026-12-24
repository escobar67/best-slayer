#include "Net/BSNetPvp.h"
#include "Net/BSNetConfig.h"

#include <cmath>

FBSNetPvpRewind::FBSNetPvpRewind(const FBSNetConfig& InConfig)
	: Config(InConfig)
	, History(InConfig.PvpRewindMaxMs, FBSNetConfig::TickHz)
{
}

double FBSNetPvpRewind::InterpMs(const FBSNetConfig& Cfg, int32 Hz)
{
	return FMath::Max(static_cast<double>(Cfg.PvpInterpDelayMs), 2000.0 / static_cast<double>(FMath::Max(Hz > 0 ? Hz : Cfg.SnapshotHz, 1)));
}

double FBSNetPvpRewind::RewindMs(double RttMs, const FBSNetConfig& Cfg, int32 Hz)
{
	const double Wanted = FMath::Max(RttMs, 0.0) + InterpMs(Cfg, Hz) + static_cast<double>(Cfg.BufferTarget) * FBSNetClock::TickMs;
	return FMath::Clamp(Wanted, 0.0, static_cast<double>(Cfg.PvpRewindMaxMs));
}

int32 FBSNetPvpRewind::TicksFor(double RttMs, const FBSNetConfig& Cfg, int32 Hz)
{
	return static_cast<int32>(std::floor(RewindMs(RttMs, Cfg, Hz) / FBSNetClock::TickMs + 0.001));
}

void FBSNetPvpRewind::SetRtt(int32 Slot, double RttMs, int32 Hz)
{
	if (Slot >= 1 && Slot < 9)
	{
		Ticks[Slot] = TicksFor(RttMs, Config, Hz);
	}
}

void FBSNetPvpRewind::Reset()
{
	History = FBSNetPositionHistory(Config.PvpRewindMaxMs, FBSNetConfig::TickHz);
	Duels.Reset();
	Now = 0;
	for (int32& T : Ticks)
	{
		T = 0;
	}
}

void FBSNetPvpRewind::Forget(int32 Slot)
{
	if (Slot >= 1 && Slot < 9)
	{
		Ticks[Slot] = 0;
	}
}

void FBSNetPvpRewind::Record(int64 Tick, const TArray<FBSNetPositionHistory::FEntry>& Heroes, bool bDuelsOpen)
{
	Now = Tick + 1;
	History.Record(Tick, Heroes);
	FDuel D;
	D.Tick = Tick;
	D.bOpen = bDuelsOpen;
	Duels.Add(D);
	while (Duels.Num() > History.Kept())
	{
		Duels.RemoveAt(0);
	}
}

FVector FBSNetPvpRewind::PastPosition(int32 Victim, int32 Attacker, const FVector& Current) const
{
	FVector Past = Current;
	const int32 Back = TicksOf(Attacker);
	return Back > 0 && History.PositionOf(Victim, Now - Back, Now, Past) ? Past : Current;
}

bool FBSNetPvpRewind::DuelOpenAt(int32 Attacker, bool bFallback) const
{
	const int64 Oldest = History.OldestAllowed(Now);
	const int64 Wanted = Now - TicksOf(Attacker);
	const int64 Tick = Wanted < Oldest ? Oldest : Wanted;
	for (const FDuel& D : Duels)
	{
		if (D.Tick == Tick)
		{
			return D.bOpen;
		}
	}
	return bFallback;
}
