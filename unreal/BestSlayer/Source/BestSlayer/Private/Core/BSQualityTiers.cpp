#include "Core/BSQualityTiers.h"

void FBSQualityTiers::Load(const FBSFlatJson& Json)
{
	const auto Fill = [&Json](const TCHAR* Key, float (&Values)[Levels])
	{
		const TArray<float> Read = Json.Numbers(Key);
		// 0 couperait tout : une faute de frappe ne doit pas effacer les effets
		for (int32 I = 0; I < Levels - 1 && I < Read.Num(); ++I) { Values[I] = FMath::Clamp(Read[I], 0.2f, 1.f); }
	};
	Fill(TEXT("ennemis_distance"), FoeReach);
	Fill(TEXT("effets_densite"), FxDensity);
}

float FBSQualityTiers::At(const float (&Values)[Levels], int32 Level)
{
	return Values[FMath::Clamp(Level, 0, Levels - 1)];
}
