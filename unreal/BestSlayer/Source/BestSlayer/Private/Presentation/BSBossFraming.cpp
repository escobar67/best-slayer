#include "Presentation/BSBossFraming.h"

namespace
{
	/** Angle (degrés) d'un point vu à DistanceM et HeightM de la caméra. */
	float FramingElevationDeg(float HeightM, float DistanceM)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(HeightM, FMath::Max(DistanceM, 0.1f)));
	}
}

float FBSBossFraming::TiltDeg(const FView& View) const
{
	const float HalfTan = FMath::Tan(FMath::DegreesToRadians(View.VerticalFovDeg * 0.5f));
	const float TopOffDeg = FMath::RadiansToDegrees(FMath::Atan(TopScreen * HalfTan));
	const float HeroOffDeg = FMath::RadiansToDegrees(FMath::Atan(HeroScreen * HalfTan));
	const float Wanted = FramingElevationDeg(View.BossTopM - View.CameraHeightM, View.BossDistanceM) - TopOffDeg - View.PitchDeg;
	const float Allowed = FramingElevationDeg(HeroKeepM - View.CameraHeightM, View.HeroDistanceM) + HeroOffDeg - View.PitchDeg;
	return FMath::Clamp(FMath::Min(Wanted, Allowed), 0.f, MaxTiltDeg);
}
