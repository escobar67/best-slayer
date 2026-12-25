#include "Audio/BSMusicMixer.h"

#include "Audio/BSMusicModel.h"
#include "Audio/BSVoiceModel.h"

#include <cmath>

int32 FBSMusicMixer::AddTheme(const FString& Name, EBSMusicMode Mode, float DurationS, bool bLoop)
{
	int32 Index = Find(Name);
	if (Index < 0)
	{
		Index = Themes.Num();
		Themes.Add(FBSMusicThemeState());
		for (int32 L = 0; L < FBSMusicModel::LayerCount; ++L)
		{
			OutDb.Add(SilentDb);
		}
	}
	FBSMusicThemeState& T = Themes[Index];
	T.Name = Name;
	T.Mode = Mode;
	T.DurationS = DurationS;
	T.bLoop = bLoop;
	return Index;
}

int32 FBSMusicMixer::Find(const FString& Name) const
{
	for (int32 I = 0; I < Themes.Num(); ++I)
	{
		if (Themes[I].Name == Name)
		{
			return I;
		}
	}
	return -1;
}

EBSMusicMode FBSMusicMixer::ModeOf(const FString& Name) const
{
	const int32 I = Find(Name);
	return I >= 0 ? Themes[I].Mode : EBSMusicMode::None;
}

FString FBSMusicMixer::PlayableTheme(const FString& Name) const
{
	if (Name.IsEmpty())
	{
		return FString();
	}
	if (ModeOf(Name) != EBSMusicMode::None)
	{
		return Name;
	}
	const FString Arena = FBSMusicModel::ArenaTheme();
	if (Name != Arena && ModeOf(Arena) != EBSMusicMode::None)
	{
		return Arena;
	}
	const FString Hub = FBSMusicModel::HubTheme();
	if (Name != Hub && ModeOf(Hub) != EBSMusicMode::None)
	{
		return Hub;
	}
	return FString();
}

void FBSMusicMixer::Request(const FBSMusicConfig& Cfg, const FString& Theme, const float Layers[3])
{
	const bool bChanged = Theme != CurrentTheme;
	CurrentTheme = Theme;
	for (int32 L = 0; L < FBSMusicModel::LayerCount; ++L)
	{
		TargetLayers[L] = Layers[L];
	}
	const int32 Index = Find(Theme);
	if (Index >= 0)
	{
		// Redemandée à chaque image : une piste de fin déjà jouée se tait jusqu'à ce qu'un autre thème passe
		Themes[Index].bDone = Themes[Index].bDone && !bChanged;
		StartIfStopped(Index);
	}
}

void FBSMusicMixer::StartIfStopped(int32 Index)
{
	FBSMusicThemeState& T = Themes[Index];
	if (T.Mode == EBSMusicMode::None || T.bPlaying || T.bDone)
	{
		return;
	}
	T.bPlaying = true;
	T.PositionS = 0.f;
	if (!StartList.Contains(Index))
	{
		StartList.Add(Index);
	}
}

void FBSMusicMixer::RestartIfSilent(int32 Index)
{
	FBSMusicThemeState& T = Themes[Index];
	if (T.Mode == EBSMusicMode::None)
	{
		return;
	}
	for (float V : T.Vol)
	{
		if (V > 0.001f)
		{
			return;
		}
	}
	// Un thème qui entre muet repart du début : son premier temps tombe sur la barre du thème sortant
	T.bEntering = true;
	T.bPlaying = true;
	T.PositionS = 0.f;
	if (!StartList.Contains(Index))
	{
		StartList.Add(Index);
	}
}

float FBSMusicMixer::WaitForBar(const FBSMusicConfig& Cfg) const
{
	if (!Cfg.bBarSync || CurrentTheme == FString(TEXT("local_loading")))
	{
		return 0.f;
	}
	const int32 Index = Find(AppliedThemeName);
	if (Index < 0 || !Themes[Index].bPlaying)
	{
		return 0.f;
	}
	float Bpm = 0.f;
	int32 Beats = 0;
	FBSMusicModel::TempoOf(Cfg, AppliedThemeName, Bpm, Beats);
	return FBSMusicModel::SecondsToNextBar(Themes[Index].PositionS, Bpm, Beats);
}

