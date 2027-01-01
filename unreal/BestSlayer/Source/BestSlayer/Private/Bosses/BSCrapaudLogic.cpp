// Logique pure de la Mère-Crachat : mêmes résultats que laser_lock.gd, boss_zones.gd et mere_crachat.gd (Godot).

#include "Bosses/BSCrapaudLogic.h"

namespace
{
	constexpr float CrapaudPi = 3.1415926535897932f;

	FVector CrpGround(const FVector& V) { return FVector(V.X, V.Y, 0.0); }
}

// --- Laser verrouillé (laser_lock.gd) ------------------------------------------------------------------------------

int32 BSLaserLock::PickIndex(int32 Count, float Roll)
{
	if (Count <= 0)
	{
		return -1;
	}
	const float R = FMath::Clamp(Roll, 0.f, 0.999999f);
	return FMath::Clamp(static_cast<int32>(R * static_cast<float>(Count)), 0, Count - 1); // R ≥ 0 : troncature = floor
}

bool BSLaserLock::IsLocked(float Elapsed, float LockTime)
{
	return Elapsed >= LockTime;
}

float BSLaserLock::DodgeWindow(float Windup, float LockTime)
{
	return FMath::Max(Windup - LockTime, 0.f);
}

FVector BSLaserLock::Follow(const FVector& Current, const FVector& Target, float Dt, float FollowSpeed)
{
	const FVector From = CrpGround(Current);
	const FVector Off = CrpGround(Target) - From;
	const double Step = static_cast<double>(FMath::Max(FollowSpeed * Dt, 0.f));
	const double Dist = Off.Size();
	return Dist <= Step || Dist < 1e-9 ? CrpGround(Target) : From + Off / Dist * Step;
}

FVector BSLaserLock::AimDir(const FVector& BossPos, const FVector& Point, const FVector& Fallback, float MinDist)
{
	const FVector Off = CrpGround(Point - BossPos);
	return Off.Size() > MinDist ? Off.GetSafeNormal() : Fallback;
}

float BSLaserLock::BeamLength(float Wall, float MaxLength)
{
	return Wall >= 0.f ? FMath::Min(Wall, MaxLength) : MaxLength;
}

bool BSLaserLock::Hits(const FVector& BossPos, const FVector& Dir, float Length, const FVector& HeroPos, float Front, float Width)
{
	const FVector D = CrpGround(Dir);
	if (D.Size() < 0.01)
	{
		return false;
	}
	const FVector N = D.GetSafeNormal();
	const FVector Rel = CrpGround(HeroPos - BossPos);
	const double Along = FVector::DotProduct(Rel, N);
	const double Lateral = FMath::Abs(Rel.X * N.Y - Rel.Y * N.X);
	return Along >= Front && Along <= Length && Lateral <= Width * 0.5;
}

bool BSLaserLock::CanHit(float LastT, float Now, float Tick)
{
	return LastT < 0.f || Now - LastT >= Tick - 0.0001f;
}

FVector BSLaserLock::PushDir(const FVector& BossPos, const FVector& Dir, const FVector& HeroPos)
{
	const FVector Side = FVector(-Dir.Y, Dir.X, 0.0).GetSafeNormal();
	const FVector Rel = CrpGround(HeroPos - BossPos);
	return FVector::DotProduct(Rel, Side) >= 0.0 ? Side : -Side;
}

float BSLaserLock::FireEnvelope(float T, float BeamTime, float Fade)
{
	if (T < 0.f || T > BeamTime)
	{
		return 0.f;
	}
	const float F = FMath::Clamp(Fade, 0.01f, FMath::Max(BeamTime, 0.01f));
	return FMath::Clamp((BeamTime - T) / F, 0.f, 1.f);
}

float BSLaserLock::ReticleRadius(float Elapsed, float LockTime, float RadiusStart, float RadiusLock)
{
	const float K = FMath::Clamp(Elapsed / FMath::Max(LockTime, 0.01f), 0.f, 1.f);
	const float S = K * K * (3.f - 2.f * K);
	return RadiusStart + (RadiusLock - RadiusStart) * S;
}

// --- Autres attaques (mere_crachat.gd, boss_zones.gd) --------------------------------------------------------------

