#include "Waves/BSWavePlacer.h"

#include "Progression/BSGameRng.h"

#include <cmath>

namespace
{
	/** 2π en double, comme TAU de Godot. */
	constexpr double WaveTau = 6.283185307179586476925;
	constexpr double WaveFar = 1.0e18;

	FVector2D WavePolar(const FVector2D& Center, double Angle, double Radius)
	{
		return FVector2D(Center.X + std::cos(Angle) * Radius, Center.Y + std::sin(Angle) * Radius);
	}

	/** Une porte au hasard parmi Candidates : d'abord celles à au moins MinSep de toutes les portes de Taken. */
	int32 DrawWaveGate(TArray<int32>& Candidates, const TArray<int32>& Taken, const TArray<FVector2D>& Points, double MinSep, FBSGameRng& Spawns)
	{
		TArray<int32> Apart;
		for (const int32 I : Candidates)
		{
			bool bApart = true;
			for (const int32 J : Taken)
			{
				if (BSWavePlacer::Distance(Points[I], Points[J]) < MinSep)
				{
					bApart = false;
					break;
				}
			}
			if (bApart)
			{
				Apart.Add(I);
			}
		}
		const TArray<int32>& From = Apart.Num() > 0 ? Apart : Candidates;
		const int32 Choice = From[Spawns.PickIndex(From.Num())];
		Candidates.RemoveAll([Choice](int32 I) { return I == Choice; });
		return Choice;
	}

	TArray<int32> WithoutWaveGates(const TArray<int32>& Ids, const TArray<int32>& Excluded)
	{
		TArray<int32> Out;
		for (const int32 I : Ids)
		{
			if (!Excluded.Contains(I))
			{
				Out.Add(I);
			}
		}
		return Out;
	}

	void SortWaveGates(TArray<int32>& Ids)
	{
		Ids.Sort([](int32 A, int32 B) { return A < B; });
	}
}

double BSWavePlacer::Distance(const FVector2D& A, const FVector2D& B)
{
	const double Dx = A.X - B.X;
	const double Dy = A.Y - B.Y;
	return std::sqrt(Dx * Dx + Dy * Dy);
}

double BSWavePlacer::Nearest(const FVector2D& P, const TArray<FVector2D>& Points)
{
	double Best = WaveFar;
	for (const FVector2D& Q : Points)
	{
		Best = FMath::Min(Best, Distance(P, Q));
	}
	return Best;
}

bool BSWavePlacer::InArena(const FVector2D& P, const FBSWaveTables& T)
{
	if (T.ArenaRadius > 0.0)
	{
		return P.Size() <= T.ArenaRadius;
	}
	return std::fabs(P.X) <= T.ArenaHalfSize && std::fabs(P.Y) <= T.ArenaHalfSize;
}

FVector2D BSWavePlacer::ClampToArena(const FVector2D& P, const FBSWaveTables& T)
{
	if (T.ArenaRadius > 0.0)
	{
		const double Len = P.Size();
		return Len > T.ArenaRadius ? FVector2D(P.X / Len * T.ArenaRadius, P.Y / Len * T.ArenaRadius) : P;
	}
	const double H = T.ArenaHalfSize;
	return FVector2D(FMath::Clamp(P.X, -H, H), FMath::Clamp(P.Y, -H, H));
}

bool BSWavePlacer::Escaped(const FVector2D& P, const FBSWaveTables& T)
{
	if (T.ArenaRadius > 0.0)
	{
		return P.Size() > T.ArenaRadius + T.EscapeMargin;
	}
	const double H = T.ArenaHalfSize + T.EscapeMargin;
	return std::fabs(P.X) > H || std::fabs(P.Y) > H;
}

FVector2D BSWavePlacer::KeepAway(const FVector2D& P, const TArray<FVector2D>& Heroes, double MinDistance, const FBSWaveTables& T)
{
	if (MinDistance <= 0.0 || Heroes.Num() == 0 || Nearest(P, Heroes) >= MinDistance)
	{
		return P;
	}
	FVector2D Hero = Heroes[0];
	for (const FVector2D& H : Heroes)
	{
		if (Distance(P, H) < Distance(P, Hero))
		{
			Hero = H;
		}
	}
	// Axe héros → point ; confondus : à l'opposé du centre de l'arène
	FVector2D Dir(P.X - Hero.X, P.Y - Hero.Y);
	if (Dir.Size() < 0.01)
	{
		Dir = Hero.Size() < 0.01 ? FVector2D(0.0, 1.0) : Hero;
	}
	const double Len = Dir.Size();
	Dir = FVector2D(Dir.X / Len, Dir.Y / Len);
	FVector2D Best = P;
	double BestDistance = Nearest(P, Heroes);
	const double Margin = MinDistance + 0.05;
	for (int32 K = 0; K < 13; ++K)
	{
		// Tour du héros par pas de 30°, alternés gauche / droite
		const double Turn = WaveTau / 12.0 * static_cast<double>((K + 1) / 2) * (K % 2 == 1 ? 1.0 : -1.0);
		const double C = std::cos(Turn);
		const double S = std::sin(Turn);
		const FVector2D D(Dir.X * C - Dir.Y * S, Dir.X * S + Dir.Y * C);
		const FVector2D Candidate = ClampToArena(FVector2D(Hero.X + D.X * Margin, Hero.Y + D.Y * Margin), T);
		const double Dist = Nearest(Candidate, Heroes);
		if (Dist >= MinDistance)
		{
			return Candidate;
		}
		if (Dist > BestDistance)
		{
			Best = Candidate;
			BestDistance = Dist;
		}
	}
	return Best;
}

