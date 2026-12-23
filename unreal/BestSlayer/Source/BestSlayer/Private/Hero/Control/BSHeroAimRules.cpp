#include "Hero/Control/BSHeroAimRules.h"

namespace
{
	/** Longueur à plat (X, Y) d'un vecteur. */
	float AimFlatSize(const FVector& V)
	{
		return FMath::Sqrt(static_cast<float>(V.X * V.X + V.Y * V.Y));
	}

	FBSAimAngles AimAnglesOf(const FVector& D)
	{
		FBSAimAngles Out;
		Out.YawDeg = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(D.Y), static_cast<float>(D.X)));
		Out.PitchDeg = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(D.Z), AimFlatSize(D)));
		return Out;
	}
}

void FBSHeroAimConfig::Load(const FBSFlatJson& Json, TArray<FString>& OutErrors)
{
	const FBSFlatReader R(Json, TEXT("hero_controller.json"), OutErrors);
	OriginHeightM = R.Num(TEXT("aim.origin_height"));
	MaxRangeM = R.Num(TEXT("aim.max_range_m"));
	MinPointM = R.Num(TEXT("aim.min_point_m"));
	GroundMinM = R.Num(TEXT("aim.ground_min_m"));
	bAssist = Json.HasObject(TEXT("aim.assist"));
	if (!bAssist)
	{
		return;
	}
	ConeDeg = R.Num(TEXT("aim.assist.cone_deg"));
	AssistRangeM = R.Num(TEXT("aim.assist.max_range_m"));
	TargetHeightM = R.Num(TEXT("aim.assist.target_height"));
	SlowFactor = R.Num(TEXT("aim.assist.slow_factor"));
	PullDegS = R.Num(TEXT("aim.assist.pull_deg_s"));
	MeleeSnapDeg = R.Num(TEXT("aim.assist.melee_snap_deg"));
	MeleeSnapRangeM = R.Num(TEXT("aim.assist.melee_snap_range_m"));
}

FBSAimAngles FBSHeroAimRules::AimFrom(const FVector& Origin, const FVector& Point, const FVector& Fallback, float MinDist)
{
	FVector D = Point - Origin;
	if (AimFlatSize(D) < MinDist)
	{
		D = Fallback;
	}
	return D.IsNearlyZero(1e-4) ? FBSAimAngles() : AimAnglesOf(D);
}

float FBSHeroAimRules::BodyDepth(const FVector& From, const FVector& Dir, const FVector& Center, float Radius, float HitDist)
{
	const double Flat = Dir.X * Dir.X + Dir.Y * Dir.Y;
	if (Flat < 0.01)
	{
		return HitDist; // regard presque vertical : la peau suffit
	}
	const double Along = ((Center.X - From.X) * Dir.X + (Center.Y - From.Y) * Dir.Y) / Flat;
	return FMath::Clamp(static_cast<float>(Along), HitDist, HitDist + 2.f * Radius);
}

FVector FBSHeroAimRules::Direction(const FBSAimAngles& Aim)
{
	const float Yaw = FMath::DegreesToRadians(Aim.YawDeg);
	const float Pitch = FMath::DegreesToRadians(Aim.PitchDeg);
	return FVector(FMath::Cos(Pitch) * FMath::Cos(Yaw), FMath::Cos(Pitch) * FMath::Sin(Yaw), FMath::Sin(Pitch));
}

FVector FBSHeroAimRules::ClampAboveFloor(const FVector& Origin, const FVector& Dir, float Reach, float FloorZ, float Clearance)
{
	FVector P = Origin + Dir * static_cast<double>(Reach);
	const double Lowest = static_cast<double>(FloorZ + Clearance);
	if (P.Z < Lowest && Dir.Z < -0.0001)
	{
		const double T = FMath::Clamp((Origin.Z - Lowest) / -Dir.Z, 0.0, static_cast<double>(Reach));
		P = Origin + Dir * T;
		P.Z = FMath::Max(P.Z, Lowest);
	}
	return P;
}

