#include "Arena/BSArenaFadeRamp.h"

#include "Hero/Common/BSFlatJson.h"

void FBSArenaFadeRamp::Load(const FBSFlatJson& Grade)
{
	StartSat = FMath::Clamp(Grade.NumberOr(TEXT("decor_desaturation.start"), 1.f), 0.f, 1.f);
	EndSat = FMath::Clamp(Grade.NumberOr(TEXT("decor_desaturation.end"), StartSat), 0.f, 1.f);
	FadeS = Grade.NumberOr(TEXT("decor_desaturation.time_s"), 0.f);
}

float FBSArenaFadeRamp::SaturationAt(double Seconds, float Cap) const
{
	const float Now = FadeS > 0.f ? FMath::Lerp(StartSat, EndSat, FMath::Clamp(static_cast<float>(Seconds) / FadeS, 0.f, 1.f)) : StartSat;
	return FMath::Min(Now / FMath::Max(Cap, 0.01f), 1.f);
}
