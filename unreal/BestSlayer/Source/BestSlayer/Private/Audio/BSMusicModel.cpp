#include "Audio/BSMusicModel.h"

#include <cmath>

namespace
{
	void Copy3(const float In[3], float Out[3])
	{
		Out[0] = In[0];
		Out[1] = In[1];
		Out[2] = In[2];
	}

	/** Réductions quand le héros local est à terre (`targets`, `boss_layers`, `pvp_layers`). */
	void DeadCut(bool bHeroDead, float L[3])
	{
		if (bHeroDead)
		{
			L[2] = 0.f;
			L[1] = FMath::Min(L[1], 0.4f);
		}
	}
}

FString FBSMusicModel::BossTheme(const FString& BossId)
{
	static const TCHAR* Known[] = {TEXT("contremaitre"), TEXT("grand_recycleur"), TEXT("mere_crachat"), TEXT("astrarique")};
	for (const TCHAR* K : Known)
	{
		if (BossId == FString(K))
		{
			return FString(TEXT("boss_")) + BossId;
		}
	}
	return FString();
}

float FBSMusicModel::Intensity(const FBSMusicConfig& Cfg, int32 Alive, int32 MaxAlive, float HpRatio, int32 Wave)
{
	const float Crowd = MaxAlive > 0 ? static_cast<float>(Alive) / static_cast<float>(MaxAlive) : 0.f;
	const float Hurt = 1.f - FMath::Clamp(HpRatio, 0.f, 1.f);
	const float Progress = FMath::Min(static_cast<float>(Wave) / FMath::Max(static_cast<float>(Cfg.WaveFull), 1.f), 1.f);
	return FMath::Clamp(Cfg.Weights[0] * FMath::Clamp(Crowd, 0.f, 1.f) + Cfg.Weights[1] * Hurt + Cfg.Weights[2] * Progress,
		0.f, 1.f);
}

float FBSMusicModel::Smooth(const FBSMusicConfig& Cfg, float Current, float Target, float Dt)
{
	const float Tau = FMath::Max(Cfg.SmoothingS, 0.001f);
	return Current + (Target - Current) * (1.f - FMath::Exp(-Dt / Tau));
}

void FBSMusicModel::LayersFor(const FBSMusicConfig& Cfg, float I, float Out[3])
{
	if (Cfg.Score.bOn)
	{
		const FBSMusicScore& Score = Cfg.Score;
		Out[0] = Score.Wave[0];
		if (Score.BaseFullAt > 0.f)
		{
			Out[0] += (1.f - Score.Wave[0]) * FMath::Clamp(I / Score.BaseFullAt, 0.f, 1.f);
		}
		for (int32 L = 1; L < LayerCount; ++L)
		{
			const float Share = FMath::Clamp(I / FMath::Max(Score.FullAt[L - 1], 0.01f), 0.f, 1.f);
			Out[L] = Score.Wave[L] + (1.f - Score.Wave[L]) * Share;
		}
		return;
	}
	Out[0] = 1.f;
	Out[1] = I >= Cfg.Thresholds[0] ? 1.f : 0.f;
	Out[2] = I >= Cfg.Thresholds[1] ? 1.f : 0.f;
}

FString FBSMusicModel::ThemeFor(const FBSMusicConfig& Cfg, EBSMusicPhase Phase, const FString& BossId, const FString& MapId,
	int32 Wave)
{
	if (Phase == EBSMusicPhase::Boss)
	{
		const FString Theme = BossTheme(BossId);
		if (!Theme.IsEmpty())
		{
			return Theme;
		}
	}
	return ArenaThemeOf(Cfg, MapId, Wave, Phase);
}

FString FBSMusicModel::ArenaThemeOf(const FBSMusicConfig& Cfg, const FString& MapId, int32 Wave, EBSMusicPhase Phase)
{
	const TArray<FString>* List = Cfg.ArenaThemes.Find(MapId);
	if (List == nullptr || List->Num() == 0)
	{
		return ArenaTheme();
	}
	const int32 N = Phase == EBSMusicPhase::Wave ? Wave : Wave + 1;
	const int32 Every = FMath::Max(Cfg.ArenaRotateWaves, 1);
	const int32 Idx = ((FMath::Max(N, 1) - 1) / Every) % List->Num();
	const FString& Theme = (*List)[Idx];
	return Theme.IsEmpty() ? FString(ArenaTheme()) : Theme;
}

