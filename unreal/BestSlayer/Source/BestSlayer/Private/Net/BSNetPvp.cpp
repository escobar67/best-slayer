#include "Net/BSNetPvp.h"
#include "Net/BSNetConfig.h"
#include "Net/BSNetWire.h"

#include <cmath>

namespace BSNetPvpCodec
{
	namespace
	{
		enum : int32 { FlagSudden = 1, FlagFinished = 2, FlagBreachOpen = 4, FlagBreachWarn = 8, FlagBossAlive = 16 };

		uint32 Bounded(double V, double Hi)
		{
			return BSNetWire::Finite(V) && V > 0.0 ? static_cast<uint32>(std::floor(FMath::Min(V, Hi) + 0.5)) : 0u;
		}

		uint32 U32Of(double V) { return Bounded(V, 4294967295.0); }
		int32 U16Of(double V) { return static_cast<int32>(Bounded(V, 65535.0)); }
		int32 S8Of(int32 V) { return FMath::Clamp(V, -1, 127); }
		int32 FromS8(int32 V) { return V >= 128 ? V - 256 : V; }
		uint32 PeekU32(const TArray<uint8>& B, int32 At)
		{
			return static_cast<uint32>(B[At]) | static_cast<uint32>(B[At + 1]) << 8 | static_cast<uint32>(B[At + 2]) << 16 | static_cast<uint32>(B[At + 3]) << 24;
		}
		void ToSecond16(TArray<uint8>& B, int32 At)
		{
			const int32 V = (static_cast<int32>(B[At]) | static_cast<int32>(B[At + 1]) << 8) / 10;
			B[At] = static_cast<uint8>(V & 255);
			B[At + 1] = static_cast<uint8>(V >> 8);
		}
	}

	const TArray<FString>& Curses()
	{
		static const TArray<FString> Names = { TEXT("curse_fog"), TEXT("curse_heavy") };
		return Names;
	}

	const TArray<FString>& Reasons()
	{
		static const TArray<FString> Names = { TEXT(""), TEXT("locked"), TEXT("active"), TEXT("cooldown"), TEXT("cap"), TEXT("full"), TEXT("funds"), TEXT("unknown") };
		return Names;
	}

	const TArray<FString>& EndReasons()
	{
		static const TArray<FString> Names = { TEXT(""), TEXT("fanal"), TEXT("timeout"), TEXT("abandoned") };
		return Names;
	}

	TArray<uint8> Encode(const FBSNetPvpState& S)
	{
		const int32 MenuNum = FMath::Min(FMath::Max(S.Teams[0].Menu.Num(), S.Teams[1].Menu.Num()), MenuMax);
		FBSNetWriter W;
		W.U8(Version);
		W.U8((S.bSudden ? FlagSudden : 0) | (S.bFinished ? FlagFinished : 0) | (S.bBreachOpen ? FlagBreachOpen : 0)
			| (S.bBreachWarn ? FlagBreachWarn : 0) | (S.bBossAlive ? FlagBossAlive : 0));
		W.U32(U32Of(S.Clock * 10.0));
		W.U16(FMath::Clamp(S.Wave, 0, 65535));
		W.U16(U16Of(S.Threshold * 10.0));
		W.U8(S8Of(S.BreachIndex));
		W.U16(U16Of(S.BreachLeft * 10.0));
		W.U8(S8Of(S.NextBoss));
		W.U8(FMath::Clamp(S.Winner, 0, 2));
		W.U8(S.EndReason > 0 && S.EndReason < EndReasons().Num() ? S.EndReason : 0);
		W.U8(MenuNum);
		W.U8(0);
		W.U32(0);
		for (const FBSNetPvpTeam& T : S.Teams)
		{
			W.U16(U16Of(T.Hp * 10.0));
			W.U16(U16Of(T.HpMax * 10.0));
			W.U16(U16Of(T.Alive * 10.0));
			W.U32(U32Of(T.Rancune * 10.0));
			W.U8((T.CurseLeft[0] >= 0.0 ? 1 : 0) | (T.CurseLeft[1] >= 0.0 ? 2 : 0));
			W.U16(U16Of(T.CurseLeft[0] * 10.0));
			W.U16(U16Of(T.CurseLeft[1] * 10.0));
			for (int32 I = 0; I < MenuNum; ++I)
			{
				const int32 Code = T.Menu.IsValidIndex(I) ? T.Menu[I] : ReasonUnknown;
				W.U8(Code >= 0 && Code < Reasons().Num() ? Code : ReasonUnknown);
			}
		}
		W.U32(U32Of(S.BossHp));
		W.U32(U32Of(S.BossHpMax));
		W.U32(U32Of(S.BossDamage[0]));
		W.U32(U32Of(S.BossDamage[1]));
		return W.Bytes;
	}

