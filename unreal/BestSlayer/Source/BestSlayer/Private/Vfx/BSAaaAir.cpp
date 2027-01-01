#include "Vfx/BSAaaAir.h"

bool FBSAaaAir::Load(const FBSFlatJson& Aaa, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	const auto Num = [&](const TCHAR* Key)
	{
		float V = 0.f;
		if (!Aaa.Number(FString(TEXT("shock.")) + Key, V))
		{
			OutErrors.Add(FString(TEXT("shock.")) + Key);
		}
		return V;
	};
	FrontPow = Num(TEXT("front_pow"));
	Width = Num(TEXT("width"));
	Distortion = Num(TEXT("distortion"));
	DustMix = Num(TEXT("dust_mix"));
	MaxShocks = FMath::Max(FMath::RoundToInt(Num(TEXT("max"))), 1);
	Calls.Reset();
	const FString Prefix(TEXT("shock."));
	const FString Mark(TEXT(".strength"));
	for (const FBSFlatJson::FEntry& E : Aaa.Entries)
	{
		if (!E.Key.StartsWith(Prefix) || !E.Key.EndsWith(Mark))
		{
			continue;
		}
		FBSAaaShockCall C;
		C.Name = E.Key.Mid(Prefix.Len(), E.Key.Len() - Prefix.Len() - Mark.Len());
		const FString Base = Prefix + C.Name;
		C.Strength = E.Number;
		C.RadiusCm = Aaa.NumberOr(Base + TEXT(".radius"), 0.f) * BSVfxMath::CmPerM;
		C.RadiusMult = Aaa.NumberOr(Base + TEXT(".radius_mult"), 1.f);
		C.Life = Aaa.NumberOr(Base + TEXT(".life"), Num(TEXT("life")));
		Calls.Add(C);
	}
	return OutErrors.Num() == Before;
}

bool FBSAaaAir::Play(const FString& Name, const FVector& At, float HitRadiusCm, const FLinearColor& Dust, float DelayS)
{
	for (const FBSAaaShockCall& C : Calls)
	{
		if (C.Name == Name)
		{
			FBSAaaShock S;
			S.At = At;
			S.RadiusCm = C.RadiusCm > 0.f ? C.RadiusCm : HitRadiusCm * C.RadiusMult;
			S.Life = C.Life;
			S.Strength = C.Strength;
			S.Dust = Dust;
			S.DelayS = DelayS;
			Add(S);
			return true;
		}
	}
	return false;
}

void FBSAaaAir::Add(const FBSAaaShock& Shock)
{
	if (Shocks.Num() >= MaxShocks)
	{
		Shocks.RemoveAt(0); // la plus ancienne s'efface : la dernière est celle qui compte
	}
	FBSAaaShock S = Shock;
	S.Seed = ++Serial;
	S.Age = -FMath::Max(S.DelayS, 0.f);
	Shocks.Add(S);
}

void FBSAaaAir::Step(float Dt)
{
	for (FBSAaaShock& S : Shocks)
	{
		S.Age += Dt;
	}
	Shocks.RemoveAll([](const FBSAaaShock& S) { return S.Age >= S.Life; });
}

float FBSAaaAir::Front(float T) const
{
	return 1.f - FMath::Pow(1.f - FMath::Clamp(T, 0.f, 1.f), FrontPow);
}