void FBSMusicModel::BossLocalThemes(const FBSMusicConfig& Cfg, const FString& BossId, bool bIsFinal, TArray<FString>& Out)
{
	Out.Reset();
	if (bIsFinal)
	{
		Out.Add(TEXT("combat_final"));
	}
	Out.Add(FString(TEXT("combat_")) + BossId);
	if (!Cfg.BossLocalFallback.IsEmpty() && !Out.Contains(Cfg.BossLocalFallback))
	{
		Out.Add(Cfg.BossLocalFallback);
	}
}

FBSMusicTarget FBSMusicModel::Targets(const FBSMusicConfig& Cfg, EBSMusicPhase Phase, float I, const FString& BossId,
	bool bHeroDead, const FString& MapId, int32 Wave)
{
	FBSMusicTarget T;
	LayersFor(Cfg, I, T.Layers);
	switch (Phase)
	{
	case EBSMusicPhase::Menu:
		T.Theme = HubTheme();
		Copy3(Cfg.Score.bOn ? Cfg.Score.Menu : Cfg.MenuLayers, T.Layers);
		return T;
	case EBSMusicPhase::Prep:
		T.Layers[0] = 1.f;
		T.Layers[1] = 0.f;
		T.Layers[2] = 0.f;
		if (Cfg.Score.bOn)
		{
			Copy3(Cfg.Score.Prep, T.Layers);
		}
		break;
	case EBSMusicPhase::Break:
		Copy3(Cfg.Score.bOn ? Cfg.Score.Break : Cfg.BreakLayers, T.Layers);
		break;
	case EBSMusicPhase::Boss:
		T.Layers[0] = T.Layers[1] = T.Layers[2] = 1.f;
		break;
	case EBSMusicPhase::Over:
		T.Layers[0] = T.Layers[1] = T.Layers[2] = 0.f;
		break;
	default:
		break;
	}
	DeadCut(bHeroDead, T.Layers);
	T.Theme = ThemeFor(Cfg, Phase, BossId, MapId, Wave);
	return T;
}

float FBSMusicModel::StepVolume(const FBSMusicConfig& Cfg, float Current, float Target, float Dt, float FadeS)
{
	const float F = FadeS > 0.f ? FadeS : Cfg.LayerFadeS;
	const float Rate = 1.f / FMath::Max(F, 0.001f);
	return Target > Current ? FMath::Min(Current + Rate * Dt, Target) : FMath::Max(Current - Rate * Dt, Target);
}

void FBSMusicModel::BossLayers(const FBSMusicConfig& Cfg, bool bIntro, int32 Phase, int32 PhaseCount, bool bHeroDead,
	float Out[3])
{
	if (bIntro)
	{
		Copy3(Cfg.Score.bOn ? Cfg.Score.BossIntro : Cfg.BossIntroLayers, Out);
	}
	else
	{
		const float K = PhaseCount <= 1 ? 1.f
			: FMath::Clamp(static_cast<float>(Phase - 1) / static_cast<float>(PhaseCount - 1), 0.f, 1.f);
		const float* First = Cfg.Score.bOn ? Cfg.Score.BossFirst : Cfg.BossFirstLayers;
		for (int32 I = 0; I < LayerCount; ++I)
		{
			Out[I] = First[I] + (Cfg.BossLastLayers[I] - First[I]) * K;
		}
	}
	DeadCut(bHeroDead, Out);
}

void FBSMusicModel::BossMelee(const FBSMusicConfig& Cfg, float Intensity, float InOut[3])
{
	const float From = Cfg.Score.BossMelee[0], Full = Cfg.Score.BossMelee[1];
	if (!Cfg.Score.bOn || Full <= From)
	{
		return;
	}
	const float K = FMath::Clamp((Intensity - From) / (Full - From), 0.f, 1.f);
	for (int32 I = 0; I < LayerCount; ++I)
	{
		InOut[I] = FMath::Max(InOut[I], InOut[I] + (Cfg.BossLastLayers[I] - InOut[I]) * K);
	}
}

