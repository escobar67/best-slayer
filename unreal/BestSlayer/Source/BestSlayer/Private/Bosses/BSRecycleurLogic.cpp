// Logique pure du Grand Recycleur : reprise de grand_recycleur.gd, boss_zones.gd > bounce,
// boss_assemble_arrival.gd (fonctions pures) et rouages_vivants.gd (fonctions pures).

#include "Bosses/BSRecycleurLogic.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace
{
	constexpr float RecLogicTwoPi = 6.28318530717958647692f;

	FVector RecLogicFlat(const FVector& V) { return FVector(V.X, V.Y, 0.f); }

	/** Modulo positif (fposmod de Godot). */
	float RecLogicPosMod(float X, float M)
	{
		const float R = std::fmod(X, M);
		return R < 0.f ? R + M : R;
	}

	float RecLogicShare(float Rpm, float Lo, float Hi)
	{
		const float H = FMath::Max(Hi, Lo + 1.f);
		return FMath::Clamp((FMath::Abs(Rpm) - Lo) / (H - Lo), 0.f, 1.f);
	}
}

// --- Géométrie --------------------------------------------------------------------------------------------------------

FVector BSRecycleurMath::RightOf(const FVector& Fwd)
{
	return FVector(-Fwd.Y, Fwd.X, 0.f).GetSafeNormal();
}

FVector BSRecycleurMath::RotateFlat(const FVector& Dir, float Angle)
{
	const float C = FMath::Cos(Angle);
	const float S = FMath::Sin(Angle);
	return FVector(Dir.X * C - Dir.Y * S, Dir.X * S + Dir.Y * C, 0.f);
}

TArray<FVector> BSRecycleurMath::ClawSpots(const FVector& Here, const FVector& Fwd, float Reach, float Side)
{
	const FVector F = RecLogicFlat(Fwd).GetSafeNormal();
	const FVector R = RightOf(F);
	const FVector Front = RecLogicFlat(Here) + F * Reach;
	return {Front - R * Side, Front + R * Side, Front};
}

FVector BSRecycleurMath::CubeSpot(const FVector& Center, float Angle, float Dist, float Limit, const FVector& ArenaCenter)
{
	const float L = FMath::Max(Limit, 0.f);
	const FVector Rel = RecLogicFlat(Center - ArenaCenter) + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Dist;
	return FVector(ArenaCenter.X + FMath::Clamp(Rel.X, -L, L), ArenaCenter.Y + FMath::Clamp(Rel.Y, -L, L), 0.f);
}

float BSRecycleurMath::CubeLimit(int32 Phase, float ArenaEdge, float EdgeMargin, float CubeSize)
{
	return (Phase >= 2 ? GrinderInnerEdge(ArenaEdge, EdgeMargin) : ArenaEdge) - CubeSize;
}

TArray<FVector> BSRecycleurMath::SawDirs(const FVector& Fwd, float AngleRad, int32 Count)
{
	TArray<FVector> Out;
	const FVector F = RecLogicFlat(Fwd).GetSafeNormal();
	const float Span = static_cast<float>(FMath::Max(Count - 1, 1));
	for (int32 i = 0; i < Count; ++i)
	{
		Out.Add(RotateFlat(F, AngleRad * (static_cast<float>(i) - static_cast<float>(Count - 1) * 0.5f) * 2.f / Span));
	}
	return Out;
}

float BSRecycleurMath::SawMarkLength(float Launch, float Tip, float Reach)
{
	return FMath::Max(Tip - Reach - Launch, 0.f);
}

float BSRecycleurMath::GrinderInnerEdge(float ArenaEdge, float EdgeMargin)
{
	return ArenaEdge - EdgeMargin;
}

bool BSRecycleurMath::InGrinder(const FVector& Rel, float InnerEdge)
{
	return FMath::Abs(Rel.X) > InnerEdge || FMath::Abs(Rel.Y) > InnerEdge;
}

