#include "Presentation/BSArmEase.h"

float FBSArmEase::Step(const FConfig& C, float FullM, float FreeM, const TArray<float>& Sides, float Dt)
{
	const float Must = FMath::Max(FullM - FreeM, 0.f);
	float Want = Must;
	const float Rows = static_cast<float>(Sides.Num() / 2 + 1);
	for (int32 I = 0; I < Sides.Num(); ++I)
	{
		// Plus la moustache est écartée, moins elle raccourcit : de rien au bord à tout dans l'axe
		const float Wide = static_cast<float>(I / 2 + 1) / Rows;
		const float Near = 1.f - Wide * Wide;
		Want = FMath::Max(Want, FMath::Max(FullM - Sides[I], 0.f) * Near);
	}
	if (Want >= Cut.Value)
	{
		LeftS = C.HoldS;
		Cut.Step(Want, C.ShortenK, C.ShortenMS, Dt);
	}
	else if (LeftS > 0.f)
	{
		LeftS -= Dt;
		Cut.Speed = 0.f;
	}
	else
	{
		Cut.Step(Want, C.ExtendK, C.ExtendMS, Dt);
	}
	Cut.Value = FMath::Clamp(FMath::Max(Cut.Value, Must), 0.f, FMath::Max(FullM, 0.f));
	return FullM - Cut.Value;
}