float FBSHeroAimRules::GroundDistance(float PitchDeg, float Height, float MinDist, float MaxDist)
{
	// « > » faux aussi pour un tangage non défini (NaN) : portée pleine
	if (!(PitchDeg < -0.0057f) || Height <= 0.f)
	{
		return MaxDist;
	}
	return FMath::Clamp(Height / FMath::Tan(FMath::DegreesToRadians(-PitchDeg)), MinDist, MaxDist);
}

float FBSHeroAimRules::AngleDeg(const FVector& A, const FVector& B)
{
	// atan2 : précis aussi près de 0, où un arc cosinus en simple précision perd le demi-degré
	const FVector N = FVector::CrossProduct(A, B);
	return FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(N.Size()), static_cast<float>(FVector::DotProduct(A, B))));
}

int32 FBSHeroAimRules::Pick(const FVector& CamPos, const FVector& CamDir, const TArray<FVector>& Points, float ConeDeg, float MaxDist)
{
	int32 Best = -1;
	float BestDeg = ConeDeg;
	for (int32 I = 0; I < Points.Num(); ++I)
	{
		const FVector To = Points[I] - CamPos;
		const double Dist = To.Size();
		if (Dist < 0.001 || Dist > static_cast<double>(MaxDist))
		{
			continue;
		}
		const float Off = AngleDeg(CamDir, To);
		if (Off <= BestDeg)
		{
			BestDeg = Off;
			Best = I;
		}
	}
	return Best;
}

float FBSHeroAimRules::Slowdown(float OffAxisDeg, float ConeDeg, float SlowFactor)
{
	if (ConeDeg <= 0.f || OffAxisDeg >= ConeDeg)
	{
		return 1.f;
	}
	return FMath::Lerp(SlowFactor, 1.f, FMath::Clamp(OffAxisDeg / ConeDeg, 0.f, 1.f));
}

FBSAimAngles FBSHeroAimRules::ErrorTo(const FVector& CamPos, const FVector& CamDir, const FVector& Point)
{
	const FBSAimAngles Now = AimAnglesOf(CamDir);
	const FBSAimAngles Want = AimAnglesOf(Point - CamPos);
	FBSAimAngles Out;
	Out.YawDeg = FMath::UnwindDegrees(Want.YawDeg - Now.YawDeg);
	Out.PitchDeg = Want.PitchDeg - Now.PitchDeg;
	return Out;
}

FBSAimAngles FBSHeroAimRules::Pull(const FBSAimAngles& Error, float Stick, float PullDegS, float Dt)
{
	const float Step = PullDegS * FMath::Clamp(Stick, 0.f, 1.f) * Dt;
	const float Length = FMath::Sqrt(Error.YawDeg * Error.YawDeg + Error.PitchDeg * Error.PitchDeg);
	FBSAimAngles Out;
	if (Length < 0.0005f || Step <= 0.f)
	{
		return Out;
	}
	const float Share = FMath::Min(Step / Length, 1.f);
	Out.YawDeg = Error.YawDeg * Share;
	Out.PitchDeg = Error.PitchDeg * Share;
	return Out;
}

float FBSHeroAimRules::MeleeSnapYaw(const FVector& Origin, float AimYawDeg, const TArray<FVector>& Points, float ConeDeg, float MaxDist)
{
	float Best = AimYawDeg;
	float BestOff = ConeDeg;
	for (const FVector& P : Points)
	{
		const FVector To = P - Origin;
		const float Dist = AimFlatSize(To);
		if (Dist < 0.001f || Dist > MaxDist)
		{
			continue;
		}
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(To.Y), static_cast<float>(To.X)));
		const float Off = FMath::UnwindDegrees(Yaw - AimYawDeg);
		if (FMath::Abs(Off) <= BestOff)
		{
			BestOff = FMath::Abs(Off);
			Best = AimYawDeg + Off;
		}
	}
	return Best;
}
