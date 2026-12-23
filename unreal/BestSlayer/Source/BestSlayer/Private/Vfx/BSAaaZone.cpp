#include "Vfx/BSAaaZone.h"

namespace BSAaaZoneDetail
{
	/** Bruit lent à une dimension, lissé : allume et éteint le rideau par plaques. */
	float Drift(float X, int32 Seed)
	{
		const int32 I = FMath::FloorToInt(X);
		const float F = X - static_cast<float>(I);
		return FMath::Lerp(BSVfxMath::Hash(I, Seed), BSVfxMath::Hash(I + 1, Seed), F * F * (3.f - 2.f * F));
	}

	/** Un pan de rideau entre deux points du pourtour, parcouru sur S cm. */
	struct FVeil
	{
		const FBSAaaZoneMark& Mark;
		float TimeS;
		float HeightCm;
		float Alpha;
		FBSVfxMesh& Glow;

		float Wander(float S) const { return 2.f + 11.f * Drift(S / 90.f, Mark.Seed + 3); }

		void Side(const FVector& A, const FVector& B, float S0, float S1) const
		{
			const float N0 = Drift(S0 / 85.f + TimeS * 0.9f, Mark.Seed + 7), N1 = Drift(S1 / 85.f + TimeS * 0.9f, Mark.Seed + 7);
			// Le rideau n'existe que par grands pans : entre eux, le bord s'ouvre sur deux à quatre mètres
			const float K0 = BSVfxMath::SmoothStep(0.46f, 0.74f, N0) * BSVfxMath::SmoothStep(0.44f, 0.6f, Drift(S0 / 270.f, Mark.Seed + 41));
			const float K1 = BSVfxMath::SmoothStep(0.46f, 0.74f, N1) * BSVfxMath::SmoothStep(0.44f, 0.6f, Drift(S1 / 270.f, Mark.Seed + 41));
			if (K0 + K1 < 0.02f)
			{
				return;
			}
			const float H0 = HeightCm * FMath::Lerp(0.35f, 1.f, 0.62f * Drift(S0 / 34.f - TimeS * 2.1f, Mark.Seed + 19) + 0.38f * Drift(S0 / 11.f + TimeS * 3.4f, Mark.Seed + 29)) * (0.3f + 0.7f * K0);
			const float H1 = HeightCm * FMath::Lerp(0.35f, 1.f, 0.62f * Drift(S1 / 34.f - TimeS * 2.1f, Mark.Seed + 19) + 0.38f * Drift(S1 / 11.f + TimeS * 3.4f, Mark.Seed + 29)) * (0.3f + 0.7f * K1);
			const FVector2D Sharp(0.0, -1.0);
			const FLinearColor Foot0 = BSVfxMath::WithAlpha(Mark.Color, Alpha * K0), Foot1 = BSVfxMath::WithAlpha(Mark.Color, Alpha * K1);
			const FLinearColor Mid0 = BSVfxMath::WithAlpha(Mark.Color, Alpha * K0 * 0.3f), Mid1 = BSVfxMath::WithAlpha(Mark.Color, Alpha * K1 * 0.3f);
			const FLinearColor Top = BSVfxMath::WithAlpha(Mark.Color, 0.f);
			const FVector UpA(0, 0, H0), UpB(0, 0, H1);
			Glow.Quad(A, B, B + UpB * 0.35, A + UpA * 0.35, Foot0, Foot1, Mid1, Mid0, Sharp, Sharp, Sharp, Sharp);
			Glow.Quad(A + UpA * 0.35, B + UpB * 0.35, B + UpB, A + UpA, Mid0, Mid1, Top, Top, Sharp, Sharp, Sharp, Sharp);
		}

