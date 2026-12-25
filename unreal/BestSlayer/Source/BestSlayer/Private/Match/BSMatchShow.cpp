#include "Match/BSMatchShow.h"

#include "Hero/Common/BSFlatJson.h"
#include "Vfx/BSVfxTypes.h"

#include <cmath>

namespace
{
	/** Allumage et extinction d'une lueur d'ennemi (1/s). */
	constexpr float MatchLampRate = 4.f;
	constexpr float MatchAuraRadiusCm = 55.f;
	constexpr float MatchAuraHeightCm = 150.f;
	constexpr float MatchAuraBreath = 0.15f;
	constexpr float MatchAuraBreathSpeed = 1.6f;
}

void FBSMatchNightTuning::Load(const FBSFlatJson& Json)
{
	const auto Read = [&Json](const TCHAR* Key, float& Out, float Scale = 1.f)
	{
		Out = Json.NumberOr(FString(TEXT("neon_night.")) + Key, Out / Scale) * Scale;
	};
	Read(TEXT("ambient_mult"), AmbientMult);
	Read(TEXT("sun_mult"), SunMult);
	Read(TEXT("sky_mult"), SkyMult);
	Read(TEXT("exposure_mult"), ExposureMult);
	Read(TEXT("fog_density_mult"), FogDensityMult);
	Read(TEXT("fog_darken"), FogDarken);
	Read(TEXT("visibility_floor"), VisibilityFloor);
	Read(TEXT("hero_glow_energy"), HeroGlowEnergy);
	Read(TEXT("hero_glow_range"), HeroGlowRangeCm, 100.f);
	Read(TEXT("enemy_glow_energy"), EnemyGlowEnergy);
	Read(TEXT("enemy_glow_idle"), EnemyGlowIdle);
	Read(TEXT("enemy_glow_range"), EnemyGlowRangeCm, 100.f);
}

float FBSMatchNightTuning::At(float Mult, float K)
{
	return FMath::Lerp(1.f, Mult, FMath::Clamp(K, 0.f, 1.f));
}

float FBSMatchNightTuning::SkyLightMult(float K, float Captured) const
{
	const float Wanted = At(FMath::Max(AmbientMult, VisibilityFloor), K);
	return Wanted / FMath::Max(At(Captured, K), 0.05f);
}

float FBSMatchNightTuning::ExposureShift(float K) const
{
	return std::log2(FMath::Max(At(ExposureMult, K), 0.05f));
}

float FBSMatchNightTuning::EnemyGlow(float Telegraph) const
{
	return EnemyGlowEnergy * FMath::Lerp(EnemyGlowIdle, 1.f, FMath::Clamp(Telegraph, 0.f, 1.f));
}

void FBSMatchLampPool::Tick(const TArray<uint32>& Nearest, float Dt)
{
	const int32 Wanted = FMath::Min(Nearest.Num(), Lamps.Num());
	const auto Rank = [&Nearest, Wanted](uint32 Id)
	{
		for (int32 i = 0; i < Wanted; ++i)
		{
			if (Nearest[i] == Id) { return i; }
		}
		return -1;
	};
	for (FLamp& Lamp : Lamps)
	{
		if (Lamp.Id != 0) { Lamp.bLeaving = Rank(Lamp.Id) < 0; }
		const float Goal = Lamp.Id != 0 && !Lamp.bLeaving ? 1.f : 0.f;
		const float Step = MatchLampRate * Dt;
		Lamp.Level = Lamp.Level < Goal ? FMath::Min(Lamp.Level + Step, Goal) : FMath::Max(Lamp.Level - Step, Goal);
		if (Lamp.bLeaving && Lamp.Level <= 0.f) { Lamp = FLamp(); }
	}
	for (int32 i = 0; i < Wanted; ++i)
	{
		FLamp* Free = nullptr;
		bool bLit = false;
		for (FLamp& Lamp : Lamps)
		{
			bLit = bLit || Lamp.Id == Nearest[i];
			if (!Free && Lamp.Id == 0) { Free = &Lamp; }
		}
		if (!bLit && Free) { Free->Id = Nearest[i]; }
	}
}

void FBSMatchAura::Add(const FLinearColor& Color)
{
	Colors.Add(Color);
	for (int32 i = 0; i < Motes; ++i)
	{
		FMote M;
		// Déjà étalées dans leur vie : la colonne monte d'un trait continu, pas par bouffées
		M.Age = LifeS * static_cast<float>(i) / static_cast<float>(Motes);
		Pool.Add(M);
	}
}

void FBSMatchAura::Wear(const TArray<FLinearColor>& Tints)
{
	TArray<FLinearColor> Gained;
	for (int32 i = Worn; i < Colors.Num(); ++i) { Gained.Add(Colors[i]); }
	Colors.Reset();
	Pool.Reset();
	for (const FLinearColor& Tint : Tints) { Add(Tint); }
	Worn = Tints.Num();
	for (const FLinearColor& Tint : Gained) { Add(Tint); }
}

