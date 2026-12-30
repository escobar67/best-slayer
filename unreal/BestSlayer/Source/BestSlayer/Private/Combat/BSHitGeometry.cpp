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

	bool OrbWedgeHits(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, float MinZ, float MaxZ,
		const FVector& TargetFeet, float TargetRadius, float TargetHeight)
	{
		return WedgeHits(OriginFeet, Dir, Reach + OrbExtraReach, FMath::Min(HalfAngleDeg + 15.f, 89.f), MinZ, MaxZ, TargetFeet, TargetRadius, TargetHeight);
	}

	bool PitchedWedgeHits(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, float MinZ, float MaxZ,
		float PitchDeg, float PivotHeight, const FVector& TargetFeet, float TargetRadius, float TargetHeight)
	{
		if (FMath::Abs(PitchDeg) < 1e-3f)
		{
			return WedgeHits(OriginFeet, Dir, Reach, HalfAngleDeg, MinZ, MaxZ, TargetFeet, TargetRadius, TargetHeight);
		}
		const FVector Fwd = FVector(Dir.X, Dir.Y, 0.f).GetSafeNormal();
		if (Fwd.IsNearlyZero())
		{
			return false;
		}
		const FVector Right(-Fwd.Y, Fwd.X, 0.f);
		const float P = FMath::DegreesToRadians(PitchDeg);
		const float C = FMath::Cos(P);
		const float S = FMath::Sin(P);
		const float Half = FMath::Min(HalfAngleDeg, 89.f);
		constexpr int32 Samples = 9;
		for (int32 i = 0; i < Samples; ++i)
		{
			const float H = FMath::Max(TargetHeight, 0.f) * static_cast<float>(i) / static_cast<float>(Samples - 1);
			const FVector Rel = TargetFeet + FVector(0.f, 0.f, H) - OriginFeet;
			const float F = static_cast<float>(Rel.X * Fwd.X + Rel.Y * Fwd.Y);
			const float R = static_cast<float>(Rel.X * Right.X + Rel.Y * Right.Y);
			const float U = static_cast<float>(Rel.Z) - PivotHeight;
			// Rotation inverse autour du pivot : le point revient dans le repère du secteur à plat
			const float LocalF = F * C + U * S;
			const float LocalZ = -F * S + U * C + PivotHeight;
			if (LocalZ < MinZ || LocalZ > MaxZ)
			{
				continue;
			}
			const float D = FMath::Sqrt(LocalF * LocalF + R * R);
			if (D > Reach + TargetRadius)
			{
				continue;
			}
			if (D <= TargetRadius)
			{
				return true;
			}
			const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(LocalF / D, -1.f, 1.f)));
			const float Widen = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(TargetRadius / D, 0.f, 1.f)));
			if (Angle <= Half + Widen)
			{
				return true;
			}
		}
		return false;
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

	TArray<FVector> AimAssistPoints(const TArray<FAimCandidate>& Candidates)
	{
		TArray<FVector> Points;
		for (const FAimCandidate& C : Candidates)
		{
			if (!C.bEnemyProjectile)
			{
				Points.Add(C.Feet);
			}
		}
		return Points;
	}

	float StepRoom(const FVector& Feet, const FVector& Dir, const TArray<FVector>& TargetFeet, const TArray<float>& TargetRadii,
		float ConeDeg, float SeekM, float GapM)
	{
		constexpr double MaxClimb = 2.0;
		float Room = -1.f;
		for (int32 I = 0; I < TargetFeet.Num() && I < TargetRadii.Num(); ++I)
		{
			const FVector To = TargetFeet[I] - Feet;
			const float Surface = Dist2D(Feet, TargetFeet[I]) - TargetRadii[I];
			if (Surface > SeekM || FMath::Abs(To.Z) > MaxClimb) { continue; }
			// Contre la cible, l'angle ne veut plus rien dire : la place est nulle, pas « sans cible »
			const float Off = FMath::Abs(FMath::UnwindDegrees(YawFromDir(To) - YawFromDir(Dir)));
			if (Off > ConeDeg && Surface > 0.f) { continue; }
			const float Free = FMath::Max(Surface - GapM, 0.f);
			Room = Room < 0.f ? Free : FMath::Min(Room, Free);
		}
		return Room;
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
