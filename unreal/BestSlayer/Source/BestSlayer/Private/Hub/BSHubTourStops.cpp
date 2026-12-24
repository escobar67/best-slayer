#include "Hub/BSHubTourStops.h"

const TArray<BSHubTour::FStop>& BSHubTour::Stops()
{
	static const TArray<FStop> List = {
		{TEXT("depart"), FVector(0, 0, 0), FVector(0, 0, 0), true},
		{TEXT("forge"), FVector(7.4f, 2.2f, -1.6f), FVector(11.6f, 1.f, -7.2f)},
		{TEXT("foyer2m"), FVector(10.9f, 1.75f, -6.6f), FVector(10.9f, 1.2f, -9.1f)},
		{TEXT("enclume2m"), FVector(10.9f, 1.65f, -3.f), FVector(12.75f, 0.85f, -4.3f)},
		{TEXT("mannequin"), FVector(-7.7f, 1.65f, -2.7f), FVector(-9.4f, 1.15f, -4.8f)},
		{TEXT("mannequin_coup"), FVector(-7.7f, 1.65f, -2.7f), FVector(-9.4f, 1.15f, -4.8f), false, true},
		{TEXT("armurerie"), FVector(-6.6f, 2.1f, 5.2f), FVector(-12.2f, 1.2f, 2.6f)},
		{TEXT("armure2m"), FVector(-11.2f, 1.65f, 5.2f), FVector(-13.2f, 1.15f, 4.6f)},
		{TEXT("vasque2m"), FVector(2.4f, 1.6f, 0.9f), FVector(4.f, 1.25f, -0.6f)},
		{TEXT("stele"), FVector(7.f, 2.1f, 5.4f), FVector(11.8f, 1.3f, 2.6f)},
		{TEXT("lutrin2m"), FVector(-11.6f, 1.8f, -7.6f), FVector(-13.3f, 1.1f, -8.3f)},
		{TEXT("depart_sans_ombres"), FVector(0, 0, 0), FVector(0, 0, 0), true, false, true}};
	return List;
}

BSHubTour::FFrames BSHubTour::Measure(TArray<float> FrameMs)
{
	FFrames Out;
	Out.Count = FrameMs.Num();
	if (Out.Count == 0)
	{
		return Out;
	}
	FrameMs.Sort([](const float A, const float B) { return A < B; });
	float Sum = 0.f;
	for (const float V : FrameMs) { Sum += V; }
	Out.MeanMs = Sum / static_cast<float>(Out.Count);
	Out.P99Ms = FrameMs[FMath::Clamp(FMath::FloorToInt(static_cast<float>(Out.Count) * 0.99f), 0, Out.Count - 1)];
	Out.WorstMs = FrameMs.Last();
	return Out;
}