float BSRecycleurMath::SawEdge(int32 Phase, float ArenaEdge, float EdgeMargin, float SawRadius)
{
	return Phase >= 2 ? GrinderInnerEdge(ArenaEdge, EdgeMargin) : ArenaEdge - SawRadius;
}

FVector BSRecycleurMath::Bounce(const FVector& Rel, const FVector& Dir, float Edge)
{
	FVector Out = Dir;
	if ((Rel.X > Edge && Out.X > 0.f) || (Rel.X < -Edge && Out.X < 0.f))
	{
		Out.X = -Out.X;
	}
	if ((Rel.Y > Edge && Out.Y > 0.f) || (Rel.Y < -Edge && Out.Y < 0.f))
	{
		Out.Y = -Out.Y;
	}
	return Out;
}

FVector BSRecycleurMath::SawCubeBounce(const FVector& SawPos, const FVector& Dir, const FVector& CubePos, float HalfCube, float Radius, bool& bHit)
{
	bHit = false;
	const FVector Rel = RecLogicFlat(SawPos - CubePos);
	const bool bTouch = FMath::Abs(Rel.X) < HalfCube + Radius && FMath::Abs(Rel.Y) < HalfCube + Radius;
	// Elle ne rebondit que si elle va vers le cube (sinon elle en sort déjà).
	if (!bTouch || FVector::DotProduct(Dir, -Rel) <= 0.f)
	{
		return Dir;
	}
	bHit = true;
	if (FMath::Abs(Rel.X) + FMath::Abs(Rel.Y) <= 0.01f * FMath::Max(HalfCube, 1e-3f))
	{
		return -Dir;
	}
	// Réflexion sur la normale (Vector3.bounce de Godot) : d − 2 (d·n) n.
	const FVector N = Rel.GetSafeNormal();
	return Dir - N * (2.f * FVector::DotProduct(Dir, N));
}

FVector BSRecycleurMath::MagnetStep(const FVector& Cube, const FVector& BossPos, float Speed, float Dt, float Arrive, bool& bArrived)
{
	const FVector To = RecLogicFlat(BossPos - Cube);
	const float Len = To.Size();
	bArrived = Len <= Arrive;
	if (bArrived)
	{
		return Cube;
	}
	return Cube + To / Len * (Speed * Dt);
}

void BSRecycleurMath::MagnetLane(const FVector& Cube, const FVector& BossPos, FVector& OutDir, float& OutLength)
{
	const FVector To = RecLogicFlat(BossPos - Cube);
	OutLength = To.Size();
	OutDir = To.GetSafeNormal();
}

// --- Griffes ----------------------------------------------------------------------------------------------------------

FBSClawSequence::FStrikes FBSClawSequence::Advance(float Dt)
{
	// Même ordre que grand_recycleur.gd > _tick_claws : coup gauche au premier pas, puis le temps avance.
	FStrikes S;
	if (Step >= 3)
	{
		return S;
	}
	if (Step == 0)
	{
		S.bLeft = true;
		Step = 1;
	}
	Time += Dt;
	if (Step == 1 && Time >= Gap)
	{
		S.bRight = true;
		Step = 2;
	}
	if (Step == 2 && Time >= Gap + Last)
	{
		S.bCenter = true;
		Step = 3;
	}
	return S;
}

float FBSClawSequence::FinalProgress() const
{
	if (Step < 2)
	{
		return 0.f;
	}
	return FMath::Clamp((Time - Gap) / FMath::Max(Last, 1e-3f), 0.f, 1.f);
}

// --- Fonte ------------------------------------------------------------------------------------------------------------

float BSRecycleurMeltdown::ActiveDuration(const TArray<float>& Waves, float Settle)
{
	float LastWave = 0.f;
	for (const float W : Waves)
	{
		LastWave = FMath::Max(LastWave, W);
	}
	return LastWave + Settle;
}

// --- Apparition « assemble » ------------------------------------------------------------------------------------------

