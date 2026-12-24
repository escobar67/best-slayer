#include "Vfx/BSVfxFeedback.h"

namespace BSVfxFeedbackDetail
{
	void Need(const FBSFlatJson& J, const TCHAR* Key, float& Out, TArray<FString>& Errors)
	{
		if (!J.Number(Key, Out))
		{
			Errors.Add(FString(TEXT("feedback.json > ")) + Key);
		}
	}

	int32 KeepLastSecond(TArray<double>& History, double NowS)
	{
		for (int32 I = History.Num() - 1; I >= 0; --I)
		{
			if (History[I] <= NowS - 1.0)
			{
				History.RemoveAt(I);
			}
		}
		return History.Num();
	}
}

// --- Lisibilité -----------------------------------------------------------------------------------------------------

bool FBSVfxReadability::Load(const FBSFlatJson& Feedback, TArray<FString>& OutErrors)
{
	using BSVfxFeedbackDetail::Need;
	const int32 Before = OutErrors.Num();
	Need(Feedback, TEXT("readability.weights.2"), Weight2, OutErrors);
	Need(Feedback, TEXT("readability.weights.3"), Weight3, OutErrors);
	Need(Feedback, TEXT("readability.weights.4"), Weight4, OutErrors);
	Need(Feedback, TEXT("readability.reduce_above"), ReduceAbove, OutErrors);
	Need(Feedback, TEXT("readability.cut_above"), CutAbove, OutErrors);
	Need(Feedback, TEXT("readability.recover_below"), RecoverBelow, OutErrors);
	Need(Feedback, TEXT("impact.light.life_s"), HitLightS, OutErrors);
	Need(Feedback, TEXT("impact.heavy.life_s"), HitHeavyS, OutErrors);
	Need(Feedback, TEXT("impact.area.life_s"), HitAreaS, OutErrors);
	Need(Feedback, TEXT("slash.life_s"), HitSlashS, OutErrors);
	return OutErrors.Num() == Before;
}

float FBSVfxReadability::LoadAt(double NowS) const
{
	float Total = 0.f;
	for (const FActive& A : Active)
	{
		Total += A.EndS > NowS ? A.Weight : 0.f;
	}
	return Total;
}

float FBSVfxReadability::ScaleFor(int32 Priority) const
{
	if (Priority <= 2)
	{
		return 1.f;
	}
	if (Priority == 3)
	{
		return Level >= 2 ? 0.5f : 1.f;
	}
	return Level >= 2 ? 0.f : (Level == 1 ? 0.5f : 1.f);
}

int32 FBSVfxReadability::Update(double NowS)
{
	for (int32 I = Active.Num() - 1; I >= 0; --I)
	{
		if (Active[I].EndS <= NowS)
		{
			Active.RemoveAt(I);
		}
	}
	const float Sum = LoadAt(NowS);
	const int32 Needed = Sum > CutAbove ? 2 : (Sum > ReduceAbove ? 1 : 0);
	if (Needed >= Level)
	{
		Level = Needed;
	}
	else if (Sum < RecoverBelow)
	{
		Level = 0;
	}
	return Level;
}

float FBSVfxReadability::Register(int32 Priority, double NowS, float DurationS)
{
	Update(NowS);
	if (Priority <= 1)
	{
		return 1.f; // vital (héros, boss, annonces) : hors budget, jamais réduit (`readability_model.gd > register`)
	}
	const float Scale = ScaleFor(Priority);
	if (Scale > 0.f)
	{
		FActive A;
		A.EndS = NowS + static_cast<double>(FMath::Max(DurationS, 0.f));
		A.Weight = (Priority <= 2 ? Weight2 : Priority == 3 ? Weight3 : Weight4) * Scale;
		Active.Add(A);
	}
	return Scale;
}

float FBSVfxReadability::RegisterHit(double NowS, bool bHeavy, bool bArea)
{
	const float Scale = Register(3, NowS, bArea ? HitAreaS : bHeavy ? HitHeavyS : HitLightS);
	if (!bArea) { Register(3, NowS, HitSlashS); }
	return Scale;
}

void FBSVfxReadability::Reset()
{
	Active.Reset();
	Level = 0;
}

// --- Flashs ---------------------------------------------------------------------------------------------------------