void FBSMusicModel::BossPhaseOf(float HealthRatio, const TArray<float>& Thresholds, int32& OutPhase, int32& OutCount)
{
	int32 Count = 1;
	int32 Passed = 0;
	for (float T : Thresholds)
	{
		if (T > 0.f && T < 1.f)
		{
			++Count;
			if (HealthRatio <= T + 0.0005f)
			{
				++Passed;
			}
		}
	}
	OutPhase = Passed + 1;
	OutCount = Count;
}

void FBSMusicModel::TempoOf(const FBSMusicConfig& Cfg, const FString& Theme, float& OutBpm, int32& OutBeatsPerBar)
{
	OutBpm = Cfg.Bpm;
	OutBeatsPerBar = Cfg.BeatsPerBar;
	const FBSTempo* Found = nullptr;
	for (const FBSTempo& T : Cfg.Tempo)
	{
		if (T.Theme == Theme)
		{
			Found = &T;
			break;
		}
	}
	if (Found == nullptr && Theme.StartsWith(TEXT("local_")))
	{
		for (const FBSTempo& T : Cfg.Tempo)
		{
			if (FString(TEXT("local_")) + T.Theme == Theme)
			{
				Found = &T;
				break;
			}
		}
	}
	if (Found != nullptr)
	{
		OutBpm = Found->Bpm;
		OutBeatsPerBar = Found->BeatsPerBar;
	}
}

float FBSMusicModel::SecondsToNextBar(float PositionS, float Bpm, int32 BeatsPerBar)
{
	if (Bpm <= 0.f || BeatsPerBar <= 0 || PositionS < 0.f)
	{
		return 0.f;
	}
	const double Bar = 60.0 / Bpm * BeatsPerBar;
	const double Into = std::fmod(static_cast<double>(PositionS), Bar);
	if (Into < 0.001 || Bar - Into < 0.001)
	{
		return 0.f;
	}
	return static_cast<float>(Bar - Into);
}

bool FBSMusicModel::LayersEqual(const float A[3], const float B[3])
{
	for (int32 I = 0; I < LayerCount; ++I)
	{
		if (FMath::Abs(A[I] - B[I]) > 0.001f)
		{
			return false;
		}
	}
	return true;
}

float FBSMusicModel::SingleVolume(const float Layers[3])
{
	return FMath::Max(0.f, FMath::Max(Layers[0], FMath::Max(Layers[1], Layers[2])));
}

FString FBSMusicModel::EndThemeFor(const FBSMusicConfig& Cfg, int32 Outcome, bool bDraw)
{
	if (Outcome == 2 && bDraw)
	{
		return Cfg.EndDraw;
	}
	return Outcome == 1 ? Cfg.EndVictory : (Outcome == 2 ? Cfg.EndDefeat : FString());
}

float FBSMusicModel::ThemeGainDb(const FBSMusicConfig& Cfg, const FString& Theme)
{
	return Cfg.ThemeGainDb.Get(Theme, 0.f);
}

float FBSMusicModel::PvpIntensity(const FBSMusicConfig& Cfg, float PressureMine, float PressureTheirs, bool bBreachOpen,
	float HpRatio, bool bSudden)
{
	const float P = FMath::Max(FMath::Clamp(PressureMine, 0.f, 1.f), Cfg.PvpEnemyShare * FMath::Clamp(PressureTheirs, 0.f, 1.f));
	float I = Cfg.PvpPressure * P + (bBreachOpen ? Cfg.PvpBreach : 0.f) + Cfg.PvpHurt * (1.f - FMath::Clamp(HpRatio, 0.f, 1.f));
	if (bSudden)
	{
		I = FMath::Max(I, Cfg.PvpSudden);
	}
	return FMath::Clamp(I, 0.f, 1.f);
}

void FBSMusicModel::PvpLayers(const FBSMusicConfig& Cfg, float I, bool bBossOn, bool bHeroDead, float Out[3])
{
	if (bBossOn)
	{
		Copy3(Cfg.PvpBossLayers, Out);
	}
	else
	{
		const float Base = Cfg.PvpCalmVolume + (1.f - Cfg.PvpCalmVolume) * FMath::Clamp(I, 0.f, 1.f);
		float On[3];
		LayersFor(Cfg, I, On);
		Out[0] = Base;
		Out[1] = Base * On[1];
		Out[2] = Base * On[2];
	}
	DeadCut(bHeroDead, Out);
}
