#include "Vfx/BSAaaZone.h"

#include "Vfx/BSVfxDanger.h"

bool FBSAaaZoneMark::Covers(const FVector& Point) const
{
	if (Shape == 3) { return Gap(Point) <= 0.f; }
	const FVector Rel(Point.X - Center.X, Point.Y - Center.Y, 0.0);
	if (Shape == 1)
	{
		const FVector D = BSVfxMath::Flat(Dir);
		return FMath::Abs(FVector::DotProduct(Rel, D)) <= HalfAlong && FMath::Abs(Rel.X * D.Y - Rel.Y * D.X) <= HalfAcross;
	}
	const double R = Rel.Size();
	return R <= HalfAlong && (Shape != 2 || R >= InnerCm);
}

float FBSAaaZoneMark::Gap(const FVector& Point) const
{
	if (Shape == 3) { return BSAaaZone::GroundShape(*this).Gap(Point); }
	const FVector Rel(Point.X - Center.X, Point.Y - Center.Y, 0.0);
	if (Shape == 1)
	{
		const FVector D = BSVfxMath::Flat(Dir);
		const double Along = FMath::Max(FMath::Abs(FVector::DotProduct(Rel, D)) - HalfAlong, 0.0);
		const double Across = FMath::Max(FMath::Abs(Rel.X * D.Y - Rel.Y * D.X) - HalfAcross, 0.0);
		return static_cast<float>(FMath::Sqrt(Along * Along + Across * Across));
	}
	const float R = static_cast<float>(Rel.Size());
	return FMath::Max(FMath::Max(R - HalfAlong, Shape == 2 ? InnerCm - R : 0.f), 0.f);
}

float BSAaaZone::ConeGap(const FVector& Feet, const FVector& Fwd, float ReachCm, float HalfDeg, const FVector& Point)
{
	return BSVfxMath::ConeGap(Feet, Fwd, ReachCm, HalfDeg, Point);
}

float BSAaaZone::Presence(float GapCm)
{
	return FMath::Clamp((220.f - GapCm) / 120.f, 0.f, 1.f);
}

int32 BSAaaZone::PatternOf(const FLinearColor& Color)
{
	const float Max = FMath::Max(Color.R, FMath::Max(Color.G, Color.B));
	const float Min = FMath::Min(Color.R, FMath::Min(Color.G, Color.B));
	if (Max < 0.0001f || (Max - Min) / Max < 0.2f)
	{
		return 0;
	}
	// Vert dominant : acide ; bleu dominant : foudre et Faille ; rouge dominant : chaleur
	return Color.B >= Max ? 2 : Color.G >= Max ? 1 : 0;
}

bool BSAaaZone::Struck(float Progress, float LastStep)
{
	// L'image du coup manque toujours : la jauge s'arrête un pas avant 1
	return Progress + FMath::Max(LastStep * 1.6f, 0.01f) >= 1.f;
}

float BSAaaZone::Pulse(float Progress, float TimeS, bool bCalm)
{
	if (Progress <= PulseFrom || Progress >= 0.999f)
	{
		return 0.f;
	}
	const float Rise = (Progress - PulseFrom) / (1.f - PulseFrom);
	return bCalm ? 0.7f * Rise : Rise * (0.5f + 0.5f * FMath::Sin(TimeS * 2.f * PI * PulseHz));
}

FBSGroundShape BSAaaZone::GroundShape(const FBSAaaZoneMark& Mark)
{
	FBSGroundShape S;
	S.Kind = Mark.Shape == 1 ? FBSGroundShape::EKind::Rect : Mark.Shape == 3 ? FBSGroundShape::EKind::Lane : FBSGroundShape::EKind::Sector;
	S.Center = Mark.Center;
	S.Dir = Mark.Dir;
	S.Along = Mark.HalfAlong;
	S.Across = Mark.HalfAcross;
	S.InnerCm = Mark.Shape == 2 ? Mark.InnerCm : 0.f;
	S.Seed = Mark.Seed;
	return S;
}

void BSAaaZone::KeepSlabs(FBSAaaZoneMark& Mark, const FBSAaaZoneMark* Before)
{
	Mark.SideCm = Before && Before->SideCm > 0.f ? Before->SideCm : BSBrokenGround::CellCm(GroundShape(Mark).AreaM2());
	// Un contour à elle, tiré de sa place de naissance quand l'appelant n'a rien dit
	if (Mark.Seed == 0) { Mark.Seed = Before ? Before->Seed : 1 + FMath::FloorToInt(997.f * BSVfxMath::Hash(FMath::RoundToInt(static_cast<float>(Mark.Center.X)), FMath::RoundToInt(static_cast<float>(Mark.Center.Y)))); }
}