void FBSMatchAura::Birth(int32 Index, const FVector& Feet)
{
	FMote& M = Pool[Index];
	const int32 Seed = Index * 97 + 13 * ++M.Births;
	const int32 Group = Index / Motes;
	const float Turn = 2.f * PI * BSVfxMath::Hash(Seed, 301);
	const float Far = (MatchAuraRadiusCm + 10.f * static_cast<float>(Group)) * FMath::Lerp(0.55f, 1.f, BSVfxMath::Hash(Seed, 302));
	const FVector Out(FMath::Cos(Turn), FMath::Sin(Turn), 0.0);
	M.At = Feet + Out * static_cast<double>(Far) + FVector(0.0, 0.0, MatchAuraHeightCm * 0.65f * BSVfxMath::Hash(Seed, 303) + 8.f);
	const FVector Around(-Out.Y, Out.X, 0.0);
	M.Speed = FVector(0.0, 0.0, FMath::Lerp(25.f, 70.f, BSVfxMath::Hash(Seed, 304))) + Around * static_cast<double>(FMath::Lerp(20.f, 55.f, BSVfxMath::Hash(Seed, 305)));
	M.SizeCm = FMath::Lerp(2.f, 4.6f, BSVfxMath::Hash(Seed, 306));
	M.Age = 0.f;
	M.bLit = true;
}

void FBSMatchAura::Tick(float Dt, const FVector& Feet, bool bOn)
{
	Clock += Dt;
	Power = FMath::Clamp(Power + (bOn ? 2.f : -3.f) * Dt, 0.f, 1.f);
	for (int32 i = 0; i < Pool.Num(); ++i)
	{
		FMote& M = Pool[i];
		M.Age += Dt;
		if (M.Age >= LifeS)
		{
			const float Over = FMath::Min(M.Age - LifeS, LifeS * 0.5f);
			M.bLit = false;
			M.Age = Over;
			if (bOn) { Birth(i, Feet); }
			continue;
		}
		if (!M.bLit) { continue; }
		// Elles tournent autour de l'endroit où elles sont nées et s'allègent en montant
		const float Lean = 1.1f * Dt;
		const double X = M.Speed.X;
		M.Speed.X = X * FMath::Cos(Lean) - M.Speed.Y * FMath::Sin(Lean);
		M.Speed.Y = X * FMath::Sin(Lean) + M.Speed.Y * FMath::Cos(Lean);
		M.Speed.Z += 35.0 * static_cast<double>(Dt);
		M.At += M.Speed * static_cast<double>(Dt);
	}
}

void FBSMatchAura::Draw(FBSVfxMesh& Glow, const FVector& Eye, float EnergyRef) const
{
	const FVector2D Crisp(0.0, -1.0);
	for (int32 i = 0; i < Pool.Num(); ++i)
	{
		const FMote& M = Pool[i];
		const FVector ToEye = Eye - M.At;
		const double Reach = ToEye.Size();
		if (!M.bLit || Reach < 40.0 || (i / Motes < Worn && i % 2 == 1)) // lueur portée : une braise sur deux
		{
			continue;
		}
		const float U = M.Age / LifeS;
		const float Shape = U < 0.2f ? FMath::Lerp(0.3f, 1.f, U / 0.2f) : FMath::Lerp(1.f, 0.2f, (U - 0.2f) / 0.8f);
		const float Fade = U < 0.2f ? U / 0.2f : 1.f - (U - 0.2f) / 0.8f;
		const float Half = M.SizeCm * Shape;
		FVector Right, Up;
		BSVfxMath::Basis(ToEye / Reach, Right, Up);
		const FLinearColor& Tint = Colors[i / Motes];
		const FLinearColor Heart = BSVfxMath::WithAlpha(BSVfxMath::Mix(Tint, FLinearColor(1.f, 1.f, 1.f), 0.3f), 2.6f * Fade / FMath::Max(EnergyRef, 0.01f));
		const FLinearColor Rim = BSVfxMath::WithAlpha(Tint, 0.f);
		constexpr int32 Sides = 6;
		for (int32 S = 0; S < Sides; ++S)
		{
			const float A0 = 2.f * PI * static_cast<float>(S) / static_cast<float>(Sides);
			const float A1 = 2.f * PI * static_cast<float>(S + 1) / static_cast<float>(Sides);
			Glow.Tri(M.At, M.At + (Right * FMath::Cos(A0) + Up * FMath::Sin(A0)) * static_cast<double>(Half),
				M.At + (Right * FMath::Cos(A1) + Up * FMath::Sin(A1)) * static_cast<double>(Half), Heart, Rim, Rim, Crisp, Crisp, Crisp);
		}
	}
}

FLinearColor FBSMatchAura::LightColor() const
{
	FLinearColor Sum(0.f, 0.f, 0.f);
	if (Colors.Num() == 0)
	{
		return FLinearColor(1.f, 1.f, 1.f);
	}
	const float Part = 1.f / static_cast<float>(Colors.Num());
	for (const FLinearColor& C : Colors)
	{
		Sum.R += C.R * Part;
		Sum.G += C.G * Part;
		Sum.B += C.B * Part;
	}
	return Sum;
}

float FBSMatchAura::LightEnergy() const
{
	if (Colors.Num() == 0)
	{
		return 0.f;
	}
	const int32 Forms = Colors.Num() - Worn;
	const float Base = Forms > 0 ? 0.9f + 0.2f * static_cast<float>(Forms - 1) : 0.5f;
	return Power * Base * (1.f + MatchAuraBreath * FMath::Sin(Clock * MatchAuraBreathSpeed));
}