TArray<FVector> BSCrapaudMath::StarDirs(float Start, int32 Count)
{
	TArray<FVector> Out;
	for (int32 i = 0; i < Count; ++i)
	{
		const float A = Start + 2.f * CrapaudPi * static_cast<float>(i) / static_cast<float>(Count);
		Out.Add(FVector(FMath::Cos(A), FMath::Sin(A), 0.f));
	}
	return Out;
}

FVector BSCrapaudMath::MortarSpot(const FVector& Center, float Angle, float Dist, const FVector& ArenaCenter, float Limit)
{
	const double X = Center.X + FMath::Cos(Angle) * Dist;
	const double Y = Center.Y + FMath::Sin(Angle) * Dist;
	const double L = FMath::Max(Limit, 0.f);
	return FVector(FMath::Clamp(X, ArenaCenter.X - L, ArenaCenter.X + L), FMath::Clamp(Y, ArenaCenter.Y - L, ArenaCenter.Y + L), 0.0);
}

int32 BSCrapaudMath::GulpOrbs(int32 Puddles, int32 PerOrb, int32 Least, int32 Most)
{
	const int32 Raw = FMath::CeilToInt(static_cast<float>(Puddles) / static_cast<float>(FMath::Max(PerOrb, 1)));
	return FMath::Clamp(Raw, Least, Most);
}

FVector BSCrapaudMath::FanDir(const FVector& Aim, float Spread, int32 I, int32 Count)
{
	const float A = Spread * (static_cast<float>(I) - static_cast<float>(Count - 1) * 0.5f);
	const FVector D = CrpGround(Aim).GetSafeNormal();
	const double C = FMath::Cos(A);
	const double S = FMath::Sin(A);
	return FVector(D.X * C - D.Y * S, D.X * S + D.Y * C, 0.0);
}

FVector BSCrapaudMath::PullStep(const FVector& BossPos, const FVector& HeroPos, float Dt, float Stop, float Radius, float Speed)
{
	const FVector To = CrpGround(BossPos - HeroPos);
	const double D = To.Size();
	if (D <= Stop || D > Radius)
	{
		return FVector::ZeroVector;
	}
	return To / D * (Speed * Dt);
}

bool BSCrapaudMath::IsFrontHit(const FVector& BossForward, const FVector& BossPos, const FVector& Origin, float MinDist)
{
	const FVector From = CrpGround(Origin - BossPos);
	return From.Size() > MinDist && FVector::DotProduct(CrpGround(BossForward), From.GetSafeNormal()) > 0.0;
}

FVector BSCrapaudMath::IdleMove(const FVector& ToTarget, float Dist, float KeepMin, float KeepMax, float Speed)
{
	const FVector Dir = CrpGround(ToTarget) / FMath::Max(static_cast<double>(Dist), 0.01);
	if (Dist < KeepMin)
	{
		return -Dir * Speed;
	}
	if (Dist > KeepMax)
	{
		return Dir * Speed;
	}
	// Entre les deux : elle tourne autour du héros (dir.cross(UP) de mere_crachat.gd, même sens une fois le repère converti),
	// à 60 % de sa vitesse.
	return FVector(-Dir.Y, Dir.X, 0.0) * (Speed * 0.6);
}

FVector BSCrapaudMath::FarPoint(const FVector& ArenaCenter, float StartRad, int32 Points, float Radius, const FVector& Target, bool bHasTarget)
{
	FVector Best = ArenaCenter;
	double BestDist = -1.0;
	for (const FVector& Dir : StarDirs(StartRad, Points))
	{
		const FVector P = ArenaCenter + Dir * Radius;
		const double D = bHasTarget ? CrpGround(P - Target).Size() : 0.0;
		if (D > BestDist)
		{
			BestDist = D;
			Best = P;
		}
	}
	return Best;
}

FVector BSCrapaudMath::HopPosition(const FVector& From, const FVector& To, float K, float Height)
{
	const double C = FMath::Clamp(K, 0.f, 1.f);
	return From + (To - From) * C + FVector(0.0, 0.0, FMath::Sin(static_cast<float>(C) * CrapaudPi) * Height);
}

float BSCrapaudMath::FallSeconds(float HeightCm)
{
	constexpr float HeavyFallCmS2 = 4000.f; // quatre fois la pesanteur : deux mètres et demi en 0,35 s
	return FMath::Clamp(FMath::Sqrt(2.f * FMath::Max(HeightCm, 0.f) / HeavyFallCmS2), 0.12f, 0.45f);
}