bool BSWavePlacer::IsValid(const FVector2D& P, const TArray<FVector2D>& Heroes, const TArray<FVector2D>& Hazards,
	const FBSWaveTables& T, const IBSWaveGround& Ground)
{
	return InArena(P, T) && Nearest(P, Heroes) >= T.SpawnMinDistance && Nearest(P, Hazards) >= T.SpawnHazardDistance && Ground.IsFree(P);
}

FVector2D BSWavePlacer::PickOnRing(const FVector2D& Anchor, const TArray<FVector2D>& Heroes, const TArray<FVector2D>& Hazards,
	const FBSWaveTables& T, FBSGameRng& Spawns, const IBSWaveGround& Ground)
{
	FVector2D Best = Anchor;
	double BestDistance = -1.0;
	FVector2D Fallback = ClampToArena(Anchor, T);
	double FallbackDistance = -1.0;
	for (int32 Attempt = 0; Attempt < T.SpawnAttempts; ++Attempt)
	{
		const double Angle = Spawns.RangeF(0.0, WaveTau);
		const double Radius = Spawns.RangeF(T.SpawnRingMin, T.SpawnRingMax);
		const FVector2D P = WavePolar(Anchor, Angle, Radius);
		const double D = Nearest(P, Heroes);
		if (InArena(P, T) && Nearest(P, Hazards) >= T.SpawnHazardDistance && (D >= T.SpawnMinDistance || D > BestDistance) && Ground.IsFree(P))
		{
			if (D >= T.SpawnMinDistance)
			{
				return P;
			}
			BestDistance = D;
			Best = P;
		}
		const FVector2D Clamped = ClampToArena(P, T);
		const double ClampedDistance = Nearest(Clamped, Heroes);
		if (ClampedDistance > FallbackDistance)
		{
			FallbackDistance = ClampedDistance;
			Fallback = Clamped;
		}
	}
	return BestDistance >= 0.0 ? Best : Fallback;
}

FVector2D BSWavePlacer::GroupMember(const FVector2D& Center, const TArray<FVector2D>& Heroes, const TArray<FVector2D>& Hazards,
	const FBSWaveTables& T, FBSGameRng& Spawns, const IBSWaveGround& Ground)
{
	for (int32 Attempt = 0; Attempt < T.GroupAttempts; ++Attempt)
	{
		const double Angle = Spawns.RangeF(0.0, WaveTau);
		const double Radius = Spawns.RangeF(T.GroupRadius * 0.4, T.GroupRadius);
		const FVector2D P = WavePolar(Center, Angle, Radius);
		if (IsValid(P, Heroes, Hazards, T, Ground))
		{
			return P;
		}
	}
	return Center;
}

int32 BSWavePlacer::AnchorIndex(int32 Cursor, int32 HeroCount)
{
	const int32 N = FMath::Max(HeroCount, 1);
	return ((Cursor % N) + N) % N;
}

int32 BSWaveGates::Count(int32 W, int32 Heroes, const FBSWaveTables& T, bool bRift)
{
	const FBSWaveGateTuning& G = T.Gates;
	int32 N = W >= G.LateFromWave ? G.CountLate : G.Count;
	if (Heroes > 1)
	{
		N = FMath::Max(N, G.CoopCount);
	}
	if (bRift)
	{
		int32 R = G.RiftCount >= 0 ? G.RiftCount : N;
		if (W >= G.RiftLateFromWave && G.RiftCountLate >= 0)
		{
			R = G.RiftCountLate;
		}
		N = FMath::Max(N, R);
	}
	return FMath::Clamp(N, 1, FMath::Max(G.MaxCount, 1));
}

