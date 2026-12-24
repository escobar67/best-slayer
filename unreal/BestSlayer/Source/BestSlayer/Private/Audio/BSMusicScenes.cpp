#include "Audio/BSMusicScenes.h"

FBSMusicScene FBSMusicScenes::Tick(const FBSMusicConfig& Cfg, const FBSMusicMoment& Now, float Dt)
{
	FBSMusicScene Out;
	const FBSMusicScore& Score = Cfg.Score;
	if (!Score.bOn || Score.CutFadeS <= 0.f)
	{
		return Out;
	}
	if (!Now.bPaused)
	{
		HoldLeft = FMath::Max(HoldLeft - Dt, 0.f);
		BreakLeft = FMath::Max(BreakLeft - Dt, 0.f);
	}
	if (Now.BossId != BossId)
	{
		BossId = Now.BossId;
		BossPhase = Now.BossPhase;
		HoldLeft = 0.f;
		BreakLeft = 0.f;
		// Seulement un boss qui a son motif ; un autre garde le passage ordinaire d'un thème à l'autre
		const float Hold = Score.BossHoldS.Get(BossId, 0.f);
		if (!BossId.IsEmpty() && Hold > 0.f)
		{
			HoldLeft = Hold;
			Out.Sting = FString(TEXT("mus_boss_")) + BossId;
		}
	}
	else if (!BossId.IsEmpty() && Now.BossPhase > BossPhase)
	{
		BossPhase = Now.BossPhase;
		if (HoldLeft <= 0.f && Score.PhaseBreakS > 0.f && Score.BossHoldS.Has(BossId))
		{
			BreakLeft = Score.PhaseBreakS;
			Out.Sting = FString(TEXT("mus_phase_")) + BossId;
		}
	}
	const bool bEnds = Now.bOver && !bWasOver;
	bWasOver = Now.bOver;
	if (Now.bOver)
	{
		HoldLeft = BreakLeft = 0.f;
		Out.Sting = FString();
	}
	Out.bHold = HoldLeft > 0.f;
	Out.bBreak = BreakLeft > 0.f;
	if (Out.bHold || Out.bBreak || bEnds || Now.bPaused)
	{
		Out.bNow = true;
		Out.FadeS = Score.CutFadeS;
	}
	return Out;
}

FString FBSMusicScenes::UltimateSting(const FBSMusicConfig& Cfg, const FString& Theme)
{
	const int32 Tonic = Cfg.Score.bOn ? FMath::RoundToInt(Cfg.Score.Tonic.Get(Theme, -1.f)) : -1;
	return Tonic >= 0 && Tonic < 12 ? FString(TEXT("mus_ultime_")) + FString::FromInt(Tonic) : FString();
}