bool FBSVfxFlashGate::Load(const FBSFlatJson& Feedback, TArray<FString>& OutErrors)
{
	using BSVfxFeedbackDetail::Need;
	const int32 Before = OutErrors.Num();
	float PerS = static_cast<float>(MaxPerS), RimPerS = static_cast<float>(RimMaxPerS);
	Need(Feedback, TEXT("flash.photosensitive_max_per_s"), PerS, OutErrors);
	Need(Feedback, TEXT("flash.photosensitive_enemy_mix"), SoftMix, OutErrors);
	Need(Feedback, TEXT("flash.photosensitive_rim_mix"), RimMix, OutErrors);
	Need(Feedback, TEXT("flash.photosensitive_rim_max_per_s"), RimPerS, OutErrors);
	MaxPerS = FMath::RoundToInt(PerS);
	RimMaxPerS = FMath::RoundToInt(RimPerS);
	bRimFallback = Feedback.TextOr(TEXT("flash.photosensitive_fallback"), FString()) == TEXT("rim");
	return OutErrors.Num() == Before;
}

float FBSVfxFlashGate::Request(double NowS, bool bFullscreen)
{
	if (!bPhotosensitive)
	{
		return 1.f;
	}
	if (bFullscreen || BSVfxFeedbackDetail::KeepLastSecond(History, NowS) >= MaxPerS)
	{
		return 0.f;
	}
	History.Add(NowS);
	return SoftMix;
}

FBSVfxFlashGate::FShow FBSVfxFlashGate::Resolve(float Granted, double NowS)
{
	FShow Out;
	if (Granted > 0.f)
	{
		Out.Mix = Granted;
		Out.bPeak = !bPhotosensitive;
	}
	else if (bPhotosensitive && bRimFallback && BSVfxFeedbackDetail::KeepLastSecond(RimHistory, NowS) < RimMaxPerS)
	{
		RimHistory.Add(NowS);
		Out.Mix = FMath::Clamp(RimMix, 0.f, 1.f);
		Out.bRimOnly = true;
	}
	return Out;
}

void FBSVfxFlashGate::Reset()
{
	History.Reset();
	RimHistory.Reset();
}

// --- Vibrations -----------------------------------------------------------------------------------------------------

bool FBSVfxHaptics::Load(const FBSFlatJson& Feedback, TArray<FString>& OutErrors)
{
	using BSVfxFeedbackDetail::Need;
	const int32 Before = OutErrors.Num();
	float On = 1.f;
	Need(Feedback, TEXT("haptics.enabled"), On, OutErrors);
	Need(Feedback, TEXT("haptics.min_trauma"), MinTrauma, OutErrors);
	Need(Feedback, TEXT("haptics.weak_k"), WeakK, OutErrors);
	Need(Feedback, TEXT("haptics.strong_from"), StrongFrom, OutErrors);
	Need(Feedback, TEXT("haptics.strong_k"), StrongK, OutErrors);
	Need(Feedback, TEXT("haptics.min_s"), MinS, OutErrors);
	Need(Feedback, TEXT("haptics.max_s"), MaxS, OutErrors);
	bEnabled = On > 0.5f;
	return OutErrors.Num() == Before;
}

FBSVfxHaptics::FPulse FBSVfxHaptics::Pulse(float Trauma, float Scale) const
{
	FPulse P;
	if (!bEnabled || Scale <= 0.f || Trauma < MinTrauma)
	{
		return P;
	}
	const float T = FMath::Clamp(Trauma, 0.f, 1.f);
	const float K = FMath::Clamp(Scale, 0.f, 1.f);
	const float From = FMath::Clamp(StrongFrom, 0.f, 0.99f);
	P.Weak = FMath::Clamp(T * WeakK, 0.f, 1.f) * K;
	P.Strong = FMath::Clamp((T - From) / (1.f - From) * StrongK, 0.f, 1.f) * K;
	P.DurationS = FMath::Lerp(MinS, MaxS, T);
	return P;
}

FBSVfxHaptics::FPulse FBSVfxHaptics::Request(double NowS, float Trauma, float Scale)
{
	FPulse P = Pulse(Trauma, Scale);
	if (!P.IsPlayed())
	{
		return P;
	}
	const bool bActive = NowS < EndS;
	double End = NowS + static_cast<double>(P.DurationS);
	if (bActive && Weak >= P.Weak && Strong >= P.Strong && EndS >= End)
	{
		return FPulse();
	}
	if (bActive)
	{
		P.Weak = FMath::Max(Weak, P.Weak);
		P.Strong = FMath::Max(Strong, P.Strong);
		End = FMath::Max(End, EndS);
		P.DurationS = static_cast<float>(End - NowS);
	}
	Weak = P.Weak;
	Strong = P.Strong;
	EndS = End;
	return P;
}

void FBSVfxHaptics::Reset()
{
	EndS = -1.0;
	Weak = Strong = 0.f;
}
