#include "Vfx/BSAaaZone.h"

#include "Vfx/BSVfxDanger.h"

bool FBSAaaZoneMark::Covers(const FVector& Point) const
{
	if (Shape >= 3) { return Gap(Point) <= 0.f; }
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
	if (Shape >= 3) { return BSAaaZone::GroundShape(*this).Gap(Point); }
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
	if (Mark.Shape == 4) { S.HalfDeg = Mark.HalfDeg; }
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
	// Acier noirci, rouille éteinte, arêtes polies par ce qu'elles broient : aucune couleur vive, le rouge reste au danger
	const FLinearColor Steel(0.052f, 0.053f, 0.056f), Rust(0.085f, 0.050f, 0.034f), Bare(0.27f, 0.26f, 0.245f);
	const auto Hash = [](int32 A, int32 B) { return BSVfxMath::Hash(A, B); };
	const auto Blend = [](const FLinearColor& A, const FLinearColor& B, float K, float Light) { return FLinearColor((A.R + (B.R - A.R) * K) * Light, (A.G + (B.G - A.G) * K) * Light, (A.B + (B.B - A.B) * K) * Light, 1.f); };
	const auto Rim = [RadiusCm](float K, float Deg) { const float A = FMath::DegreesToRadians(Deg); return FVector(0, FMath::Cos(A), FMath::Sin(A)) * (RadiusCm * K); };
	// Texture en mètres ; V sous -2 : M_VfxSolid y pose le grain et le relief de la matière
	const auto Uv = [RadiusCm](double AlongCm, float K, float Deg) { return FVector2D(AlongCm * 0.01, -4.0 - 0.01 * RadiusCm * K * FMath::DegreesToRadians(Deg)); };
	constexpr int32 Sides = 14;
	// Tambours boulonnés bout à bout, de diamètres inégaux, une frette épaisse à chaque joint
	const int32 Drums = FMath::Clamp(FMath::RoundToInt(LengthCm / 95.f), 1, 48);
	const float Step = LengthCm / static_cast<float>(Drums);
	const auto Ring = [&](double X0, double X1, float K0, float K1, float TurnDeg, int32 Id, float Rusty)
	{
		for (int32 S = 0; S < Sides; ++S)
		{
			const float A0 = TurnDeg + 360.f * static_cast<float>(S) / Sides, A1 = TurnDeg + 360.f * static_cast<float>(S + 1) / Sides;
			const FLinearColor C = Blend(Steel, Rust, FMath::Clamp(Rusty + 0.6f * (Hash(Id, S + 40) - 0.5f), 0.f, 1.f), 0.75f + 0.5f * Hash(Id, S + 70));
			Solid.Quad(FVector(X0, 0, 0) + Rim(K0, A0), FVector(X1, 0, 0) + Rim(K1, A0), FVector(X1, 0, 0) + Rim(K1, A1), FVector(X0, 0, 0) + Rim(K0, A1), C, C, C, C,
				Uv(X0, K0, A0), Uv(X1, K1, A0), Uv(X1, K1, A1), Uv(X0, K0, A1));
		}
	};
	for (int32 D = 0; D < Drums; ++D)
	{
		const double X0 = -LengthCm * 0.5 + Step * D, X1 = X0 + Step;
		const float K = FMath::Lerp(0.66f, 0.76f, Hash(D, 1)), Turn = 360.f * Hash(D, 2);
		Ring(X0 + 7.0, X1 - 7.0, K, K, Turn, D * 3, Hash(D, 3));
		// Frette : deux chanfreins et un plat, plus claire là où elle frotte
		Ring(X1 - 9.0, X1 - 5.0, K, 0.85f, Turn, D * 3 + 1, 0.2f);
		Ring(X1 - 5.0, X1 + 5.0, 0.85f, 0.85f, Turn, D * 3 + 2, 0.1f);
		Ring(X1 + 5.0, X1 + 9.0, 0.85f, 0.64f, Turn, D * 3 + 2, 0.2f);
	}
	// Dents larges au bout usé, en hélice : elles mordent l'une après l'autre quand le rouleau tourne
	const int32 Teeth = FMath::Clamp(FMath::RoundToInt(LengthCm / 24.f), 4, 220);
	for (int32 T = 0; T < Teeth; ++T)
	{
		const float Worn = Hash(T, 11);
		const double At = -LengthCm * 0.5 + LengthCm * (T + 0.5) / Teeth;
		const float Deg = 137.5f * static_cast<float>(T) + 14.f * (Hash(T, 12) - 0.5f);
		const float Wide = FMath::Lerp(12.f, 19.f, Hash(T, 13)), Top = FMath::Lerp(1.12f, 0.98f, Worn * Worn);
		const float Crown = Wide * FMath::Lerp(0.3f, 0.62f, Worn);
		// Base en quatre coins, sommet plat plus petit, couché dans le sens du mors
		const float BaseA[4] = {-15.f, -15.f, 14.f, 14.f}, TopA[4] = {4.f, 4.f, 13.f, 13.f};
		const float Way[4] = {-1.f, 1.f, 1.f, -1.f};
		FVector B[4], P[4];
		for (int32 I = 0; I < 4; ++I)
		{
			B[I] = FVector(At + Way[I] * Wide, 0, 0) + Rim(0.62f, Deg + BaseA[I]);
			P[I] = FVector(At + Way[I] * Crown, 0, 0) + Rim(Top * (I < 2 ? 1.f : 0.96f), Deg + TopA[I]);
		}
		const FLinearColor Low = Blend(Steel, Rust, Hash(T, 14), 0.8f), High = Blend(Steel, Bare, 0.35f + 0.45f * Hash(T, 15), 1.f);
		for (int32 I = 0; I < 4; ++I)
		{
			const int32 J = (I + 1) % 4;
			const double U = 0.31 * T + 0.2 * I;
			Solid.Quad(B[I], P[I], P[J], B[J], Low, High, High, Low, FVector2D(U, -4.0), FVector2D(U + 0.04, -4.4), FVector2D(U + 0.2, -4.4), FVector2D(U + 0.26, -4.0));
		}
		const FLinearColor Shine = Blend(High, Bare, 0.5f, 1.f);
		Solid.Quad(P[0], P[1], P[2], P[3], Shine, Shine, Shine, Shine, FVector2D(0.31 * T, -5.0), FVector2D(0.31 * T + 0.2, -5.0), FVector2D(0.31 * T + 0.2, -5.15), FVector2D(0.31 * T, -5.15));
	}
}
