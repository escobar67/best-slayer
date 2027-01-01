#include "Presentation/BSFarCrowd.h"

void FBSFarCrowd::Load(const FBSFlatJson& Json)
{
	LevelsM = Json.Numbers(TEXT("niveaux_m"));
	FloorsM = Json.Numbers(TEXT("planchers_m"));
	PoseM = Json.NumberOr(TEXT("pose_m"), 0.f);
	MarginM = Json.NumberOr(TEXT("marge_m"), 1.5f);
}

float FBSFarCrowd::SeenM(double DistanceCm, float FovDeg)
{
	const float Half = FMath::DegreesToRadians(FMath::Clamp(FovDeg, 5.f, 170.f) * 0.5f);
	return static_cast<float>(DistanceCm / 100.0) * FMath::Tan(Half);
}

float FBSFarCrowd::Drawn(float Meters, int32 Floor) const
{
	const float Least = FloorsM.IsValidIndex(Floor) ? FMath::Min(FloorsM[Floor], Meters) : 0.f;
	return FMath::Max(Meters * Reach, Least);
}

int32 FBSFarCrowd::LevelOf(float DistanceM, int32 Now, int32 LevelCount) const
{
	int32 Level = 0;
	for (int32 I = 0; I < LevelsM.Num() && I + 1 < LevelCount; ++I)
	{
		if (DistanceM >= Drawn(LevelsM[I], I) - (Now > I ? MarginM : 0.f)) { Level = I + 1; }
	}
	return Level;
}

bool FBSFarCrowd::IsSpaced(float DistanceM, bool bNow, bool bReadable) const
{
	return PoseM > 0.f && !bReadable && DistanceM >= Drawn(PoseM, 0) - (bNow ? MarginM : 0.f);
}
