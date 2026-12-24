#include "Net/BSNetTime.h"
#include "Net/BSNetConfig.h"
#include "Net/BSNetWire.h"

void FBSNetClock::OnSnapshot(int64 InServerTick, int64 NowMs)
{
	const double Estimate = static_cast<double>(InServerTick) - static_cast<double>(NowMs) / TickMs;
	if (!bSynced || FMath::Abs(Estimate - Offset) > SnapTicks)
	{
		Offset = Estimate;
		bSynced = true;
	}
	else
	{
		Offset += (Estimate - Offset) * 0.1;
	}
}

int32 FBSNetClock::LeadTicks(double RttMs, double JitterMs)
{
	return FMath::CeilToInt(static_cast<float>((RttMs * 0.5 + JitterMs) / TickMs)) + 1;
}

double FBSNetClock::DilationFor(double ErrorTicks, double MaxDilation)
{
	return 1.0 + FMath::Clamp(ErrorTicks * 0.01, -MaxDilation, MaxDilation);
}

int32 FBSNetIds::Take()
{
	if (Used.Num() == 0)
	{
		Used.AddDefaulted(MaxId + 1);
		for (uint8& U : Used)
		{
			U = 0;
		}
	}
	for (int32 I = 0; I < MaxId; ++I)
	{
		const int32 Id = Next;
		Next = Next % MaxId + 1;
		if (Used[Id] == 0)
		{
			Used[Id] = 1;
			++Count;
			return Id;
		}
	}
	return 0;
}

void FBSNetIds::Release(int32 Id)
{
	if (Used.IsValidIndex(Id) && Used[Id] != 0)
	{
		Used[Id] = 0;
		--Count;
	}
}

void FBSNetInterpolation::Push(int64 Tick, const FVector& Pos, double Yaw)
{
	if (States.Num() > 0 && Tick <= States.Last().Tick)
	{
		return;
	}
	FState S;
	S.Tick = Tick;
	S.Pos = Pos;
	S.Yaw = Yaw;
	States.Add(S);
	if (States.Num() > Keep)
	{
		States.RemoveAt(0);
	}
}

bool FBSNetInterpolation::Sample(double T, FVector& OutPos, double& OutYaw, double MaxStepM) const
{
	if (States.Num() == 0)
	{
		return false;
	}
	OutPos = States[0].Pos;
	OutYaw = States[0].Yaw;
	if (T <= static_cast<double>(States[0].Tick))
	{
		return true;
	}
	for (int32 I = 1; I < States.Num(); ++I)
	{
		const FState& A = States[I - 1];
		const FState& B = States[I];
		if (T <= static_cast<double>(B.Tick))
		{
			const double Ticks = static_cast<double>(B.Tick - A.Tick);
			const bool bJump = MaxStepM > 0.0 && FVector(B.Pos.X - A.Pos.X, 0.0, B.Pos.Z - A.Pos.Z).Size() > MaxStepM * Ticks;
			const double W = bJump ? (T < static_cast<double>(B.Tick) ? 0.0 : 1.0) : (T - static_cast<double>(A.Tick)) / Ticks;
			OutPos = A.Pos + (B.Pos - A.Pos) * W;
			OutYaw = BSNetWire::LerpAngle(A.Yaw, B.Yaw, W);
			return true;
		}
	}
	OutPos = States.Last().Pos;
	OutYaw = States.Last().Yaw;
	return true;
}

FBSNetPositionHistory::FBSNetPositionHistory(double RewindMaxMs, int32 Hz)
{
	const double TickLength = 1000.0 / static_cast<double>(FMath::Max(Hz, 1));
	TicksKept = FMath::CeilToInt(static_cast<float>(RewindMaxMs / TickLength)) + 1;
}

void FBSNetPositionHistory::Record(int64 Tick, const TArray<FEntry>& Positions)
{
	if (Frames.Num() > 0 && Tick <= Frames.Last().Tick)
	{
		if (Tick == Frames.Last().Tick)
		{
			Frames.Last().Positions = Positions;
		}
		return;
	}
	FFrame F;
	F.Tick = Tick;
	F.Positions = Positions;
	Frames.Add(F);
	while (Frames.Num() > TicksKept)
	{
		Frames.RemoveAt(0);
	}
}

bool FBSNetPositionHistory::PositionOf(int32 Id, int64 Tick, int64 Now, FVector& Out) const
{
	if (Frames.Num() == 0)
	{
		return false;
	}
	const int64 Oldest = OldestAllowed(Now);
	const int64 Wanted = Tick < Oldest ? Oldest : (Tick > Now ? Now : Tick);
	int32 Best = 0;
	for (int32 I = 0; I < Frames.Num() && Frames[I].Tick <= Wanted; ++I)
	{
		Best = I;
	}
	for (const FEntry& E : Frames[Best].Positions)
	{
		if (E.Id == Id)
		{
			Out = E.Pos;
			return true;
		}
	}
	return false;
}

FBSNetLossModel::FBSNetLossModel(double InLoss, bool bInBursty, int32 InMin, int32 InMax, uint32 InSeed)
	: Loss(FMath::Clamp(InLoss, 0.0, 0.5))
	, bBursty(bInBursty)
	, BurstMin(FMath::Max(InMin, 1))
	, BurstMax(FMath::Max(InMax, FMath::Max(InMin, 1)))
	, State(InSeed & 0x7fffffffu)
{
}

double FBSNetLossModel::NextUnit()
{
	State = static_cast<uint32>((static_cast<uint64>(State) * 1103515245ull + 12345ull) & 0x7fffffffull);
	return static_cast<double>(State) / 2147483648.0;
}

double FBSNetLossModel::BurstStartChance(double MeanLoss, int32 Lo, int32 Hi)
{
	const double Mean = (static_cast<double>(Lo) + static_cast<double>(Hi)) * 0.5;
	return MeanLoss / (Mean * (1.0 - MeanLoss) + MeanLoss);
}

bool FBSNetLossModel::NextLost()
{
	++Seen;
	if (Loss <= 0.0)
	{
		return false;
	}
	if (!bBursty)
	{
		const bool bOut = NextUnit() < Loss;
		Lost += bOut ? 1 : 0;
		return bOut;
	}
	if (BurstLeft > 0)
	{
		--BurstLeft;
		++Lost;
		return true;
	}
	if (NextUnit() < BurstStartChance(Loss, BurstMin, BurstMax))
	{
		++Bursts;
		++Lost;
		BurstLeft = BurstMin + static_cast<int32>(NextUnit() * static_cast<double>(BurstMax - BurstMin + 1)) - 1;
		return true;
	}
	return false;
}

void FBSNetSendRate::OnSecond(double WorstLoss, int32 WorstRttMs, const FBSNetConfig& Config)
{
	const bool bBad = WorstLoss >= static_cast<double>(Config.FallbackLoss) || WorstRttMs >= Config.FallbackRttMs;
	BadSeconds = bBad ? BadSeconds + 1 : 0;
	GoodSeconds = bBad ? 0 : GoodSeconds + 1;
	if (Hz != Config.SnapshotHzFallback && static_cast<float>(BadSeconds) >= Config.FallbackAfterS)
	{
		Hz = Config.SnapshotHzFallback;
	}
	else if (Hz != Config.SnapshotHz && static_cast<float>(GoodSeconds) >= Config.FallbackHoldS)
	{
		Hz = Config.SnapshotHz;
	}
}