void FBSAaaAir::Build(const FBSAaaView& View, FBSAaaQuads& Out) const
{
	constexpr int32 Sides = 48;
	constexpr int32 Rows = 4;
	for (const FBSAaaShock& S : Shocks)
	{
		if (S.Age < 0.f)
		{
			continue;
		}
		const float T = S.Age / FMath::Max(S.Life, 0.01f);
		const float R1 = S.RadiusCm * FMath::Max(Front(T), 0.02f);
		const float R0 = FMath::Max(R1 - S.RadiusCm * Width, 0.f);
		const FVector Base = S.At + FVector(0, 0, 6);
		struct FPoint { FVector P = FVector::ZeroVector; FLinearColor C = FLinearColor(0.f, 0.f, 0.f); FVector2D Offset = FVector2D::ZeroVector; };
		const auto At = [&](int32 Side, int32 Row)
		{
			const int32 Wrapped = Side % Sides;
			const float V = static_cast<float>(Row) / Rows;
			const FVector Dir = BSVfxMath::Yaw(FVector(1, 0, 0), 360.f * static_cast<float>(Wrapped) / Sides);
			// Front inégal : la vague d'air se lit par morceaux, jamais comme un anneau régulier
			const float Noise = 0.5f * BSVfxMath::Hash(Wrapped / 2, S.Seed) + 0.5f * BSVfxMath::Hash(Wrapped / 5, S.Seed + 31);
			const float Band = FMath::Sin(V * PI) * (1.f - T) * (0.35f + 0.9f * Noise);
			FPoint Pt;
			Pt.P = Base + Dir * (FMath::Lerp(R0, R1, V) * (0.94f + 0.12f * Noise)) + FVector(0, 0, 14.f * Band);
			const double X = FVector::DotProduct(Dir, View.Right), Y = FVector::DotProduct(Dir, View.Up);
			const float Push = Distortion * S.Strength * Band;
			Pt.Offset = FVector2D(static_cast<float>(X) * Push, static_cast<float>(-Y) * Push);
			Pt.C = BSVfxMath::WithAlpha(S.Dust, FMath::Clamp(DustMix * S.Strength * Band, 0.f, 0.2f));
			return Pt;
		};
		for (int32 I = 0; I < Sides; ++I)
		{
			for (int32 R = 0; R < Rows; ++R)
			{
				const FPoint Pts[4] = {At(I, R + 1), At(I + 1, R + 1), At(I + 1, R), At(I, R)};
				const int32 First = Out.Vertices.Num();
				for (const FPoint& Pt : Pts)
				{
					Out.Vertices.Add(Pt.P);
					Out.Colors.Add(Pt.C);
					Out.UV0.Add(FVector2D(0, 0));
					Out.UV1.Add(Pt.Offset);
					Out.UV2.Add(FVector2D(0, 0));
					Out.UV3.Add(FVector2D(0, 0));
				}
				const int32 Order[6] = {0, 1, 2, 0, 2, 3};
				for (const int32 Corner : Order)
				{
					Out.Triangles.Add(First + Corner);
				}
			}
		}
	}
}

// --- Coup de poing à l'écran -----------------------------------------------------------------------------------------

bool FBSAaaPunch::Load(const FBSFlatJson& Severe, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	const auto Num = [&](const TCHAR* Key)
	{
		const FString Full = FString(TEXT("vfx.aaa.ult_camera.")) + Key;
		float V = 0.f;
		if (!Severe.Number(Full, V))
		{
			OutErrors.Add(Full);
		}
		return V;
	};
	PinchBarrel = Num(TEXT("pinch_barrel"));
	VignetteIn = Num(TEXT("vignette_in"));
	PunchBarrel = Num(TEXT("punch_barrel"));
	WaveStrength0 = Num(TEXT("wave_strength"));
	WaveReach = Num(TEXT("wave_reach"));
	Aberration0 = Num(TEXT("aberration"));
	PunchS = Num(TEXT("punch_s"));
	MaxHoldS = Num(TEXT("max_hold_s"));
	return OutErrors.Num() == Before;
}

void FBSAaaPunch::Charge(float DurationS)
{
	bCharging = Scale > 0.001f;
	bReleased = false;
	Clock = 0.f;
	ChargeS = FMath::Max(DurationS, 0.05f);
	WaveRadius = WaveStrength = Aberration = 0.f;
}

void FBSAaaPunch::Release()
{
	bCharging = false;
	bReleased = Scale > 0.001f;
	Clock = 0.f;
}

void FBSAaaPunch::Cancel()
{
	bCharging = bReleased = false;
	Barrel = Vignette = WaveRadius = WaveStrength = Aberration = 0.f;
}

void FBSAaaPunch::Step(float Dt)
{
	if (!IsActive())
	{
		return;
	}
	Clock += Dt;
	if (bCharging)
	{
		if (Clock > ChargeS + MaxHoldS)
		{
			Cancel(); // ultime interrompu : l'écran ne reste jamais pincé
			return;
		}
		const float T = FMath::Clamp(Clock / ChargeS, 0.f, 1.f);
		Barrel = PinchBarrel * (1.f - FMath::Cos(T * PI * 0.5f)) * Scale;
		Vignette = VignetteIn * T * Scale;
		return;
	}
	const auto Left = [this](float Over) { return 1.f - FMath::Clamp(Clock / FMath::Max(PunchS * Over, 0.01f), 0.f, 1.f); };
	const float U = 1.f - Left(1.f);
	Barrel = U >= 1.f ? 0.f : PunchBarrel * FMath::Pow(2.f, -10.f * U) * Scale;
	WaveRadius = WaveReach * (1.f - FMath::Pow(Left(0.9f), 3.f));
	WaveStrength = WaveStrength0 * Left(1.f) * Scale;
	Aberration = Aberration0 * Left(1.1f) * Scale;
	Vignette = VignetteIn * Left(0.6f) * Scale;
	if (Clock >= PunchS * 1.1f)
	{
		Cancel();
	}
}