bool BSWaveGates::IsUsable(const FVector2D& Gate, const TArray<FVector2D>& Heroes, const FBSWaveTables& T, const IBSWaveGround& Ground)
{
	return BSWavePlacer::Nearest(Gate, Heroes) >= T.Gates.PickHeroClearance && Ground.IsFree(Gate);
}

TArray<int32> BSWaveGates::Pick(int32 N, const TArray<int32>& Previous, const TArray<FVector2D>& Heroes, const FBSWaveTables& T,
	FBSGameRng& Spawns, const IBSWaveGround& Ground)
{
	const TArray<FVector2D>& Points = T.GatePoints;
	if (Points.Num() == 0 || N <= 0)
	{
		return TArray<int32>();
	}
	TArray<int32> All;
	for (int32 i = 0; i < Points.Num(); ++i)
	{
		if (IsUsable(Points[i], Heroes, T, Ground))
		{
			All.Add(i);
		}
	}
	if (All.Num() == 0)
	{
		for (int32 i = 0; i < Points.Num(); ++i)
		{
			All.Add(i);
		}
	}
	TArray<int32> Pool = WithoutWaveGates(All, Previous);
	if (Pool.Num() < FMath::Min(N, All.Num()))
	{
		Pool = All;
	}
	const int32 Tries = N >= 3 ? FMath::Max(T.Gates.PickAttempts, 1) : 1;
	TArray<int32> Best;
	double BestGap = WaveFar;
	for (int32 Attempt = 0; Attempt < Tries; ++Attempt)
	{
		TArray<int32> Drawn;
		TArray<int32> Candidates = Pool;
		while (Drawn.Num() < N && Candidates.Num() > 0)
		{
			Drawn.Add(DrawWaveGate(Candidates, Drawn, Points, T.Gates.MinSeparation, Spawns));
		}
		const double Gap = WidestGapDegrees(Points, Drawn);
		if (Gap < BestGap)
		{
			BestGap = Gap;
			Best = Drawn;
		}
		if (Gap <= T.Gates.MaxGapDeg)
		{
			break;
		}
	}
	SortWaveGates(Best);
	return Best;
}

TArray<int32> BSWaveGates::PickMore(const TArray<int32>& Chosen, int32 N, const TArray<int32>& Previous, const TArray<FVector2D>& Heroes,
	const FBSWaveTables& T, FBSGameRng& Spawns, const IBSWaveGround& Ground)
{
	TArray<int32> Out = Chosen;
	if (Out.Num() >= N || T.GatePoints.Num() == 0)
	{
		return Out;
	}
	TArray<int32> All;
	for (int32 i = 0; i < T.GatePoints.Num(); ++i)
	{
		if (!Out.Contains(i) && IsUsable(T.GatePoints[i], Heroes, T, Ground))
		{
			All.Add(i);
		}
	}
	TArray<int32> Candidates = WithoutWaveGates(All, Previous);
	if (Candidates.Num() < FMath::Min(N - Out.Num(), All.Num()))
	{
		Candidates = All;
	}
	while (Out.Num() < N && Candidates.Num() > 0)
	{
		Out.Add(DrawWaveGate(Candidates, Out, T.GatePoints, T.Gates.MinSeparation, Spawns));
	}
	SortWaveGates(Out);
	return Out;
}

double BSWaveGates::WidestGapDegrees(const TArray<FVector2D>& Points, const TArray<int32>& Ids)
{
	if (Ids.Num() < 2)
	{
		return 360.0;
	}
	TArray<double> Angles;
	for (const int32 I : Ids)
	{
		double A = std::atan2(Points[I].Y, Points[I].X);
		if (A < 0.0)
		{
			A += WaveTau;
		}
		Angles.Add(A);
	}
	Angles.Sort([](double A, double B) { return A < B; });
	double Widest = WaveTau - Angles.Last() + Angles[0];
	for (int32 i = 1; i < Angles.Num(); ++i)
	{
		Widest = FMath::Max(Widest, Angles[i] - Angles[i - 1]);
	}
	return Widest / WaveTau * 360.0;
}

bool BSWaveGates::SpawnAt(const FVector2D& Gate, const TArray<FVector2D>& Heroes, const TArray<FVector2D>& Hazards,
	const FBSWaveTables& T, FBSGameRng& Spawns, const IBSWaveGround& Ground, FVector2D& Out)
{
	for (int32 Attempt = 0; Attempt < T.Gates.Attempts; ++Attempt)
	{
		const double Angle = Spawns.RangeF(0.0, WaveTau);
		const double Radius = Spawns.RangeF(0.0, T.Gates.Spread);
		const FVector2D P = WavePolar(Gate, Angle, Radius);
		if (BSWavePlacer::IsValid(P, Heroes, Hazards, T, Ground))
		{
			Out = P;
			return true;
		}
	}
	return false;
}
