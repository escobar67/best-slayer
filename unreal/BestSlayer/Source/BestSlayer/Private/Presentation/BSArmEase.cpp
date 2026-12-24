#include "Presentation/BSArmEase.h"

namespace
{
	/** Une surface qui continue jusqu'à l'axe ne raccourcit rien ; un bord franc (m) compte en entier. */
	constexpr float ArmEdgeFromM = 0.3f;
	constexpr float ArmEdgeFullM = 1.f;
	constexpr float ArmFarM = 1000.f;
}

float FBSArmEase::Carry(float FreeM, float Out, float In)
{
	// Voisine parallèle à la surface, ou qui s'en éloigne : elle ne la rencontrerait jamais
	return In < -0.01f ? FMath::Min(FreeM * Out / In, ArmFarM) : ArmFarM;
}

float FBSArmEase::Settled(const FConfig& C, float FullM, const FFan& Fan)
{
	float Long = FMath::Min(FullM, Fan.FreeM);
	const float Rows = static_cast<float>(Fan.Sides.Num() / 2 + 1);
	for (int32 I = 0; I < Fan.Sides.Num(); ++I)
	{
		const FSide& Side = Fan.Sides[I];
		const float Inner = FMath::Min(I < 2 ? Fan.FreeM : Fan.Sides[I - 2].FreeM, FullM);
		const float Edge = FMath::Clamp((Inner - FMath::Min(Side.NextM, FullM) - ArmEdgeFromM) / (ArmEdgeFullM - ArmEdgeFromM), 0.f, 1.f);
		// Plus la moustache est écartée, moins elle raccourcit : de rien au bord à tout dans l'axe
		const float Wide = static_cast<float>(I / 2 + 1) / Rows;
		Long = FMath::Min(Long, FullM - FMath::Max(FullM - Side.FreeM, 0.f) * (1.f - Wide * Wide) * Edge);
	}
	return Long;
}

float FBSArmEase::Along(const FConfig& C, float ArmM, float ShoulderM, const FFan& Fan)
{
	const float WayM = FMath::Max(FMath::Sqrt(ArmM * ArmM + ShoulderM * ShoulderM), 0.01f);
	return ArmM * Settled(C, WayM, Fan) / WayM;
}

float FBSArmEase::Step(const FConfig& C, float FullM, const FFan& Fan, float Dt)
{
	const float Must = FMath::Max(FullM - Fan.FreeM, 0.f);
	const float Want = FullM - Settled(C, FullM, Fan);
	// Ce que sentait une moustache compte encore HoldS : entre deux d'entre elles, le geste continue sans hésiter
	if (Want >= HeldM)
	{
		HeldM = Want;
		LeftS = C.HoldS;
	}
	else if (LeftS > 0.f) { LeftS -= Dt; }
	else { HeldM = Want; }
	const bool bShorten = HeldM >= Cut.Value;
	Cut.Step(HeldM, bShorten ? C.ShortenK : C.ExtendK, bShorten ? C.ShortenMS : C.ExtendMS, Dt);
	Cut.Value = FMath::Clamp(FMath::Max(Cut.Value, Must), 0.f, FMath::Max(FullM, 0.f));
	return FullM - Cut.Value;
}