	bool Decode(const TArray<uint8>& Bytes, FBSNetPvpState& Out)
	{
		if (Bytes.Num() < HeadBytes || Bytes[0] != Version || Bytes[16] > MenuMax)
		{
			return false;
		}
		FBSNetReader R(Bytes);
		FBSNetPvpState S;
		R.U8();
		const int32 Flags = R.U8();
		S.bSudden = (Flags & FlagSudden) != 0;
		S.bFinished = (Flags & FlagFinished) != 0;
		S.bBreachOpen = (Flags & FlagBreachOpen) != 0;
		S.bBreachWarn = (Flags & FlagBreachWarn) != 0;
		S.bBossAlive = (Flags & FlagBossAlive) != 0;
		S.Clock = static_cast<double>(R.U32()) / 10.0;
		S.Wave = R.U16();
		S.Threshold = static_cast<double>(R.U16()) / 10.0;
		S.BreachIndex = FromS8(R.U8());
		S.BreachLeft = static_cast<double>(R.U16()) / 10.0;
		S.NextBoss = FromS8(R.U8());
		S.Winner = R.U8();
		S.EndReason = R.U8();
		const int32 MenuNum = R.U8();
		R.U8();
		R.U32();
		if (S.Winner > 2 || S.EndReason >= EndReasons().Num())
		{
			return false;
		}
		for (FBSNetPvpTeam& T : S.Teams)
		{
			T.Hp = static_cast<double>(R.U16()) / 10.0;
			T.HpMax = static_cast<double>(R.U16()) / 10.0;
			T.Alive = static_cast<double>(R.U16()) / 10.0;
			T.Rancune = static_cast<double>(R.U32()) / 10.0;
			const int32 Bits = R.U8();
			const double First = static_cast<double>(R.U16()) / 10.0;
			const double Second = static_cast<double>(R.U16()) / 10.0;
			T.CurseLeft[0] = (Bits & 1) != 0 ? First : -1.0;
			T.CurseLeft[1] = (Bits & 2) != 0 ? Second : -1.0;
			for (int32 I = 0; I < MenuNum; ++I)
			{
				const int32 Code = R.U8();
				if (Code >= Reasons().Num())
				{
					return false;
				}
				T.Menu.Add(Code);
			}
		}
		S.BossHp = static_cast<double>(R.U32());
		S.BossHpMax = static_cast<double>(R.U32());
		S.BossDamage[0] = static_cast<double>(R.U32());
		S.BossDamage[1] = static_cast<double>(R.U32());
		if (!R.Done())
		{
			return false;
		}
		Out = S;
		return true;
	}

	TArray<uint8> ChangeKey(const TArray<uint8>& Bytes)
	{
		TArray<uint8> Key = Bytes;
		if (Key.Num() < HeadBytes)
		{
			return Key;
		}
		const uint32 Clock = PeekU32(Key, 2) / 10u;
		for (int32 I = 0; I < 4; ++I)
		{
			Key[2 + I] = static_cast<uint8>((Clock >> (8 * I)) & 255u);
		}
		ToSecond16(Key, 11);
		const int32 MenuNum = FMath::Min(static_cast<int32>(Key[16]), MenuMax);
		for (int32 At = HeadBytes; At < HeadBytes + 2 * (TeamBytes + MenuNum) && At + TeamBytes <= Key.Num(); At += TeamBytes + MenuNum)
		{
			ToSecond16(Key, At + 11);
			ToSecond16(Key, At + 13);
		}
		return Key;
	}
}

FBSNetPvpRewind::FBSNetPvpRewind(const FBSNetConfig& InConfig)
	: Config(InConfig)
	, History(InConfig.PvpRewindMaxMs, FBSNetConfig::TickHz)
{
}

double FBSNetPvpRewind::InterpMs(const FBSNetConfig& Config, int32 Hz)
{
	return FMath::Max(static_cast<double>(Config.PvpInterpDelayMs), 2000.0 / static_cast<double>(FMath::Max(Hz > 0 ? Hz : Config.SnapshotHz, 1)));
}

double FBSNetPvpRewind::RewindMs(double RttMs, const FBSNetConfig& Config, int32 Hz)
{
	const double Wanted = FMath::Max(RttMs, 0.0) + InterpMs(Config, Hz) + static_cast<double>(Config.BufferTarget) * FBSNetClock::TickMs;
	return FMath::Clamp(Wanted, 0.0, static_cast<double>(Config.PvpRewindMaxMs));
}

int32 FBSNetPvpRewind::TicksFor(double RttMs, const FBSNetConfig& Config, int32 Hz)
{
	return static_cast<int32>(std::floor(RewindMs(RttMs, Config, Hz) / FBSNetClock::TickMs + 0.001));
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
