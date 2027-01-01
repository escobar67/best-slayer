#include "Combat/BSFeedbackModels.h"

bool FBSHitstopModel::bAllowed = true;

int32 FBSHitstopModel::Request(int64 NowMs, int32 DurationMs)
{
	if (DurationMs <= 0 || !bAllowed)
	{
		return 0;
	}
	History.RemoveAll([this, NowMs](const FEntry& E) { return E.AtMs <= NowMs - WindowMs; });
	int64 Used = 0;
	int64 UsedLight = 0;
	for (const FEntry& E : History)
	{
		Used += E.AddedMs;
		UsedLight += E.bStrong ? 0 : E.AddedMs;
	}
	const int64 Start = FMath::Max(EndMs, NowMs);
	const int64 Wanted = NowMs + DurationMs - Start;
	const bool bTiers = Tiers.StrongFromMs > 0;
	// Un coup fort passe en entier ou pas du tout : jamais de gel coupé à mi-course
	const bool bStrong = bTiers && DurationMs >= Tiers.StrongFromMs && Used + Wanted <= Tiers.TotalPerSMs;
	const int64 Room = bTiers ? FMath::Min(Tiers.LightPerSMs - UsedLight, Tiers.TotalPerSMs - Used) : BudgetMs - Used;
	const int64 Extension = bStrong ? Wanted : FMath::Min<int64>(Wanted, Room);
	if (Extension <= 0)
	{
		return 0;
	}
	EndMs = Start + Extension;
	History.Add({NowMs, static_cast<int32>(Extension), bStrong});
	return static_cast<int32>(Extension);
}

int32 FBSHitstopModel::UsedInWindow(int64 NowMs) const
{
	int32 Used = 0;
	for (const FEntry& E : History)
	{
		if (E.AtMs > NowMs - WindowMs)
		{
			Used += E.AddedMs;
		}
	}
	return Used;
}

void FBSHitstopModel::Reset()
{
	EndMs = 0;
	History.Reset();
}

float FBSShakeModel::Noise(float T, float Phase)
{
	return FMath::Clamp(0.6f * FMath::Sin(T * 37.f + Phase) + 0.4f * FMath::Sin(T * 59.f + Phase * 1.7f), -1.f, 1.f);
}

FVector FBSShakeModel::Offset(float T, float Setting) const
{
	const float K = Trauma * Trauma * FMath::Clamp(Setting, 0.f, 1.f);
	if (K <= 0.f)
	{
		return FVector(0, 0, 0);
	}
	FVector2D Flat(Noise(T, 0.f), Noise(T, 7.3f));
	if (Along > 0.f && Axis.SizeSquared() > 0.5)
	{
		// Même force, mais l'écran cogne dans l'axe du coup au lieu de trembler en tous sens
		const FVector2D Line = Axis * static_cast<double>(Noise(T, 0.f));
		Flat = Flat + (Line - Flat) * static_cast<double>(FMath::Clamp(Along, 0.f, 1.f));
	}
	return FVector(Flat.X * MaxOffset * K, Flat.Y * MaxOffset * K, Noise(T, 13.1f) * MaxRollDeg * K);
}

void FBSCameraKickModel::Kick(float NowS, float AmountM, const FVector2D& InDir)
{
	if (AmountM <= 0.f || InDir.SizeSquared() < 1e-6f)
	{
		return;
	}
	if (Amp * Envelope(NowS - StartS) > AmountM)
	{
		return;
	}
	StartS = NowS;
	Amp = AmountM;
	Dir = InDir.GetSafeNormal();
}

float FBSCameraKickModel::Envelope(float T) const
{
	const float SafeIn = FMath::Max(InS, 0.f);
	const float SafeOut = FMath::Max(OutS, 0.001f);
	if (T < 0.f || T >= SafeIn + SafeOut)
	{
		return 0.f;
	}
	if (T < SafeIn)
	{
		return FMath::Sin(T / SafeIn * PI * 0.5f);
	}
	const float U = (T - SafeIn) / SafeOut;
	return 1.f - U * U * (3.f - 2.f * U);
}

FVector2D FBSCameraKickModel::Offset(float NowS, float Setting) const
{
	return Dir * (Amp * Envelope(NowS - StartS) * FMath::Clamp(Setting, 0.f, 1.f));
}

namespace BSHitstopReturn
{
	double Recoil(double Clock, double Elapsed, float PunchM, float ShakeM, float ShakeHz)
	{
		const double Turn = 2.0 * static_cast<double>(PI) * ShakeHz;
		if (PunchM <= 0.f)
		{
			return FMath::Sin(Clock * Turn) * ShakeM;
		}
		// Amorti en 45 ms environ : le coup se lit au premier instant, la pose revient au calme avant la reprise
		const double Fade = FMath::Exp(-FMath::Max(Elapsed, 0.0) / 0.045);
		return FMath::Cos(FMath::Max(Elapsed, 0.0) * Turn) * PunchM * Fade;
	}

	FVector Held(const FVector& FrozenCm, const FVector& SimCm, bool bOwnBody)
	{
		const FVector Gap = FrozenCm - SimCm;
		const double Far = Gap.Size();
		return !bOwnBody || Far <= OwnLeadCm ? FrozenCm : SimCm + Gap * (OwnLeadCm / Far);
	}

	FVector Remaining(const FVector& GapAtRelease, float Elapsed, float ReturnS, float MaxM)
	{
		if (GapAtRelease.Size() > MaxM || ReturnS <= 0.f || Elapsed >= ReturnS)
		{
			return FVector(0, 0, 0);
		}
		const float U = FMath::Clamp(Elapsed / ReturnS, 0.f, 1.f);
		const float EaseOut = 1.f - (1.f - U) * (1.f - U);
		return GapAtRelease * (1.f - EaseOut);
	}
}