		/** Out : +1 bord extérieur, -1 bord intérieur d'une couronne. */
		void Arc(float RadiusCm, float Out) const
		{
			const int32 Steps = FMath::Clamp(FMath::RoundToInt(RadiusCm * 0.5f), 32, 200);
			for (int32 I = 0; I < Steps; ++I)
			{
				const float D0 = 360.f * static_cast<float>(I) / static_cast<float>(Steps), D1 = 360.f * static_cast<float>(I + 1) / static_cast<float>(Steps);
				const float Arc0 = 2.f * PI * RadiusCm * D0 / 360.f, Arc1 = 2.f * PI * RadiusCm * D1 / 360.f;
				// Le pied ondule hors de la zone seulement : jamais un cercle tracé au compas, jamais en deçà de ce qui frappe
				const float R0 = RadiusCm + Out * Wander(Arc0), R1 = RadiusCm + Out * Wander(I + 1 == Steps ? 0.f : Arc1);
				Side(Mark.Center + BSVfxMath::Yaw(Mark.Dir, D0) * R0, Mark.Center + BSVfxMath::Yaw(Mark.Dir, D1) * R1, Arc0, Arc1);
			}
		}
	};
}

bool FBSAaaZoneMark::Covers(const FVector& Point) const
{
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
	const FVector Rel(Point.X - Feet.X, Point.Y - Feet.Y, 0.0);
	const FVector D = BSVfxMath::Flat(Fwd);
	const float X = static_cast<float>(FVector::DotProduct(Rel, D));
	const float Y = static_cast<float>(FMath::Abs(Rel.X * D.Y - Rel.Y * D.X));
	const float Half = FMath::DegreesToRadians(HalfDeg);
	if (X >= static_cast<float>(Rel.Size()) * FMath::Cos(Half))
	{
		return FMath::Max(static_cast<float>(Rel.Size()) - ReachCm, 0.f);
	}
	// Hors de l'ouverture : le plus près est sur le bord droit du cône
	const float Along = FMath::Clamp(X * FMath::Cos(Half) + Y * FMath::Sin(Half), 0.f, ReachCm);
	const float Dx = X - Along * FMath::Cos(Half), Dy = Y - Along * FMath::Sin(Half);
	return FMath::Sqrt(Dx * Dx + Dy * Dy);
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

void BSAaaZone::Curtain(const FBSAaaZoneMark& Mark, float TimeS, FBSVfxMesh& Glow, bool bCalm)
{
	const float Live = Mark.Progress >= 0.999f ? 1.f : 0.f;
	const float Out = 1.f - BSVfxMath::SmoothStep(0.35f, 1.f, Mark.Release);
	const float Flash = Mark.Release > 0.f ? Mark.Flash * FMath::Exp(-Mark.Release * 9.f) : 0.f;
	const float Alpha = (0.05f + 0.07f * Mark.Progress + 0.05f * Live + (Mark.bPersistent ? 0.f : 0.14f * Pulse(Mark.Progress, TimeS, bCalm))) * (1.f + Flash) * Out;
	if (Alpha < 0.002f)
	{
		return;
	}
	const BSAaaZoneDetail::FVeil Veil{Mark, TimeS, 95.f * FMath::Lerp(0.35f, 1.f, Mark.Progress) * (1.f - 0.6f * Mark.Release), Alpha, Glow};
	if (Mark.Shape != 1)
	{
		Veil.Arc(Mark.HalfAlong, 1.f);
		if (Mark.Shape == 2 && Mark.InnerCm > 40.f)
		{
			Veil.Arc(Mark.InnerCm, -1.f);
		}
		return;
	}
	const FVector D = BSVfxMath::Flat(Mark.Dir);
	const FVector N(-D.Y, D.X, 0.0);
	for (int32 S = -1; S <= 1; S += 2)
	{
		const FVector Aside = N * static_cast<float>(S);
		const FVector Edge = Mark.Center + Aside * Mark.HalfAcross - D * Mark.HalfAlong;
		const int32 Steps = FMath::Clamp(FMath::RoundToInt(Mark.HalfAlong * 2.f / 45.f), 2, 90);
		const float Len = Mark.HalfAlong * 2.f / static_cast<float>(Steps);
		for (int32 I = 0; I < Steps; ++I)
		{
			const float S0 = Len * static_cast<float>(I), S1 = Len * static_cast<float>(I + 1), Shift = S > 0 ? 5000.f : 0.f;
			Veil.Side(Edge + D * S0 + Aside * Veil.Wander(S0 + Shift), Edge + D * S1 + Aside * Veil.Wander(S1 + Shift), S0 + Shift, S1 + Shift);
		}
	}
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
