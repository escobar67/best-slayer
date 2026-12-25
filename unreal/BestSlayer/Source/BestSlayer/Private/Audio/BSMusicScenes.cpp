#include "Audio/BSMusicScenes.h"

float FBSMusicClock::Step(double RealNow)
{
	const double Dt = Last >= 0.0 ? RealNow - Last : 0.0;
	Last = RealNow;
	return static_cast<float>(FMath::Max(Dt, 0.0));
}

void FBSMusicStings::Push(const FString& Sting, float WaitS)
{
	Names.Add(Sting);
	Waits.Add(WaitS);
}

FString FBSMusicStings::Tick(float Dt)
{
	int32 Due = -1;
	for (int32 I = 0; I < Waits.Num(); ++I)
	{
		Waits[I] -= Dt;
		if (Due < 0 && Waits[I] <= 0.f)
		{
			Due = I;
		}
	}
	if (Due < 0)
	{
		return FString();
	}
	const FString Out = Names[Due];
	Names.RemoveAt(Due);
	Waits.RemoveAt(Due);
	return Out;
}

FBSMusicScene FBSMusicScenes::Tick(const FBSMusicConfig& Cfg, const FBSMusicMoment& Now, float Dt)
{
	FBSMusicScene Out;
	const FBSMusicScore& Score = Cfg.Score;
	if (!Score.bOn || Score.CutFadeS <= 0.f)
	{
		return Out;
	}
	// Aussi en pause : le motif continue de sonner, le thème doit prendre sa suite (au niveau de la pause)
	HoldLeft = FMath::Max(HoldLeft - Dt, 0.f);
	BreakLeft = FMath::Max(BreakLeft - Dt, 0.f);
	if (Now.BossId != BossId)
	{
		BossId = Now.BossId;
		BossKey = Now.BossKey;
		BossPhase = Now.BossPhase;
		bFinaleOn = false;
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
	else if (Now.BossKey != BossKey)
	{
		// Le jumeau prend la suite : même thème, pas de nouvelle arrivée, mais ses phases à lui
		BossKey = Now.BossKey;
		BossPhase = Now.BossPhase;
		bFinaleOn = false;
	}
	else if (!BossId.IsEmpty() && Now.BossPhase > BossPhase)
	{
		BossPhase = Now.BossPhase;
		if (HoldLeft <= 0.f && Score.PhaseBreakS > 0.f && Score.BossHoldS.Has(BossId))
		{
			bAlone = Now.bFinaleReady && Now.BossPhases > 1 && BossPhase >= Now.BossPhases;
			// Un peu avant la barre visée : elle ne doit pas nous échapper d'une image
			BreakLeft = bAlone ? FMath::Max(Score.PhaseBreakS, Now.ToBeatS + FinaleLeadBeats * Now.BeatS - 0.05f) : Score.PhaseBreakS;
			Out.Sting = FString(bAlone ? TEXT("mus_finale_") : TEXT("mus_phase_")) + BossId;
			Out.bStingOnBeat = true;
		}
	}
	if (Now.bOver)
	{
		HoldLeft = BreakLeft = 0.f;
		Out.Sting = FString();
	}
	Out.bHold = HoldLeft > 0.f;
	Out.bBreak = BreakLeft > 0.f;
	Out.bAlone = Out.bBreak && bAlone;
	// En pause, rien ne change de thème : la bascule attend la barre, une fois le jeu repris
	bFinaleOn = bFinaleOn || (!Now.bPaused && !Out.bHold && !Out.bBreak && Now.bFinaleReady && Now.BossPhases > 1 && BossPhase >= Now.BossPhases);
	Out.bFinale = bFinaleOn;
	if (Out.bHold || Out.bBreak || Now.bOver || Now.bPaused)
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
