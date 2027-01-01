#include "Presentation/BSArmEase.h"

namespace
{
	/** Une surface qui continue jusqu'à l'axe ne raccourcit rien ; un bord franc (m) compte en entier. */
	constexpr float ArmEdgeFromM = 0.3f;
	constexpr float ArmEdgeFullM = 1.f;
	constexpr float ArmFarM = 1000.f;
	/** Pas de côté : chemin libre en deçà duquel il est fermé, au-delà duquel il est ouvert ; marge, vivacité (1/s), pas par seconde. */
	constexpr float ArmAsideShut = 0.6f;
	constexpr float ArmAsideOpen = 0.85f;
	constexpr float ArmAsideMargin = 0.55f;
	constexpr float ArmAsideK = 14.f;
	constexpr float ArmAsidePerS = 4.f;
	/** Monter au-dessus d'un obstacle doit rendre au moins cela de bras (m). */
	constexpr float ArmRiseGainM = 0.8f;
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

FVector FBSArmEase::Within(const FVector& Origin, const FVector& Lens, const FVector& Center, double Half)
{
	if (Half <= 0.0) { return Lens; }
	const FVector A = Origin - Center;
	const FVector B = Lens - Center;
	double Part = 1.0;
	for (const FVector2D& Axis : {FVector2D(A.X, B.X), FVector2D(A.Y, B.Y)})
	{
		// Seul un axe qui sort du carré raccourcit le bras ; il garde sa direction, donc le héros sa place dans l'image
		if (FMath::Abs(Axis.X) < Half && FMath::Abs(Axis.Y) > Half)
		{
			const double Edge = Axis.Y > 0.0 ? Half : -Half;
			Part = FMath::Min(Part, (Edge - Axis.X) / (Axis.Y - Axis.X));
		}
	}
	const FVector Out = Origin + (Lens - Origin) * Part;
	return FVector(FMath::Clamp(Out.X, Center.X - Half, Center.X + Half), FMath::Clamp(Out.Y, Center.Y - Half, Center.Y + Half), Out.Z);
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

float FBSArmAside::Step(float WantM, const TArray<float>& Reach, float Dt)
{
	float Free = 1.f;
	for (int32 I = 0; I < Reach.Num(); ++I)
	{
		// Un mur de biais ne coupe que la fin du chemin : seul un vrai obstacle arrête le pas, bien avant de l'atteindre
		const float Open = FMath::Clamp((Reach[I] - ArmAsideShut) / (ArmAsideOpen - ArmAsideShut), 0.f, 1.f);
		const float Before = FMath::Clamp(Share(I) - ArmAsideMargin, 0.f, 1.f);
		Free = FMath::Min(Free, Before + (1.f - Before) * Open);
	}
	Part.Step(Free, ArmAsideK, ArmAsidePerS, Dt);
	return WantM * FMath::Clamp(Part.Value, 0.f, 1.f);
}

float FBSArmRoom::Shift(const FConfig& C, float LeftM, float RightM)
{
	const float Left = FMath::Max(C.SideM - LeftM, 0.f);
	const float Right = FMath::Max(C.SideM - RightM, 0.f);
	// Couloir : chaque côté pousse, l'objectif se tient au milieu ; il ne prend jamais plus que la place d'en face
	const float Want = FMath::Clamp(Left - Right, -C.MaxShiftM, C.MaxShiftM);
	return Want > 0.f ? FMath::Min(Want, RightM * 0.5f) : -FMath::Min(-Want, LeftM * 0.5f);
}

float FBSArmRoom::Rise(const FConfig& C, float ArmM, const TArray<float>& Free)
{
	if (ArmM >= C.ShortM) { return 0.f; }
	for (int32 I = 0; I < Free.Num(); ++I)
	{
		if (Free[I] >= C.ShortM && Free[I] > ArmM + ArmRiseGainM) { return RiseAt(C, I); }
	}
	return 0.f;
}