void FBSMusicMixer::UpdateBarSync(const FBSMusicConfig& Cfg, float Dt)
{
	if (CurrentTheme == AppliedThemeName && FBSMusicModel::LayersEqual(TargetLayers, AppliedLayers))
	{
		BarWait = -1.f;
		return;
	}
	if (BarWait < 0.f)
	{
		BarWait = WaitForBar(Cfg);
	}
	BarWait = bMomentNow ? 0.f : BarWait - Dt;
	if (BarWait > 0.f)
	{
		return;
	}
	const bool bThemeChanged = CurrentTheme != AppliedThemeName;
	if (bThemeChanged)
	{
		const bool bSameBoss = !CurrentTheme.IsEmpty() && !AppliedThemeName.IsEmpty()
			&& (Cfg.Score.Finale.Get(AppliedThemeName) == CurrentTheme || Cfg.Score.Finale.Get(CurrentTheme) == AppliedThemeName);
		LeaveFadeS = bSameBoss ? Cfg.Score.CutFadeS : -1.f;
	}
	AppliedThemeName = CurrentTheme;
	for (int32 L = 0; L < FBSMusicModel::LayerCount; ++L)
	{
		AppliedLayers[L] = TargetLayers[L];
	}
	BarWait = -1.f;
	if (bComeBack && !bMomentNow)
	{
		bComeBack = false;
		const int32 Back = Find(AppliedThemeName);
		if (Back >= 0)
		{
			Themes[Back].bEntering = true;
		}
	}
	if (bThemeChanged)
	{
		const int32 Index = Find(AppliedThemeName);
		if (Index >= 0)
		{
			RestartIfSilent(Index);
		}
	}
}

void FBSMusicMixer::Tick(const FBSMusicConfig& Cfg, float Dt, float DuckDbNow, float BusTrimDb)
{
	// Horloges : avancent avant le calage (la position lue est celle de cette image)
	for (FBSMusicThemeState& T : Themes)
	{
		if (!T.bPlaying)
		{
			continue;
		}
		T.PositionS += Dt;
		if (T.DurationS > 0.f && T.PositionS >= T.DurationS)
		{
			if (T.bLoop)
			{
				T.PositionS = static_cast<float>(std::fmod(static_cast<double>(T.PositionS), static_cast<double>(T.DurationS)));
			}
			else
			{
				T.bPlaying = false;   // piste de fin : jouée une fois, puis le silence
				T.bDone = true;
				T.PositionS = 0.f;
			}
		}
	}
	UpdateBarSync(Cfg, Dt);
	const float Trim = BusTrimDb + DuckDbNow;
	for (int32 Index = 0; Index < Themes.Num(); ++Index)
	{
		FBSMusicThemeState& T = Themes[Index];
		const bool bApplied = T.Name == AppliedThemeName;
		bool bAudible = false;
		T.bEntering = T.bEntering && bApplied;
		float FadeS = bApplied ? (T.bEntering && Cfg.Score.EnterFadeS > 0.f ? Cfg.Score.EnterFadeS : -1.f) : (LeaveFadeS > 0.f ? LeaveFadeS : Cfg.ThemeFadeS);
		if (MomentFadeS > 0.f && !T.bEntering)   // un thème qui entre garde son attaque
		{
			FadeS = MomentFadeS;
		}
		bool bReached = true;
		for (int32 L = 0; L < FBSMusicModel::LayerCount; ++L)
		{
			const float Target = bApplied ? AppliedLayers[L] : 0.f;
			T.Vol[L] = FBSMusicModel::StepVolume(Cfg, T.Vol[L], Target, Dt, FadeS);
			bReached = bReached && FMath::Abs(T.Vol[L] - Target) < 0.001f;
			bAudible = bAudible || T.Vol[L] > 0.001f;
		}
		T.bEntering = T.bEntering && !bReached;
		const float Gain = Trim + FBSMusicModel::ThemeGainDb(Cfg, T.Name);
		for (int32 L = 0; L < FBSMusicModel::LayerCount; ++L)
		{
			float V = T.Vol[L];
			if (T.Mode == EBSMusicMode::Single)
			{
				V = L == 0 ? FBSMusicModel::SingleVolume(T.Vol) : 0.f;
			}
			OutDb[Index * FBSMusicModel::LayerCount + L] = (V <= 0.001f || T.Mode == EBSMusicMode::None || !T.bPlaying)
				? SilentDb : BSAudioMath::LinearToDb(V) + Gain;
		}
		if (!bAudible && !bApplied && T.Name != CurrentTheme && T.bPlaying)
		{
			T.bPlaying = false;
			T.PositionS = 0.f;
			StopList.Add(Index);
		}
	}
}

float FBSMusicMixer::LayerDb(int32 Index, int32 Layer) const
{
	return Index >= 0 && Index < Themes.Num() ? OutDb[Index * FBSMusicModel::LayerCount + Layer] : SilentDb;
}
