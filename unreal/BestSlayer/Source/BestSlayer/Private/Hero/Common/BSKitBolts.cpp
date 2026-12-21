#include "Hero/Common/BSKitBolts.h"

namespace
{
	/** Hauteur de visée de la tête chercheuse au-dessus des pieds de la cible (`kit_bolts.gd`, codée en dur). */
	constexpr float BoltHomingAimHeight = 0.65f;

	float BoltFlatDistance(const FVector& A, const FVector& B)
	{
		return FMath::Sqrt(static_cast<float>(FMath::Square(A.X - B.X) + FMath::Square(A.Y - B.Y)));
	}

	bool BoltNearlyEqual(double A, double B)
	{
		// is_equal_approx de Godot : tolérance relative 1e-5, absolue 1e-5 près de zéro
		const double Tol = FMath::Max(1e-5, FMath::Abs(A) * 1e-5);
		return FMath::Abs(A - B) < Tol;
	}

	FVector BoltRotateYaw(const FVector& V, float Deg)
	{
		const float R = FMath::DegreesToRadians(Deg);
		const double C = FMath::Cos(R);
		const double S = FMath::Sin(R);
		return FVector(V.X * C - V.Y * S, V.X * S + V.Y * C, V.Z);
	}
}

uint32 FBSKitBolts::Spawn(const FVector& Origin, const FVector& Direction, const FBSKitBolt& Proto)
{
	FBSKitBolt B = Proto;
	B.Id = NextId++;
	B.Pos = Origin;
	B.Dir = Direction.GetSafeNormal();
	B.Hits.Reset();
	Bolts.Add(B);
	return B.Id;
}

void FBSKitBolts::Tick(float Dt, IBSHeroWorld& World, IBSKitBoltHandler& Handler)
{
	TArray<uint64> Touched;
	for (int32 Index = Bolts.Num() - 1; Index >= 0; --Index)
	{
		FBSKitBolt& Bolt = Bolts[Index];
		const FVector Pos = Bolt.Pos;
		const bool bHoming = Bolt.TargetId != 0 && World.IsAlive(Bolt.TargetId);
		if (bHoming)
		{
			FVector Feet;
			if (World.TargetFeet(Bolt.TargetId, Feet))
			{
				const FVector To = Feet + FVector(0, 0, BoltHomingAimHeight) - Pos;
				if (To.SizeSquared() > 0.01)
				{
					Bolt.Dir = To.GetSafeNormal();
				}
			}
		}
		const FVector Direction = Bolt.Dir;
		const float Step = FMath::Min(Bolt.Speed * Dt, Bolt.Left);
		const FVector Desired = Pos + Direction * Step;
		const FVector Next = World.ClipPath(Pos, Desired);
		Touched.Reset();
		World.QuerySweep(Pos, Next, Bolt.Radius, Touched);
		uint64 Struck = 0;
		if (bHoming)
		{
			Struck = Touched.Contains(Bolt.TargetId) ? Bolt.TargetId : 0;
		}
		else
		{
			double Best = 1e30;
			for (const uint64 Enemy : Touched)
			{
				FVector Feet;
				if (!World.IsAlive(Enemy) || !World.TargetFeet(Enemy, Feet))
				{
					continue;
				}
				const double D = (Feet - Pos).SizeSquared();
				if (D < Best)
				{
					Best = D;
					Struck = Enemy;
				}
			}
		}
		Bolt.Pos = Next;
		Bolt.Left -= Step;
		if (Bolt.bPiercing)
		{
			for (const uint64 Enemy : Touched)
			{
				if (!Bolt.Hits.Contains(Enemy))
				{
					Bolt.Hits.Add(Enemy);
					Handler.OnBoltHit(Bolts[Index], Enemy, Pos);
				}
			}
			Struck = 0;
		}
		const bool bBlocked = (Next - Desired).SizeSquared() > 1e-8;
		if (Struck != 0)
		{
			Handler.OnBoltHit(Bolts[Index], Struck, Pos);
			Handler.OnBoltEnd(Bolts[Index], Next, Struck);
			Bolts.RemoveAt(Index);
		}
		else if (Bolts[Index].Left <= 0.f || bBlocked)
		{
			Handler.OnBoltEnd(Bolts[Index], Next, 0);
			Bolts.RemoveAt(Index);
		}
	}
}

void FBSKitBolts::EmberTargets(const IBSHeroWorld& World, const TArray<uint64>& Enemies, const FVector& Zone, float ZoneRadius,
	int32 Count, TArray<uint64>& Out)
{
	struct FEntry
	{
		uint64 Id;
		FVector Feet;
		float Dist;
		bool bIn;
	};
	TArray<FEntry> Alive;
	for (const uint64 Enemy : Enemies)
	{
		FVector Feet;
		if (World.IsAlive(Enemy) && World.TargetFeet(Enemy, Feet))
		{
			const float D = BoltFlatDistance(Feet, Zone);
			Alive.Add({Enemy, Feet, D, D <= ZoneRadius});
		}
	}
	Alive.Sort([](const FEntry& A, const FEntry& B)
	{
		if (A.bIn != B.bIn)
		{
			return B.bIn;
		}
		if (!BoltNearlyEqual(A.Dist, B.Dist))
		{
			return A.Dist < B.Dist;
		}
		// Godot : x puis z (x Godot = Y Unreal, z Godot = −X Unreal), puis l'identifiant (ordre total)
		if (!BoltNearlyEqual(A.Feet.Y, B.Feet.Y))
		{
			return A.Feet.Y < B.Feet.Y;
		}
		if (!BoltNearlyEqual(A.Feet.X, B.Feet.X))
		{
			return A.Feet.X > B.Feet.X;
		}
		return A.Id < B.Id;
	});
	Out.Reset();
	for (int32 I = 0; I < FMath::Max(Count, 0) && Alive.Num() > 0; ++I)
	{
		Out.Add(Alive[I % Alive.Num()].Id);
	}
}

float FBSKitBolts::FanSpread(int32 Count, float StepDeg, float MaxDeg)
{
	return FMath::Min(StepDeg * static_cast<float>(FMath::Max(Count - 1, 0)), MaxDeg);
}

void FBSKitBolts::Fan(const FVector& Forward, int32 Count, float SpreadDeg, TArray<FVector>& Out)
{
	Out.Reset();
	const FVector Flat = FVector(Forward.X, Forward.Y, 0.0).GetSafeNormal();
	if (Count <= 0 || Flat.SizeSquared() < 0.01)
	{
		return;
	}
	const float Half = SpreadDeg * 0.5f;
	for (int32 I = 0; I < Count; ++I)
	{
		const float T = Count == 1 ? 0.5f : static_cast<float>(I) / static_cast<float>(Count - 1);
		// Godot : rotated(UP, lerp(−half, half, t)) ; un angle Godot positif tourne à gauche = lacet Unreal négatif
		const float GodotAngle = -Half + (Half * 2.f) * T;
		Out.Add(BoltRotateYaw(Flat, -GodotAngle));
	}
}