float FBSAssembleTiming::SnapStep(int32 Count) const
{
	if (Count <= 1)
	{
		return SnapEveryS;
	}
	const float Room = (BuildEndT - (LiftT + FlightS)) / static_cast<float>(Count - 1);
	return FMath::Max(FMath::Min(SnapEveryS, Room), SnapMinS);
}

float FBSAssembleTiming::LandTime(int32 I, int32 Count) const
{
	return LiftT + FlightS + SnapStep(Count) * static_cast<float>(I);
}

float FBSAssembleTiming::JoinTime(int32 Count) const
{
	return LandTime(FMath::Max(Count - 1, 0), Count) + JoinDelayS;
}

float FBSAssembleTiming::SpinPower(float Time, int32 Count) const
{
	const float A = SpinStart(Count);
	const float B = SpinEnd(Count);
	if (Time <= A)
	{
		return 0.f;
	}
	if (Time >= B)
	{
		return 1.f;
	}
	return std::pow((Time - A) / FMath::Max(B - A, 0.01f), SpinRampPow);
}

int32 FBSAssembleTiming::PartOfPiece(int32 I, int32 Count, int32 Parts)
{
	if (Count <= 0 || Parts <= 0)
	{
		return 0;
	}
	const int32 P = static_cast<int32>(std::floor(static_cast<double>(I) * Parts / Count));
	return FMath::Clamp(P, 0, Parts - 1);
}

int32 FBSAssembleTiming::LastPieceOfPart(int32 P, int32 Count, int32 Parts)
{
	if (Count <= 0 || Parts <= 0)
	{
		return 0;
	}
	const int32 I = static_cast<int32>(std::ceil(static_cast<double>(P + 1) * Count / Parts)) - 1;
	return FMath::Clamp(I, 0, Count - 1);
}

TArray<int32> FBSAssembleTiming::ArrivalOrder(const TArray<FVector>& Homes, const FVector& Spot, float StartAngle)
{
	struct FKey { float Angle; int32 Index; };
	std::vector<FKey> Keys;
	for (int32 i = 0; i < Homes.Num(); ++i)
	{
		const FVector D = Homes[i] - Spot;
		Keys.push_back({RecLogicPosMod(FMath::Atan2(D.Y, D.X) - StartAngle, RecLogicTwoPi), i});
	}
	// Tri stable : deux morceaux au même angle gardent l'ordre de la liste (sort_custom de Godot n'est pas stable,
	// mais l'égalité exacte d'angle n'arrive pas avec des places tirées au hasard).
	std::stable_sort(Keys.begin(), Keys.end(), [](const FKey& A, const FKey& B) { return A.Angle < B.Angle; });
	TArray<int32> Out;
	for (const FKey& K : Keys)
	{
		Out.Add(K.Index);
	}
	return Out;
}

// --- Rouages vivants --------------------------------------------------------------------------------------------------

float FBSSawSpin::AngleAfter(float Rpm, float Seconds)
{
	return RecLogicPosMod(Rpm / 60.f * RecLogicTwoPi * Seconds, RecLogicTwoPi);
}

float FBSSawSpin::SparkShare(float Rpm) const
{
	return RecLogicShare(Rpm, SparkMinRpm, SparkFullRpm);
}

float FBSSawSpin::BlurShare(float Rpm) const
{
	return RecLogicShare(Rpm, BlurMinRpm, BlurFullRpm);
}

float FBSSawSpin::SparkDelay(int32 I, int32 N) const
{
	// Même hachage que rouages_vivants.gd > spark_delay (fract(sin(…) × 43758,5453)).
	const double X = std::sin(static_cast<double>(I) * 12.9898 + static_cast<double>(N) * 78.233) * 43758.5453;
	const double F = X - std::floor(X);
	return SparkEveryMinS + (SparkEveryMaxS - SparkEveryMinS) * static_cast<float>(F);
}