void BSAaaZone::Break(const FBSAaaZoneMark& Mark, float TimeS, const BSBrokenGround::FFloor& Floor, const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, bool bCalm)
{
	FBSGroundLook L;
	L.Color = BSVfxDanger::SeenZone(Mark.Color);
	L.Progress = Mark.Progress;
	L.SideCm = Mark.SideCm;
	L.Release = Mark.Release;
	L.Flash = Mark.Flash;
	L.TimeS = TimeS;
	L.bPersistent = Mark.bPersistent;
	// La matière se lit sur la couleur d'origine : en daltonien, l'acide montré bleu reste une flaque
	L.bBoil = Mark.bPersistent && Mark.bBoil;
	L.bLiquid = L.bBoil || (Mark.bPersistent && PatternOf(Mark.Color) == 1);
	L.bCalm = bCalm;
	L.Share = Mark.Share;
	L.Glow = Mark.Glow;
	L.Height = FMath::Lerp(0.3f, 1.f, Mark.Share);
	L.bEdgeOnly = Mark.bDormant;
	if (Mark.RimColor.A > 0.f) { L.RimColor = BSVfxDanger::SeenZone(Mark.RimColor); }
	BSBrokenGround::Build(GroundShape(Mark), L, Floor, Camera, EnergyRef, Glow);
}

void BSAaaZone::GrinderBands(const FVector& SafeCenter, float InnerEdgeCm, float MarginCm, const FLinearColor& Color, TArray<FBSAaaZoneMark>& Out)
{
	const float Mid = InnerEdgeCm + MarginCm * 0.5f;
	for (int32 I = 0; I < 4; ++I)
	{
		const float Sign = I % 2 == 0 ? 1.f : -1.f;
		const bool bAlongY = I < 2;
		FBSAaaZoneMark& M = Out.AddDefaulted_GetRef();
		M.Shape = 1;
		M.Center = SafeCenter + (bAlongY ? FVector(Mid * Sign, 0, 0) : FVector(0, Mid * Sign, 0));
		M.Dir = bAlongY ? FVector(0, 1, 0) : FVector(1, 0, 0);
		M.HalfAcross = MarginCm * 0.5f;
		// Deux bandes prennent les coins, les deux autres s'arrêtent entre elles : jamais deux couches au même endroit
		M.HalfAlong = bAlongY ? InnerEdgeCm + MarginCm : InnerEdgeCm;
		M.Color = Color;
		M.Progress = 1.f;
		M.bPersistent = true;
		M.Flash = 0.f;
		M.Seed = 41 + I;
	}
}

void BSAaaZone::GrinderDrum(float LengthCm, float RadiusCm, FBSVfxMesh& Solid)
{
	const FLinearColor Steel(0.10f, 0.10f, 0.11f), Edge(0.30f, 0.27f, 0.24f), Worn(0.17f, 0.05f, 0.03f);
	const FVector2D None(0.0, 0.0);
	constexpr int32 Sides = 12;
	const FVector X0(-LengthCm * 0.5f, 0, 0), X1(LengthCm * 0.5f, 0, 0);
	const auto Rim = [RadiusCm](float K, float Deg) { const float A = FMath::DegreesToRadians(Deg); return FVector(0, FMath::Cos(A), FMath::Sin(A)) * (RadiusCm * K); };
	for (int32 S = 0; S < Sides; ++S)
	{
		const float A0 = 360.f * static_cast<float>(S) / Sides, A1 = 360.f * static_cast<float>(S + 1) / Sides;
		const FLinearColor& C = S % 2 == 0 ? Steel : Worn;
		Solid.Quad(X0 + Rim(0.72f, A0), X1 + Rim(0.72f, A0), X1 + Rim(0.72f, A1), X0 + Rim(0.72f, A1), C, C, C, C, None, None, None, None);
	}
	// Dents en hélice : elles mordent l'une après l'autre quand le rouleau tourne
	const int32 Teeth = FMath::Clamp(FMath::RoundToInt(LengthCm / 26.f), 4, 220);
	for (int32 T = 0; T < Teeth; ++T)
	{
		const float At = -LengthCm * 0.5f + LengthCm * (static_cast<float>(T) + 0.5f) / static_cast<float>(Teeth);
		const float Deg = 137.5f * static_cast<float>(T);
		const FVector C(At, 0, 0);
		const FVector Tip = C + Rim(1.12f, Deg + 16.f);
		const FVector B0 = C + Rim(0.68f, Deg - 15.f) - FVector(13, 0, 0), B1 = C + Rim(0.68f, Deg - 15.f) + FVector(13, 0, 0);
		const FVector B2 = C + Rim(0.68f, Deg + 15.f) + FVector(13, 0, 0), B3 = C + Rim(0.68f, Deg + 15.f) - FVector(13, 0, 0);
		Solid.Tri(B0, B1, Tip, Steel, Steel, Edge, None, None, None);
		Solid.Tri(B1, B2, Tip, Steel, Steel, Edge, None, None, None);
		Solid.Tri(B2, B3, Tip, Steel, Steel, Edge, None, None, None);
		Solid.Tri(B3, B0, Tip, Steel, Steel, Edge, None, None, None);
	}
}
