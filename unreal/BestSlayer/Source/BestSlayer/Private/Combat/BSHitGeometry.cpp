#include "Combat/BSHitGeometry.h"

namespace
{
	float Dist2D(const FVector& A, const FVector& B)
	{
		return FMath::Sqrt(FMath::Square(A.X - B.X) + FMath::Square(A.Y - B.Y));
	}
}

namespace BSHitGeometry
{
	FVector DirFromYaw(float YawDeg)
	{
		const float R = FMath::DegreesToRadians(YawDeg);
		return FVector(FMath::Cos(R), FMath::Sin(R), 0.f);
	}

	float YawFromDir(const FVector& Dir)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
	}

	FVector RotateYaw(const FVector& Dir, float DeltaDeg)
	{
		const float R = FMath::DegreesToRadians(DeltaDeg);
		const float C = FMath::Cos(R);
		const float S = FMath::Sin(R);
		// Z en haut, repère main gauche d'Unreal : un lacet positif tourne X vers Y (à droite vu du dessus).
		return FVector(Dir.X * C - Dir.Y * S, Dir.X * S + Dir.Y * C, 0.f);
	}

	bool InVerticalBand(const FVector& OriginFeet, float MinZ, float MaxZ, const FVector& TargetFeet, float TargetHeight)
	{
		const float Bottom = TargetFeet.Z - OriginFeet.Z;
		const float Top = Bottom + FMath::Max(TargetHeight, 0.f);
		return Top >= MinZ && Bottom <= MaxZ;
	}

	bool WedgeHits(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, float MinZ, float MaxZ,
		const FVector& TargetFeet, float TargetRadius, float TargetHeight)
	{
		if (!InVerticalBand(OriginFeet, MinZ, MaxZ, TargetFeet, TargetHeight))
		{
			return false;
		}
		const float D = Dist2D(OriginFeet, TargetFeet);
		if (D > Reach + TargetRadius)
		{
			return false;
		}
		if (D <= TargetRadius)
		{
			return true; // le héros est dans la cible
		}
		const FVector Flat(Dir.X, Dir.Y, 0.f);
		const FVector Fwd = Flat.GetSafeNormal();
		const FVector To = FVector(TargetFeet.X - OriginFeet.X, TargetFeet.Y - OriginFeet.Y, 0.f) / D;
		const float Cos = FMath::Clamp(static_cast<float>(Fwd.X * To.X + Fwd.Y * To.Y), -1.f, 1.f);
		const float Angle = FMath::RadiansToDegrees(FMath::Acos(Cos));
		// La capsule de la cible élargit l'angle vu depuis le héros
		const float Widen = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(TargetRadius / D, 0.f, 1.f)));
		return Angle <= FMath::Min(HalfAngleDeg, 89.f) + Widen;
	}

	bool DiscHits(const FVector& CenterFeet, float Radius, float Height, const FVector& TargetFeet, float TargetRadius, float TargetHeight)
	{
		return InVerticalBand(CenterFeet, 0.f, Height, TargetFeet, TargetHeight) && Dist2D(CenterFeet, TargetFeet) <= Radius + TargetRadius;
	}

	bool SweepHits(const FVector& From, const FVector& To, float Radius, const FVector& TargetFeet, float TargetRadius, float TargetHeight)
	{
		// Segment → axe vertical de la cible : distance à plat au segment, puis recoupement en hauteur.
		const FVector Seg(To.X - From.X, To.Y - From.Y, 0.f);
		const float Len2 = static_cast<float>(Seg.X * Seg.X + Seg.Y * Seg.Y);
		float T = 0.f;
		if (Len2 > 1e-8f)
		{
			T = FMath::Clamp(static_cast<float>(((TargetFeet.X - From.X) * Seg.X + (TargetFeet.Y - From.Y) * Seg.Y) / Len2), 0.f, 1.f);
		}
		const FVector P = From + (To - From) * T;
		if (Dist2D(P, TargetFeet) > Radius + TargetRadius)
		{
			return false;
		}
		const float Bottom = TargetFeet.Z;
		const float Top = Bottom + FMath::Max(TargetHeight, 0.f);
		return P.Z + Radius >= Bottom && P.Z - Radius <= Top;
	}

	float MeleeSnapYaw(const FVector& Origin, float AimYawDeg, const TArray<FVector>& Points, float ConeDeg, float MaxM)
	{
		float Best = AimYawDeg;
		float BestErr = ConeDeg;
		for (const FVector& P : Points)
		{
			const float D = Dist2D(Origin, P);
			if (D < 0.001f || D > MaxM)
			{
				continue;
			}
			const float Yaw = YawFromDir(FVector(P.X - Origin.X, P.Y - Origin.Y, 0.f));
			const float Delta = FMath::UnwindDegrees(Yaw - AimYawDeg);
			if (FMath::Abs(Delta) <= BestErr)
			{
				BestErr = FMath::Abs(Delta);
				Best = AimYawDeg + Delta;
			}
		}
		return Best;
	}
}
