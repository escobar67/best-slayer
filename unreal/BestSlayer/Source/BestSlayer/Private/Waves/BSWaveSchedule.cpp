#include "Waves/BSWaveSchedule.h"

#include "Progression/BSGameRng.h"
#include "Progression/BSProgressionNum.h"
#include "Waves/BSWaveCompose.h"

TArray<FString> BSWaveSchedule::EligibleSpecials(int32 W, const FBSWaveTables& T)
{
	TArray<FString> Out;
	for (const FBSWaveSpecial& S : T.Specials)
	{
		if (W < S.MinWave)
		{
			continue;
		}
		// Un type requis mais pas encore porté dans Unreal écarte aussi la vague spéciale
		if (!S.Requires.IsEmpty() && (!BSWaveCompose::IsUnlocked(S.Requires, W, T) || !FBSWaveTables::HasValue(T.TypeCosts, S.Requires)))
		{
			continue;
		}
		Out.Add(S.Id);
	}
	return Out;
}

FString BSWaveSchedule::PickSpecial(int32 W, FBSSpecialStreak& State, bool bAfterBoss, const FBSWaveTables& T, FBSGameRng& Waves)
{
	if (W < T.SpecialFromWave)
	{
		return FString();
	}
	if (bAfterBoss)
	{
		State.bLastSpecial = false;
		return FString();
	}
	if (State.bLastSpecial)
	{
		State.bLastSpecial = false;
		State.NormalStreak = 1;
		return FString();
	}
	const bool bForced = State.NormalStreak >= T.SpecialPity;
	if (!bForced && !Waves.Chance(T.SpecialChance))
	{
		++State.NormalStreak;
		return FString();
	}
	const TArray<FString> Options = EligibleSpecials(W, T);
	if (Options.Num() == 0)
	{
		++State.NormalStreak;
		return FString();
	}
	State.bLastSpecial = true;
	State.NormalStreak = 0;
	return Options[Waves.PickIndex(Options.Num())];
}

int32 BSWaveSchedule::MaxAlive(double Minutes, int32 Heroes, double AliveMult, const FBSWaveTables& T)
{
	const double Ramp = T.MaxAliveRampMinutes > 0.0 ? FMath::Clamp(Minutes / T.MaxAliveRampMinutes, 0.0, 1.0) : 1.0;
	const double Value = (T.MaxAliveStart + (T.MaxAliveEnd - T.MaxAliveStart) * Ramp) * BSWaveCompose::CoopScale(Heroes, T);
	return FMath::Min(BSProgressionNum::Round(Value * AliveMult), T.MaxAliveCap);
}

int32 BSWaveSchedule::FreeRoom(int32 Cap, int32 Alive, int32 Announced)
{
	return FMath::Max(Cap - Alive - Announced, 0);
}

double BSWaveSchedule::XpScale(double Tier, int32 Heroes, const FBSWaveTables& T)
{
	return Tier / BSWaveCompose::CoopScale(Heroes, T);
}