FVector BSCrapaudMath::FallPosition(const FVector& From, const FVector& To, float K)
{
	const double C = FMath::Clamp(K, 0.f, 1.f);
	const FVector Flat = From + (To - From) * C;
	return FVector(Flat.X, Flat.Y, From.Z + (To.Z - From.Z) * C * C);
}

FVector BSCrapaudMath::FallSpot(const FVector& At, const FVector& Hero, float GapCm, const FVector& Away, const FVector& ArenaCenter, float LimitCm)
{
	FVector Spot = At;
	const FVector Apart(At.X - Hero.X, At.Y - Hero.Y, 0.0);
	if (Apart.Size() < GapCm)
	{
		const FVector Side = Apart.Size() > 1.0 ? Apart : FVector(Away.X, Away.Y, 0.0);
		Spot = FVector(Hero.X, Hero.Y, At.Z) + (Side.IsNearlyZero() ? FVector(1.0, 0.0, 0.0) : Side.GetSafeNormal()) * GapCm;
	}
	Spot.X = FMath::Clamp(Spot.X, ArenaCenter.X - LimitCm, ArenaCenter.X + LimitCm);
	Spot.Y = FMath::Clamp(Spot.Y, ArenaCenter.Y - LimitCm, ArenaCenter.Y + LimitCm);
	return Spot;
}

// --- Sol acide ------------------------------------------------------------------------------------------------------

int32 FBSCrapaudAcid::Mark(const FVector& At, int32 Order, float Total)
{
	FShot& S = Shots.AddDefaulted_GetRef();
	S.Id = NextId++;
	S.At = At;
	S.Order = Order;
	S.Total = FMath::Max(Total, 0.01f);
	return S.Id;
}

TArray<int32> FBSCrapaudAcid::Release(float Flight)
{
	TArray<int32> Ids;
	for (FShot& S : Shots)
	{
		if (!S.bReleased)
		{
			S.bReleased = true;
			S.FlightLeft = Flight;
			Ids.Add(S.Id);
		}
	}
	return Ids;
}

TArray<int32> FBSCrapaudAcid::DropUnreleased()
{
	TArray<int32> Ids;
	for (const FShot& S : Shots)
	{
		if (!S.bReleased)
		{
			Ids.Add(S.Id);
		}
	}
	Shots.RemoveAll([](const FShot& S) { return !S.bReleased; });
	return Ids;
}

FBSCrapaudAcid::FStepResult FBSCrapaudAcid::Tick(float Dt)
{
	FStepResult R;
	for (FShot& S : Shots)
	{
		S.Elapsed += Dt;
		if (S.bReleased)
		{
			S.FlightLeft -= Dt;
			if (S.FlightLeft <= 0.f)
			{
				R.Landed.Add(S);
			}
		}
	}
	Shots.RemoveAll([](const FShot& S) { return S.bReleased && S.FlightLeft <= 0.f; });
	for (FPuddle& P : Puddles)
	{
		P.Age += Dt;
		P.TickLeft -= Dt;
		if (P.TickLeft <= 0.f)
		{
			P.TickLeft = TickInterval;
			R.PuddleHits.Add(P);
		}
		if (P.Age >= Duration)
		{
			R.Expired.Add(P.Id);
		}
	}
	const float Life = Duration;
	Puddles.RemoveAll([Life](const FPuddle& P) { return P.Age >= Life; });
	return R;
}

int32 FBSCrapaudAcid::AddPuddle(const FVector& At, TArray<int32>& Evicted)
{
	while (MaxPuddles > 0 && Puddles.Num() >= MaxPuddles)
	{
		Evicted.Add(Puddles[0].Id);
		Puddles.RemoveAt(0);
	}
	FPuddle& P = Puddles.AddDefaulted_GetRef();
	P.Id = NextId++;
	P.At = At;
	return P.Id;
}

int32 FBSCrapaudAcid::Swallow()
{
	const int32 Count = Puddles.Num();
	Puddles.Reset();
	Shots.Reset();
	return Count;
}

void FBSCrapaudAcid::Clear()
{
	Shots.Reset();
	Puddles.Reset();
}
