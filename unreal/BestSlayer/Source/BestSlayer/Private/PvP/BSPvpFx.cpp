#include "PvP/BSPvpFx.h"

#include "PvP/BSDebordementLayout.h"
#include "PvP/BSPvpFanalModel.h"

namespace BSPvpFxImpl
{
	using BSVfxMath::Hash;
	using BSVfxMath::Mix;
	using BSVfxMath::SmoothStep;
	using BSVfxMath::WithAlpha;
	using BSVfxMath::Wrap;

	const FVector2D Crisp(0.0, -1.0);
	const FLinearColor Iron(0.115f, 0.118f, 0.125f);
	const FLinearColor DarkIron(0.052f, 0.054f, 0.06f);
	const FLinearColor Bone(0.34f, 0.29f, 0.2f);
	const FLinearColor Violet(0.33f, 0.075f, 1.f);

	void Flat3(FBSVfxMesh& M, const FVector& A, const FVector& B, const FVector& C, const FLinearColor& Col) { M.Tri(A, B, C, Col, Col, Col, Crisp, Crisp, Crisp); }
	void Flat4(FBSVfxMesh& M, const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FLinearColor& Col)
	{
		M.Quad(A, B, C, D, Col, Col, Col, Col, Crisp, Crisp, Crisp, Crisp);
	}
	FLinearColor Shade(const FLinearColor& C, float K) { return FLinearColor(C.R * K, C.G * K, C.B * K, C.A); }

	/** Axes de l'écran vus de Eye. */
	void Screen(const FVector& Eye, const FVector& At, FVector& R, FVector& U)
	{
		const FVector D = (At - Eye).GetSafeNormal();
		R = FVector::CrossProduct(FVector(0, 0, 1), D).GetSafeNormal();
		if (R.IsNearlyZero()) { R = FVector(0, 1, 0); }
		U = FVector::CrossProduct(D, R);
	}

	/**
	 * Flamme faite de langues : chacune monte en s'effilant et se couche avec Lean. Le centre porte Core, le bord Edge,
	 * les pointes Tip ; le bruit du matériau les déchire.
	 */
	void Tongues(FBSVfxMesh& Glow, const FVector& Eye, const FVector& Foot, float W, float H, const FLinearColor& Core, const FLinearColor& Edge,
		const FLinearColor& Tip, float Alpha, float Time, const FVector& Lean, int32 Count, int32 Seed)
	{
		FVector R, U;
		Screen(Eye, Foot, R, U);
		for (int32 I = 0; I < Count; ++I)
		{
			const float Side = Count > 1 ? 2.f * I / (Count - 1) - 1.f : 0.f;
			const float Beat = 0.5f + 0.5f * FMath::Sin(Time * (5.1f + 1.7f * Hash(I, Seed)) + 6.28f * Hash(I, Seed + 1));
			const float Tall = H * (1.f - 0.42f * FMath::Abs(Side)) * (0.8f + 0.2f * Beat);
			TArray<FVector> Points;
			TArray<float> Widths;
			for (int32 K = 0; K <= 7; ++K)
			{
				const float V = K / 7.f;
				const float Sway = FMath::Sin(Time * 4.3f + V * 4.2f + I * 1.9f) * W * 0.16f * V;
				const float Pinch = Side * W * 0.42f * (1.f - V * V * 0.75f) + Sway;
				Points.Add(Foot + R * Pinch + FVector(0, 0, Tall * V) + Lean * (V * V));
				// goutte : étroite au pied, pleine au quart, en pointe
				Widths.Add(W * 0.34f * (1.f - 0.35f * FMath::Abs(Side)) * FMath::Pow(FMath::Max(V, 0.02f), 0.32f) * (1.f - V * 0.94f) * 1.9f);
			}
			const FLinearColor Low = Mix(Core, Edge, FMath::Abs(Side) * 0.8f);
			BSPvpShapes::Ribbon(Glow, Eye, Points, Widths, WithAlpha(Low, Alpha), WithAlpha(Tip, Alpha * 0.12f), Hash(I, Seed + 2));
		}
	}

	/** Anneaux d'une chaîne de A à B, avec du mou. */
	void Chain(FBSVfxMesh& Solid, const FVector& A, const FVector& B, int32 Links, float Sag, float Thick)
	{
		FVector Prev = A;
		for (int32 I = 1; I <= Links; ++I)
		{
			const float V = static_cast<float>(I) / Links;
			FVector P = A + (B - A) * V;
			P.Z = FMath::Max(P.Z - Sag * 4.f * V * (1.f - V), FMath::Min(A.Z, B.Z));
			const FVector D = P - Prev;
			FVector U, W;
			BSVfxMath::Basis(D.GetSafeNormal(), U, W);
			// maillons alternés, à plat puis de chant
			const FVector Broad = (I % 2 == 0 ? U : W) * (Thick * 1.5), Thin = (I % 2 == 0 ? W : U) * (Thick * 0.55);
			const FVector Q0 = Prev - D * 0.12, Q1 = P + D * 0.12;
			for (const double S : {-1.0, 1.0})
			{
				const FVector O = Broad * S;
				Flat4(Solid, Q0 + O + Thin, Q1 + O + Thin, Q1 + O * 0.35 + Thin, Q0 + O * 0.35 + Thin, Iron);
				Flat4(Solid, Q0 + O - Thin, Q1 + O - Thin, Q1 + O * 0.35 - Thin, Q0 + O * 0.35 - Thin, Iron);
				Flat4(Solid, Q0 + O + Thin, Q1 + O + Thin, Q1 + O - Thin, Q0 + O - Thin, DarkIron);
			}
			Prev = P;
		}
	}
}

FBSPvpFrame FBSPvpFrame::Upright(const FVector& InAt, float YawDeg)
{
	FBSPvpFrame F;
	F.At = InAt;
	F.X = BSVfxMath::Yaw(FVector(1, 0, 0), YawDeg);
	F.Y = BSVfxMath::Yaw(FVector(0, 1, 0), YawDeg);
	return F;
}

FBSPvpFrame FBSPvpFrame::Moved(double Fx, double Fy, double Fz) const
{
	FBSPvpFrame F = *this;
	F.At = P(Fx, Fy, Fz);
	return F;
}

FBSPvpFrame FBSPvpFrame::Turned(int32 Axis, float Deg) const
{
	FBSPvpFrame F = *this;
	const float C = FMath::Cos(FMath::DegreesToRadians(Deg)), S = FMath::Sin(FMath::DegreesToRadians(Deg));
	const FVector& A = Axis == 0 ? Y : (Axis == 1 ? Z : X);
	const FVector& B = Axis == 0 ? Z : (Axis == 1 ? X : Y);
	const FVector A2 = A * C + B * S, B2 = B * C - A * S;
	(Axis == 0 ? F.Y : (Axis == 1 ? F.Z : F.X)) = A2;
	(Axis == 0 ? F.Z : (Axis == 1 ? F.X : F.Y)) = B2;
	return F;
}

void BSPvpShapes::Box(FBSVfxMesh& M, const FBSPvpFrame& F, const FVector& C, const FVector& H, const FLinearColor& Col)
{
	FVector P[8];
	for (int32 I = 0; I < 8; ++I)
	{
		P[I] = F.P(C.X + ((I & 1) != 0 ? H.X : -H.X), C.Y + ((I & 2) != 0 ? H.Y : -H.Y), C.Z + ((I & 4) != 0 ? H.Z : -H.Z));
	}
	constexpr int32 Faces[6][4] = {{0, 1, 3, 2}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5}};
	for (const auto& Q : Faces) { BSPvpFxImpl::Flat4(M, P[Q[0]], P[Q[1]], P[Q[2]], P[Q[3]], Col); }
}

void BSPvpShapes::Tube(FBSVfxMesh& M, const FVector& A, const FVector& B, float Ra, float Rb, int32 Sides, const FLinearColor& Col)
{
	FVector U, V;
	BSVfxMath::Basis((B - A).GetSafeNormal(), U, V);
	const int32 N = FMath::Max(Sides, 3);
	for (int32 I = 0; I < N; ++I)
	{
		const float T0 = 2.f * PI * I / N, T1 = 2.f * PI * (I + 1) / N;
		const FVector D0 = U * FMath::Cos(T0) + V * FMath::Sin(T0), D1 = U * FMath::Cos(T1) + V * FMath::Sin(T1);
		BSPvpFxImpl::Flat4(M, A + D0 * Ra, A + D1 * Ra, B + D1 * Rb, B + D0 * Rb, Col);
		if (Ra > 0.f) { BSPvpFxImpl::Flat3(M, A, A + D1 * Ra, A + D0 * Ra, Col); }
		if (Rb > 0.f) { BSPvpFxImpl::Flat3(M, B, B + D0 * Rb, B + D1 * Rb, Col); }
	}
}

void BSPvpShapes::Soft(FBSVfxMesh& Glow, const FVector& Eye, const FVector& At, float Radius, const FLinearColor& Col, float Alpha, float Stretch)
{
	if (Alpha <= 0.001f || Radius <= 0.f) { return; }
	FVector R, U;
	BSPvpFxImpl::Screen(Eye, At, R, U);
	// six couronnes en cloche (1 − r²)³ : ni arête au centre, ni disque visible au bord
	constexpr int32 Rings = 6;
	const auto Level = [](int32 K) { const float R2 = static_cast<float>(K * K) / (Rings * Rings); return (1.f - R2) * (1.f - R2) * (1.f - R2); };
	constexpr int32 N = 14;
	for (int32 K = 0; K < Rings; ++K)
	{
		const double R0 = Radius * K / Rings, R1 = Radius * (K + 1) / Rings;
		const FLinearColor In = BSVfxMath::WithAlpha(Col, Alpha * Level(K)), Out = BSVfxMath::WithAlpha(Col, Alpha * Level(K + 1));
		for (int32 I = 0; I < N; ++I)
		{
			const float T0 = 2.f * PI * I / N, T1 = 2.f * PI * (I + 1) / N;
			const FVector D0 = R * FMath::Cos(T0) + U * (FMath::Sin(T0) * Stretch), D1 = R * FMath::Cos(T1) + U * (FMath::Sin(T1) * Stretch);
			const FVector2D& C = BSPvpFxImpl::Crisp;
			if (K == 0) { Glow.Tri(At, At + D0 * R1, At + D1 * R1, In, Out, Out, C, C, C); }
			else
			{
				Glow.Quad(At + D0 * R0, At + D0 * R1, At + D1 * R1, At + D1 * R0,
					In, Out, Out, In, C, C, C, C);
			}
		}
	}
}

void BSPvpShapes::Ribbon(FBSVfxMesh& Glow, const FVector& Eye, const TArray<FVector>& Points, const TArray<float>& Widths,
	const FLinearColor& From, const FLinearColor& To, float Seed)
{
	const int32 N = FMath::Min(Points.Num(), Widths.Num());
	const float Base = 10.f * FMath::FloorToInt(Seed * 97.f);
	FVector PrevSide(0, 0, 0);
	for (int32 I = 0; I < N; ++I)
	{
		const FVector Along = Points[FMath::Min(I + 1, N - 1)] - Points[FMath::Max(I - 1, 0)];
		const FVector Side = FVector::CrossProduct(Along, Points[I] - Eye).GetSafeNormal();
		if (I > 0)
		{
			const float V0 = static_cast<float>(I - 1) / (N - 1), V1 = static_cast<float>(I) / (N - 1);
			const FLinearColor C0 = BSVfxMath::WithAlpha(BSVfxMath::Mix(From, To, V0), From.A + (To.A - From.A) * V0);
			const FLinearColor C1 = BSVfxMath::WithAlpha(BSVfxMath::Mix(From, To, V1), From.A + (To.A - From.A) * V1);
			Glow.Quad(Points[I - 1] - PrevSide * Widths[I - 1], Points[I - 1] + PrevSide * Widths[I - 1], Points[I] + Side * Widths[I], Points[I] - Side * Widths[I],
				C0, C0, C1, C1, FVector2D(-1.0, Base + V0), FVector2D(1.0, Base + V0), FVector2D(1.0, Base + V1), FVector2D(-1.0, Base + V1));
		}
		PrevSide = Side;
	}
}

void BSPvpShapes::Puff(FBSVfxMesh& Dust, const FVector& Eye, const FVector& At, float Radius, const FLinearColor& Col, float Alpha, int32 Seed)
{
	if (Alpha <= 0.002f || Radius <= 0.f) { return; }
	FVector R, U;
	BSPvpFxImpl::Screen(Eye, At, R, U);
	const FLinearColor C = BSVfxMath::WithAlpha(Col, Alpha);
	const double Base = 10.0 * (1 + Seed % 90);
	Dust.Quad(At - R * Radius - U * Radius, At + R * Radius - U * Radius, At + R * Radius + U * Radius, At - R * Radius + U * Radius, C, C, C, C,
		FVector2D(0.0, Base), FVector2D(1.0, Base), FVector2D(1.0, Base + 1.0), FVector2D(0.0, Base + 1.0));
}

void BSPvpFx::Fanal(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FVector& Eye, const FBSPvpFrame& F, const FBSFanalPose& Pose, const FBSFanalLookConfig& Cfg,
	const TArray<FBSPvpVein>& Veins, float Time)
{
	using namespace BSPvpFxImpl;
	const FVector S = Cfg.LookScale;
	// 1. Flamme de veille : cœur clair, langues, halo. Couchée par un coup.
	if (Pose.FlameScale > 0.02f)
	{
		const FLinearColor Core = BSVfxMath::HexToLinear(Cfg.FlameCore, FLinearColor(1.f, 0.9f, 0.7f));
		const FLinearColor Edge = BSVfxMath::HexToLinear(Cfg.FlameEdge, FLinearColor(0.9f, 0.7f, 0.5f));
		const FLinearColor Tip = BSVfxMath::HexToLinear(TEXT("#737A8C"), Edge);
		const FVector Foot = F.P(0, 0, (Pose.FlameY + 0.05f) * 100.f * S.Z);
		const float K = Pose.FlameScale;
		const FVector Lean = F.Y * (60.0 * Pose.FlameBend) - F.X * (40.0 * Pose.FlameBend);
		const float Low = FMath::Clamp(Pose.FlameLight / FMath::Max(Cfg.FlameLightFull, 0.01f), 0.25f, 1.f);
		Tongues(Glow, Eye, Foot, 74.f * K, 260.f * K, Core, Edge, Tip, 0.2f * Low, Time, Lean, 5, 11);
		Tongues(Glow, Eye, Foot, 38.f * K, 165.f * K, FLinearColor(1.f, 0.96f, 0.88f), Core, Edge, 0.62f * Low, Time * 1.3f, Lean * 0.6, 3, 29);
		BSPvpShapes::Soft(Glow, Eye, Foot + FVector(0, 0, 62.0 * K), 42.f * K, Core, 0.55f * Low, 1.6f);
		BSPvpShapes::Soft(Glow, Eye, Foot + FVector(0, 0, 70.0 * K), 260.f * K, Edge, 0.085f * Low);
		// escarbilles lentes
		for (int32 I = 0; I < 10; ++I)
		{
			const float Age = Wrap(Time * (0.35f + 0.2f * Hash(I, 3)) + Hash(I, 5), 1.f);
			const float Turn = 6.28f * Hash(I, 7) + Time * 0.9f;
			const FVector P = Foot + FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0) * (18.0 + 45.0 * Age) + FVector(0, 0, 90.0 * K + 230.0 * Age);
			BSPvpShapes::Soft(Glow, Eye, P, 3.2f + 2.f * Hash(I, 9), Edge, 0.8f * Low * SmoothStep(0.f, 0.15f, Age) * (1.f - Age));
		}
	}
	const float Alive = 1.f - Pose.Collapse;
	// 2. Vitraux : la flamme les allume tant qu'elle est dans la lanterne
	const float Inside = FMath::Clamp((Pose.FlameY - Cfg.LanternFloorM + 0.6f) / 0.9f, 0.f, 1.f) * Alive * (Pose.FlameScale > 0.02f ? 1.f : 0.f);
	if (Inside > 0.01f)
	{
		const int32 Torn = FMath::RoundToInt(Pose.Wear * 16.f);
		for (int32 I = 0; I < 16; ++I)
		{
			// même ordre de chute que Godot : un vitrail sur trois
			if (Wrap(static_cast<float>(I) * 11.f, 16.f) < static_cast<float>(Torn)) { continue; }
			const bool bHigh = I >= 8;
			const float Turn = PI * 0.25f * (1 - I % 8);
			const FVector Out = F.X * FMath::Cos(Turn) + F.Y * FMath::Sin(Turn), Side = F.Y * FMath::Cos(Turn) - F.X * FMath::Sin(Turn);
			const FVector Top = F.At + Out * (163.0 * S.X) + F.Z * ((bHigh ? 937.0 : 827.0) * S.Z);
			const double W = (bHigh ? 66.0 : 54.0) * S.X, H = (bHigh ? 110.0 : 86.0) * S.Z;
			const FLinearColor Warm = BSVfxMath::HexToLinear(Cfg.FlameLightColor, FLinearColor(1.f, 0.8f, 0.55f));
			const FLinearColor Hot = WithAlpha(Warm, 0.055f * Inside), Low = WithAlpha(Mix(Warm, FLinearColor(0.9f, 0.45f, 0.2f), 0.5f), 0.022f * Inside);
			Glow.Quad(Top - Side * W, Top + Side * W, Top + Side * W - F.Z * H, Top - Side * W - F.Z * H, Low, Low, Hot, Hot, Crisp, Crisp, Crisp, Crisp);
		}
	}
	// 3. Faille : veines qui montent dans la pierre, collées au profil de la tour
	const float RiftCm = Pose.RiftY * 100.f;
	const float Energy = FMath::Clamp(Pose.RiftEnergy / 4.f, 0.f, 1.2f);
	if (Energy > 0.01f)
	{
		const float Break = Pose.Collapse > 0.05f ? 470.f * static_cast<float>(S.Z) : 1.0e6f;
		for (const FBSPvpVein& V : Veins)
		{
			const float Z = static_cast<float>(V.A.Z / S.Z);
			if (Z > RiftCm || (V.bShaft && V.A.Z > Break)) { continue; }
			const FVector A = F.P(V.A.X, V.A.Y, V.A.Z), B = F.P(V.B.X, V.B.Y, V.B.Z);
			const FVector N = F.X * V.Normal.X + F.Y * V.Normal.Y + F.Z * V.Normal.Z;
			// dos à la caméra : rien à dessiner
			if (FVector::DotProduct(N, Eye - A) <= 0.0) { continue; }
			// le front est plus vif que la pierre déjà prise, une onde lente remonte
			const float Front = SmoothStep(RiftCm - 110.f, RiftCm - 20.f, Z) * (1.f - SmoothStep(RiftCm - 20.f, RiftCm, Z));
			const float Beat = 0.72f + 0.28f * FMath::Sin(Time * 2.1f - Z * 0.013f);
			const float Level = Energy * Beat * (0.55f + 0.7f * Front) * (1.f - 0.4f * Pose.Collapse);
			const FVector Across = FVector::CrossProduct((B - A).GetSafeNormal(), N) * V.Width;
			const FVector Along = (B - A).GetSafeNormal() * (V.Width * 0.5);
			const FLinearColor Hot = WithAlpha(Mix(Violet, FLinearColor(0.8f, 0.6f, 1.f), 0.25f + 0.45f * Front), FMath::Min(0.5f * Level, 1.f));
			const FLinearColor Halo = WithAlpha(Violet, 0.055f * Level), None = WithAlpha(Violet, 0.f);
			Glow.Quad(A - Along - Across, A - Along, B + Along, B + Along - Across, None, Hot, Hot, None, Crisp, Crisp, Crisp, Crisp);
			Glow.Quad(A - Along, A - Along + Across, B + Along + Across, B + Along, Hot, None, None, Hot, Crisp, Crisp, Crisp, Crisp);
			Glow.Quad(A - Across * 6.0, A, B, B - Across * 6.0, None, Halo, Halo, None, Crisp, Crisp, Crisp, Crisp);
			Glow.Quad(A, A + Across * 6.0, B + Across * 6.0, B, Halo, None, None, Halo, Crisp, Crisp, Crisp, Crisp);
		}
		// panache au débordement, à hauteur du front
		if (Pose.bOverflowing)
		{
			for (int32 I = 0; I < 12; ++I)
			{
				const float Age = Wrap(Time * 0.55f + Hash(I, 61), 1.f);
				const float Turn = 6.28f * Hash(I, 63) + Age * 1.4f;
				const FVector P = F.At + (F.X * FMath::Cos(Turn) + F.Y * FMath::Sin(Turn)) * ((130.0 + 90.0 * Age) * S.X) + F.Z * (RiftCm * S.Z - 40.0 + 260.0 * Age);
				BSPvpShapes::Soft(Glow, Eye, P, 50.f + 90.f * Age, Violet, 0.05f * SmoothStep(0.f, 0.2f, Age) * (1.f - Age), 1.5f);
			}
		}
	}
	// 4. Tablettes de runes des trois contreforts : une par quart de la course
	constexpr float Levels[4] = {125.f, 235.f, 345.f, 420.f};
	constexpr float Buttress[3] = {0.f, -120.f, 120.f};
	for (int32 L = 0; L < FMath::Min(Pose.GaugeLit, 4); ++L)
	{
		for (const float Deg : Buttress)
		{
			const FBSPvpFrame G = F.Turned(2, Deg);
			const FVector C = G.P(412.0 * S.X, 0, Levels[L] * S.Z);
			const float Beat = 0.85f + 0.15f * FMath::Sin(Time * 2.6f + L);
			BSPvpShapes::Soft(Glow, Eye, C, 34.f, Violet, 0.06f * Beat * (0.35f + 0.65f * Alive));
			for (int32 Q = 0; Q < 3; ++Q)
			{
				const double Dx = (Q - 1) * 7.5;
				const FLinearColor Hot = WithAlpha(FLinearColor(0.8f, 0.55f, 1.f), 0.85f * Beat);
				Flat4(Glow, C + G.Y * (Dx - 1.6) - G.Z * 9.0, C + G.Y * (Dx + 1.6) - G.Z * 9.0, C + G.Y * (Dx + 1.6 + (Q - 1) * 3.0) + G.Z * 9.0,
					C + G.Y * (Dx - 1.6 + (Q - 1) * 3.0) + G.Z * 9.0, Hot);
			}
		}
	}
	// 5. Fumée grise des foyers ; tour tombée : les trois et une colonne
	const int32 Smoke = Pose.Collapse > 0.f ? 3 : Pose.SmokeLevel;
	constexpr double Spots[3][3] = {{-40, 120, 860}, {90, -90, 620}, {-130, 40, 360}};
	const FLinearColor Thick = BSVfxMath::HexToLinear(TEXT("#5A5856"), Iron), Thin = BSVfxMath::HexToLinear(TEXT("#9A968F"), Iron);
	for (int32 K = 0; K < Smoke; ++K)
	{
		for (int32 I = 0; I < 9; ++I)
		{
			const float Age = Wrap(Time * 0.2f + (I + Hash(I, 71 + K)) / 9.f, 1.f);
			const FVector P = F.P(Spots[K][0], Spots[K][1], Spots[K][2] * S.Z * (1.f - 0.35f * Pose.Collapse))
				+ FVector(-70.0 * Age * Age + 30.0 * (Hash(I, 73) - 0.5), 200.0 * Age * Age + 30.0 * (Hash(I, 75) - 0.5), 420.0 * Age);
			BSPvpShapes::Puff(Dust, Eye, P, 40.f + 150.f * Age, Mix(Thick, Thin, Age), 0.42f * SmoothStep(0.f, 0.12f, Age) * (1.f - Age), I * 3 + K);
		}
	}
}

void BSPvpFx::Banner(FBSVfxMesh& Solid, const FBSPvpFrame& F, const FBSPvpBannerLook& L, float Time)
{
	using namespace BSPvpFxImpl;
	const float W = L.WidthCm, H = W * L.Aspect;
	BSPvpShapes::Tube(Solid, F.P(0, -(W * 0.5 + 12), 0), F.P(0, W * 0.5 + 12, 0), 3.5f, 3.5f, 8, Iron);
	const float Phase = W * 0.073f + (L.bAlly ? 1.7f : 0.f) + static_cast<float>(F.At.Y) * 0.004f;
	// surface du drap : plis verticaux, battement qui grandit vers le bas, queue d'aronde
	const auto On = [&](float U, float V, float Lift)
	{
		const float Sway = FMath::Sin(Time * 1.3f + Phase + V * 2.2f) * 0.08f * W * V * V;
		const float Pleat = FMath::Sin(U * 13.f + 0.6f * FMath::Sin(Time * 0.9f + Phase)) * 0.045f * W * (0.35f + 0.65f * V);
		return F.P(6.0 + Sway + Pleat + Lift, (U - 0.5) * W * (1.0 - 0.05 * V), -3.0 - V * H);
	};
	constexpr int32 Nu = 12, Nv = 14;
	for (int32 I = 0; I < Nu; ++I)
	{
		for (int32 J = 0; J < Nv; ++J)
		{
			const float U0 = static_cast<float>(I) / Nu, U1 = static_cast<float>(I + 1) / Nu;
			// bas en V renversé : les deux pointes descendent, le milieu remonte
			const auto Fall = [&](float U, int32 Row) { return static_cast<float>(Row) / Nv * (0.86f + 0.28f * FMath::Abs(U - 0.5f)); };
			const float Fold = 0.86f + 0.14f * FMath::Sin((U0 + U1) * 6.5f + 1.2f);
			const bool bHem = I == 0 || I == Nu - 1;
			const FLinearColor C = Shade(bHem ? Mix(L.Cloth, L.Charge, 0.13f) : L.Cloth, Fold * (1.05f - 0.3f * J / Nv));
			Flat4(Solid, On(U0, Fall(U0, J), 0.f), On(U1, Fall(U1, J), 0.f), On(U1, Fall(U1, J + 1), 0.f), On(U0, Fall(U0, J + 1), 0.f), C);
		}
	}
	// broderie : la forme d'équipe suit le drap ; liseré sombre dessous
	const TArray<FVector2D> Shape = BSPvpEmblem::ShapePoints(L.bAlly);
	const float Size = L.ChargeSize;
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		const float K = Pass == 0 ? Size * 1.16f : Size;
		const FLinearColor C = Pass == 0 ? Shade(L.Cloth, 0.35f) : L.Charge;
		const auto At = [&](double X, double Y) { return On(static_cast<float>(0.5 + X * K), static_cast<float>(0.42 - Y * K / L.Aspect), Pass == 0 ? 1.2f : 2.2f); };
		for (int32 I = 0; I < Shape.Num(); ++I)
		{
			const FVector2D& A = Shape[I];
			const FVector2D& B = Shape[(I + 1) % Shape.Num()];
			// éventail subdivisé pour épouser les plis
			constexpr int32 Cut = 5;
			for (int32 Q = 0; Q < Cut; ++Q)
			{
				const double R0 = static_cast<double>(Q) / Cut, R1 = static_cast<double>(Q + 1) / Cut;
				const FVector2D M((A.X + B.X) * 0.5, (A.Y + B.Y) * 0.5);
				Flat4(Solid, At(A.X * R0, A.Y * R0), At(A.X * R1, A.Y * R1), At(M.X * R1, M.Y * R1), At(M.X * R0, M.Y * R0), C);
				Flat4(Solid, At(M.X * R0, M.Y * R0), At(M.X * R1, M.Y * R1), At(B.X * R1, B.Y * R1), At(B.X * R0, B.Y * R0), C);
			}
		}
	}
	for (const float U : {0.04f, 0.96f})
	{
		const FVector P = On(U, 1.f, 0.f);
		BSPvpShapes::Tube(Solid, P, P - F.Z * (W * 0.14), 0.03f * W, 0.06f * W, 6, Iron);
	}
}

void BSPvpFx::Curtain(FBSVfxMesh& Glow, const FBSPvpFrame& F, float WidthCm, float HeightCm, const FLinearColor& Col, float Alpha, float Time)
{
	using namespace BSPvpFxImpl;
	if (Alpha <= 0.002f) { return; }
	// voiles qui se croisent lentement : une brume tendue dans le passage, pas un mur plein
	constexpr int32 Veils = 7;
	for (int32 I = 0; I < Veils; ++I)
	{
		const float Mid = ((I + 0.5f) / Veils - 0.5f) * WidthCm + FMath::Sin(Time * 0.5f + I * 2.4f) * WidthCm * 0.06f;
		const float Half = WidthCm / Veils * 0.95f;
		const double Depth = 10.0 * FMath::Sin(Time * 0.7f + I * 1.3f);
		const double Top = HeightCm * (0.78 + 0.22 * Hash(I, 83));
		const double Seed = 10.0 * (I + 1);
		const FLinearColor Low = WithAlpha(Col, 0.28f * Alpha), Up = WithAlpha(Col, 0.f);
		const FVector A = F.P(Depth, FMath::Max(Mid - Half, -WidthCm * 0.5f), 4), B = F.P(Depth, FMath::Min(Mid + Half, WidthCm * 0.5f), 4);
		const double V = Time * 0.03;
		const double V0 = V - FMath::FloorToInt(static_cast<float>(V));
		Glow.Quad(A, B, B + F.Z * Top, A + F.Z * Top, Low, Low, Up, Up, FVector2D(-0.8, Seed + V0), FVector2D(0.8, Seed + V0),
			FVector2D(0.8, Seed + V0 + 1.0), FVector2D(-0.8, Seed + V0 + 1.0));
	}
}

void BSPvpFx::Brazier(FBSVfxMesh& Glow, const FVector& Eye, const FVector& At, const FLinearColor& Col, float Time, int32 Seed)
{
	using namespace BSPvpFxImpl;
	const FLinearColor Hot = Mix(Col, FLinearColor(1.f, 0.85f, 0.55f), 0.55f), Tip = Shade(Col, 0.45f);
	Tongues(Glow, Eye, At, 46.f, 105.f, Hot, Col, Tip, 0.42f, Time + Seed * 1.7f, FVector(0, 0, 0), 4, 90 + Seed);
	BSPvpShapes::Soft(Glow, Eye, At + FVector(0, 0, 30), 120.f, Col, 0.075f);
}

FVector BSPvpFx::GiftSpark(const FBSPvpFrame& Feet, const FBSPvpGiftLook& L)
{
	const double K = L.Scale;
	return Feet.P(18.0 * K, 28.0 * K, (62.0 + 5.0 + 30.0 * L.Fuse) * K + (5.0 + 3.0 * FMath::Sin(L.Time * 2.2f)));
}

void BSPvpFx::Gift(FBSVfxMesh& Solid, FBSVfxMesh& Glow, const FVector& Eye, const FBSPvpFrame& Feet, const FBSPvpGiftLook& L)
{
	using namespace BSPvpFxImpl;
	const double K = L.Scale;
	const FBSPvpFrame F = Feet.Moved(0, 0, 5.0 + 3.0 * FMath::Sin(L.Time * 2.2f));
	const FLinearColor Team = Burnt(L.Ribbon), Band = Shade(Team, 0.36f);
	const auto B = [&](double Cx, double Cy, double Cz, double Hx, double Hy, double Hz, const FLinearColor& C) { BSPvpShapes::Box(Solid, F, FVector(Cx, Cy, Cz) * K, FVector(Hx, Hy, Hz) * K, C); };
	// coffre : corps de fer noirci, montants, bandes et rivets
	B(0, 0, 25, 32, 44, 24, DarkIron);
	for (const double Sx : {-1.0, 1.0})
	{
		for (const double Sy : {-1.0, 1.0})
		{
			B(Sx * 31, Sy * 43, 25, 4, 4, 26, Iron);
			for (const double Z : {8.0, 25.0, 42.0}) { B(Sx * 35, Sy * 43, Z, 1.2, 1.6, 1.6, Shade(Iron, 1.5f)); }
		}
	}
	for (const double Z : {5.0, 45.0}) { B(0, 0, Z, 33.5, 45.5, 2.5, Iron); }
	// couvercle bombé
	for (int32 I = 0; I < 6; ++I)
	{
		const float T0 = PI * I / 6.f, T1 = PI * (I + 1) / 6.f;
		const FVector P0(-FMath::Cos(T0) * 35.5, 0, 50.0 + FMath::Sin(T0) * 13.0), P1(-FMath::Cos(T1) * 35.5, 0, 50.0 + FMath::Sin(T1) * 13.0);
		const auto Q = [&](const FVector& P, double Y) { return F.P(P.X * K, Y * K, P.Z * K); };
		Flat4(Solid, Q(P0, -47), Q(P0, 47), Q(P1, 47), Q(P1, -47), Shade(DarkIron, 1.35f));
		// ruban par-dessus le couvercle, dans la couleur de l'envoyeur
		const FVector R0(P0.X * 1.03, 0, P0.Z + 1.2), R1(P1.X * 1.03, 0, P1.Z + 1.2);
		Flat4(Solid, Q(R0, -7), Q(R0, 7), Q(R1, 7), Q(R1, -7), Band);
		for (const double Y : {-47.0, 47.0}) { Flat3(Solid, Q(P0, Y), Q(P1, Y), Q(FVector(0, 0, 50), Y), DarkIron); }
	}
	B(0, 0, 25, 33.2, 7, 25, Band);
	B(0, 0, 25, 7, 45.2, 25, Band);
	// nœud : deux coques, deux pans
	for (const double S : {-1.0, 1.0})
	{
		const FBSPvpFrame N = F.Moved(-6.0 * K, 0, 65.0 * K).Turned(0, static_cast<float>(S * 24.0));
		BSPvpShapes::Box(Solid, N, FVector(0, S * 13, 2) * K, FVector(6.5, 10.5, 1.4) * K, Shade(Band, 1.15f));
		BSPvpShapes::Box(Solid, N, FVector(0, S * 13, 8) * K, FVector(6.5, 10.5, 1.4) * K, Shade(Band, 1.3f));
		BSPvpShapes::Box(Solid, N, FVector(0, S * 23, 5) * K, FVector(6.5, 1.4, 4.4) * K, Shade(Band, 0.8f));
	}
	B(-6, 0, 68, 7, 4.5, 5, Band);
	// crâne d'os posé devant, tourné vers la moitié visée
	{
		const FBSPvpFrame S = F.Moved(22.0 * K, 0, 60.0 * K).Turned(1, 12.f);
		const auto Sk = [&](double Cx, double Cy, double Cz, double Hx, double Hy, double Hz, const FLinearColor& C) { BSPvpShapes::Box(Solid, S, FVector(Cx, Cy, Cz) * K, FVector(Hx, Hy, Hz) * K, C); };
		BSPvpShapes::Tube(Solid, S.P(-1 * K, 0, 9 * K), S.P(-1 * K, 0, 19 * K), 11.5f * L.Scale, 9.f * L.Scale, 9, Bone);
		BSPvpShapes::Tube(Solid, S.P(-1 * K, 0, 19 * K), S.P(-2 * K, 0, 24 * K), 9.f * L.Scale, 4.f * L.Scale, 9, Shade(Bone, 1.1f));
		Sk(3, 0, 7, 7, 8.2, 3.6, Bone);
		Sk(4, 0, 1.6, 5.6, 6.2, 2.6, Shade(Bone, 0.85f));
		for (const double Y : {-4.6, 4.6}) { Sk(9.6, Y, 13, 1.6, 2.9, 3.2, FLinearColor(0.008f, 0.007f, 0.008f)); }
		Sk(10.2, 0, 8, 0.8, 1.2, 2.0, FLinearColor(0.01f, 0.008f, 0.008f));
		for (int32 I = 0; I < 5; ++I) { Sk(10.4, (I - 2) * 2.4, 3.4, 0.5, 0.25, 1.5, FLinearColor(0.02f, 0.017f, 0.013f)); }
	}
	// mèche qui se consume, étincelle de braise (seul point chaud, il bat de plus en plus vite)
	const FVector Tip = GiftSpark(Feet, L), Foot = F.P(18.0 * K, 28.0 * K, 58.0 * K);
	const FVector Bend = Foot + (Tip - Foot) * 0.55 + F.Y * (5.0 * K);
	BSPvpShapes::Tube(Solid, Foot, Bend, 1.7f * L.Scale, 1.5f * L.Scale, 6, FLinearColor(0.16f, 0.12f, 0.08f));
	BSPvpShapes::Tube(Solid, Bend, Tip, 1.5f * L.Scale, 1.2f * L.Scale, 6, FLinearColor(0.16f, 0.12f, 0.08f));
	const float Rate = 2.f + 9.f * (1.f - L.Fuse);
	const float Beat = 0.5f + 0.5f * FMath::Sin(L.Time * Rate * 2.f * PI);
	const FLinearColor Ember(1.f, 0.3f, 0.04f);
	BSPvpShapes::Soft(Glow, Eye, Tip, (9.f + 5.f * Beat) * L.Scale, FLinearColor(1.f, 0.75f, 0.35f), 0.95f);
	BSPvpShapes::Soft(Glow, Eye, Tip, (44.f + 18.f * Beat) * L.Scale, Ember, 0.05f + 0.06f * Beat);
	for (int32 I = 0; I < 7; ++I)
	{
		const float Age = Wrap(L.Time * 1.9f + Hash(I, 97), 1.f), Turn = 6.28f * Hash(I, 99);
		const FVector V = FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0) * (30.0 * Age * K) + FVector(0, 0, (38.0 * Age - 60.0 * Age * Age) * K);
		BSPvpShapes::Soft(Glow, Eye, Tip + V, 2.6f * L.Scale, Ember, 0.9f * (1.f - Age));
	}
	// le liseré du ruban luit : l'équipe se lit de loin
	for (const double S : {-1.0, 1.0})
	{
		Flat4(Glow, F.P(33.6 * K, S * 7.4 * K, 0), F.P(33.6 * K, S * 6.2 * K, 0), F.P(33.6 * K, S * 6.2 * K, 50 * K), F.P(33.6 * K, S * 7.4 * K, 50 * K), WithAlpha(Team, 0.16f));
		Flat4(Glow, F.P(-33.6 * K, S * 7.4 * K, 0), F.P(-33.6 * K, S * 6.2 * K, 0), F.P(-33.6 * K, S * 6.2 * K, 50 * K), F.P(-33.6 * K, S * 7.4 * K, 50 * K), WithAlpha(Team, 0.16f));
	}
}

void BSPvpFx::Yoke(FBSVfxMesh& Solid, FBSVfxMesh& Glow, const FVector& Eye, const FBSPvpFrame& Feet, const FBSPvpYokeLook& L)
{
	using namespace BSPvpFxImpl;
	if (L.Fade <= 0.01f) { return; }
	const double Drop = 60.0 * (1.0 - L.Fade);
	const FBSPvpFrame F = Feet.Moved(-6, 0, 146.0 + Drop);
	const float Pulse = 0.75f + 0.25f * FMath::Sin(L.Time * 3.4f);
	// barre en trois segments, colliers et pointes ; la rainure luit dans la couleur de l'équipe qui maudit
	BSPvpShapes::Box(Solid, F, FVector(0, 0, 0), FVector(6.5, 24, 6.5), Iron);
	for (const double S : {-1.0, 1.0})
	{
		const FBSPvpFrame A = F.Moved(0, S * 22.0, 0).Turned(0, static_cast<float>(-S * 13.0));
		BSPvpShapes::Box(Solid, A, FVector(0, S * 13, 0), FVector(5.5, 14, 5.5), Iron);
		BSPvpShapes::Box(Solid, A, FVector(0, S * 2, 0), FVector(8, 2.4, 8), DarkIron);
		BSPvpShapes::Box(Solid, A, FVector(0, S * 26, 0), FVector(8, 3, 8), DarkIron);
		BSPvpShapes::Tube(Solid, A.P(0, S * 28, 0), A.P(0, S * 38, 3), 5.f, 0.f, 6, Iron);
		const FLinearColor Hot = WithAlpha(L.Glow, 0.8f * Pulse * L.Fade);
		for (const double X : {-5.9, 5.9}) { Flat4(Glow, A.P(X, S * 5, -1.1), A.P(X, S * 23, -1.1), A.P(X, S * 23, 1.1), A.P(X, S * 5, 1.1), Hot); }
		BSPvpShapes::Soft(Glow, Eye, A.P(0, S * 14, 0), 40.f, L.Glow, 0.035f * Pulse * L.Fade);
		// contrepoids pendu qui balance
		const float Swing = 0.12f * FMath::Sin(L.Time * 2.4f + static_cast<float>(S));
		const FVector Hook = A.P(0, S * 25, -8), Low = Hook + F.X * (30.0 * Swing) + F.Y * (S * 3.0) - F.Z * 26.0;
		Chain(Solid, Hook, Low, 3, 0.f, 2.f);
		FBSPvpFrame W = F;
		W.At = Low - F.Z * 9.0;
		BSPvpShapes::Tube(Solid, W.P(0, 0, 9), W.P(0, 0, 4), 4.f, 8.5f, 8, Iron);
		BSPvpShapes::Tube(Solid, W.P(0, 0, 4), W.P(0, 0, -9), 8.5f, 9.5f, 8, DarkIron);
		// lingot traîné au bout de sa chaîne
		const FVector Hip = Feet.P(-14, S * 18.0, 95);
		const FVector& Ingot = L.Ingots[S < 0.0 ? 0 : 1];
		const FVector Pull = BSVfxMath::Flat(Hip - Ingot, Feet.X);
		FBSPvpFrame G;
		G.At = Ingot + FVector(0, 0, 9.5);
		G.X = Pull;
		G.Y = FVector::CrossProduct(FVector(0, 0, 1), Pull);
		Chain(Solid, Hip, G.P(27, 0, 3), 9, 16.f, 2.6f);
		constexpr double Lx = 25.0, Ly = 13.0, Hz = 9.5;
		// lingot trapézoïdal, marqué
		const FVector C[8] = {G.P(-Lx, -Ly, -Hz), G.P(Lx, -Ly, -Hz), G.P(Lx, Ly, -Hz), G.P(-Lx, Ly, -Hz), G.P(-Lx * 0.86, -Ly * 0.7, Hz), G.P(Lx * 0.86, -Ly * 0.7, Hz),
			G.P(Lx * 0.86, Ly * 0.7, Hz), G.P(-Lx * 0.86, Ly * 0.7, Hz)};
		Flat4(Solid, C[4], C[5], C[6], C[7], Shade(Iron, 1.25f));
		for (int32 I = 0; I < 4; ++I) { Flat4(Solid, C[I], C[(I + 1) % 4], C[4 + (I + 1) % 4], C[4 + I], I % 2 == 0 ? Iron : DarkIron); }
		Flat4(Glow, G.P(-12, -2, Hz + 0.4), G.P(12, -2, Hz + 0.4), G.P(12, 2, Hz + 0.4), G.P(-12, 2, Hz + 0.4), WithAlpha(L.Glow, 0.5f * Pulse * L.Fade));
	}
}

void BSPvpFx::Fog(FBSVfxMesh& Dust, const FVector& Eye, const FVector& Center, float Level, float Time)
{
	using namespace BSPvpFxImpl;
	if (Level <= 0.01f) { return; }
	const FLinearColor Col = BSVfxMath::HexToLinear(TEXT("#6F7C8C"), FLinearColor(0.16f, 0.2f, 0.26f));
	constexpr float Half = 1700.f;
	// deux nappes ancrées au monde : elles dérivent, elles ne suivent pas la caméra
	for (int32 Layer = 0; Layer < 2; ++Layer)
	{
		const int32 Count = Layer == 0 ? 80 : 46;
		const float Life = Layer == 0 ? 8.f : 9.f, Height = Layer == 0 ? 90.f : 290.f, Size = Layer == 0 ? 350.f : 450.f;
		for (int32 I = 0; I < Count; ++I)
		{
			const int32 S = I + Layer * 200;
			const float Clock = Time / Life + Hash(S, 101);
			const float Age = Wrap(Clock, 1.f);
			const int32 Turn = FMath::FloorToInt(Clock);
			const float Drift = (25.f + 55.f * Hash(S, 103)) * Life * Age;
			// place dans une tuile de 2 × Half qui se répète : la nappe existe partout, seule la tuile voisine se dessine
			const float Px = Hash(S + Turn * 13, 107) * 2.f * Half - 0.35f * Drift, Py = Hash(S + Turn * 13, 109) * 2.f * Half + Drift;
			const FVector P(Center.X - Half + Wrap(Px - static_cast<float>(Center.X) + Half, 2.f * Half), Center.Y - Half + Wrap(Py - static_cast<float>(Center.Y) + Half, 2.f * Half),
				Center.Z + Height * (0.6f + 0.8f * Hash(S, 113)));
			const float Near = SmoothStep(200.f, 650.f, static_cast<float>((P - Eye).Size()));
			const float Rim = 1.f - SmoothStep(Half * 0.72f, Half, static_cast<float>(FVector(P.X - Center.X, P.Y - Center.Y, 0).Size()));
			const float In = SmoothStep(0.f, 0.25f, Age) * (1.f - SmoothStep(0.75f, 1.f, Age));
			BSPvpShapes::Puff(Dust, Eye, P, Size, Col, 0.34f * (Layer == 0 ? 1.f : 0.7f) * Level * Near * Rim * In, S);
		}
	}
}

FLinearColor BSPvpFx::Burnt(const FLinearColor& C)
{
	return C.R > C.B ? FLinearColor(C.R * 0.9f, C.G * 0.5f, C.B * 0.3f, C.A) : C;
}

void BSPvpFx::Embers(FBSVfxMesh& Glow, const FVector& Eye, const FVector& Foot, float Time)
{
	using namespace BSPvpFxImpl;
	const FLinearColor Hot = BSVfxMath::HexToLinear(TEXT("#D8622A"), FLinearColor(0.7f, 0.12f, 0.02f));
	for (int32 I = 0; I < 46; ++I)
	{
		const float Age = Wrap(Time * (0.16f + 0.1f * Hash(I, 201)) + Hash(I, 203), 1.f);
		const float A = 6.28f * Hash(I, 205);
		const double R = 60.0 + 330.0 * Hash(I, 207) + 160.0 * Age;
		const double Sway = 40.0 * FMath::Sin(Time * (0.8f + Hash(I, 209)) + I);
		const double From = 420.0 + 330.0 * Hash(I, 211);
		// Un court élan vers le haut, puis la chute
		const double Z = From + 150.0 * Age - (From + 130.0) * Age * Age;
		const FVector P = Foot + FVector(FMath::Cos(A) * R + Sway, FMath::Sin(A) * R - Sway * 0.6, FMath::Max(Z, 6.0));
		const float Flicker = 0.65f + 0.35f * FMath::Sin(Time * 9.f + I * 1.7f);
		BSPvpShapes::Soft(Glow, Eye, P, 4.5f + 4.f * Hash(I, 213), Hot, 0.6f * Flicker * SmoothStep(0.f, 0.08f, Age) * (1.f - Age));
	}
}

float BSPvpFx::RiftLight(float T, float DelayS, float FadeS)
{
	const float K = FMath::Clamp(T / FMath::Max(DelayS, 0.01f), 0.f, 1.f);
	return (0.6f + 4.4f * K * K) * (1.f - FMath::Clamp((T - DelayS) / FMath::Max(FadeS, 0.01f), 0.f, 1.f));
}

void BSPvpFx::Rift(FBSVfxMesh& Solid, FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FVector& Eye, const FVector& Feet, const FLinearColor& TeamCol, bool bAlly, float T, float DelayS, float FadeS)
{
	using namespace BSPvpFxImpl;
	const float K = FMath::Clamp(T / FMath::Max(DelayS, 0.01f), 0.f, 1.f);
	const float Out = 1.f - FMath::Clamp((T - DelayS) / FMath::Max(FadeS, 0.01f), 0.f, 1.f);
	if (Out <= 0.f) { return; }
	const float R = (35.f + 115.f * K * K) * (0.35f + 0.65f * Out);
	// Le matériau additif multiplie par 8 : au-dessus d'un huitième, l'ambre vire au jaune clair, l'or d'un butin
	const FLinearColor Sender = Burnt(TeamCol);
	const FLinearColor Core = Shade(Sender, 0.125f);
	const FLinearColor Seam = Shade(Sender, 0.09f);
	const float Tall = (180.f + 520.f * K * K) * (0.4f + 0.6f * Out);
	FVector Side, Up;
	Screen(Eye, Feet + FVector(0, 0, 160), Side, Up);
	// Colonne de nuit : elle prend la lumière au lieu d'en donner, rien n'y brûle (l'orange plein dit « feu »)
	const FLinearColor Night = BSVfxMath::HexToLinear(TEXT("#121016"), DarkIron);
	for (int32 I = 0; I < 14; ++I)
	{
		const float V = (I + 0.5f) / 14.f;
		const float A = 6.28f * Hash(I, 121) + T * (0.5f + 0.4f * Hash(I, 123));
		const FVector P = Feet + Side * (FMath::Cos(A) * R * 0.18) + FVector(0, 0, 20.0 + Tall * V);
		BSPvpShapes::Puff(Dust, Eye, P, R * (0.72f - 0.3f * V) + 18.f, Night, (0.25f + 0.65f * K) * (1.f - 0.75f * V) * Out, I + 40);
	}
	// Deux arêtes nettes à la couleur de l'équipe : le bord de la déchirure, pas son contenu
	for (int32 I = 0; I < 2; ++I)
	{
		const double Hand = I == 0 ? -1.0 : 1.0;
		FVector Prev = Feet + Side * (Hand * R * 0.8) + FVector(0, 0, 4);
		for (int32 S = 1; S <= 10; ++S)
		{
			const float V = S / 10.f;
			const FVector At = Feet + Side * (Hand * R * (0.8 - 0.42 * V + 0.07 * FMath::Sin(V * 9.f + T * 2.2f + I * 2.f))) + FVector(0, 0, 4.0 + Tall * V);
			const double Thick = 2.6 * (1.0 - 0.8 * V);
			const FLinearColor Edge = WithAlpha(Seam, (0.3f + 0.45f * K) * (1.f - V) * Out);
			Flat4(Glow, Prev - Side * Thick, Prev + Side * Thick, At + Side * (Thick * 0.85), At - Side * (Thick * 0.85), Edge);
			Prev = At;
		}
	}
	// Le signe de l'équipe qui l'envoie, au-dessus des têtes : losange adverse, écusson allié
	const float Size = 46.f * SmoothStep(0.05f, 0.35f, K) * (0.5f + 0.5f * Out);
	const FVector Mark = Feet + FVector(0, 0, 300.0 + 6.0 * FMath::Sin(T * 2.f));
	TArray<FVector2D> Sign;
	if (!bAlly) { Sign = {FVector2D(0, 1.25), FVector2D(0.85, 0), FVector2D(0, -1.25), FVector2D(-0.85, 0)}; }
	else { Sign = {FVector2D(-0.85, 1), FVector2D(0.85, 1), FVector2D(0.85, -0.1), FVector2D(0, -1.2), FVector2D(-0.85, -0.1)}; }
	const FVector Near = (Eye - Mark).GetSafeNormal() * (R * 0.8);
	const auto Spot = [&](const FVector2D& P, double Grow) { return Mark + Near + Side * (P.X * Size * Grow) + Up * (P.Y * Size * Grow); };
	for (int32 I = 0; I < Sign.Num(); ++I)
	{
		const FVector2D& A = Sign[I];
		const FVector2D& B = Sign[(I + 1) % Sign.Num()];
		Flat4(Glow, Spot(A, 1.0), Spot(B, 1.0), Spot(B, 0.76), Spot(A, 0.76), WithAlpha(Core, 0.9f * K * Out));
		Flat3(Glow, Spot(A, 0.42), Spot(B, 0.42), Mark + Near, WithAlpha(Core, 0.7f * K * Out));
	}
	// dalles soulevées en couronne : le sol casse, ce n'est pas la lumière d'un butin
	for (int32 I = 0; I < 11; ++I)
	{
		const float A = 6.28f * (I + 0.6f * Hash(I, 141)) / 11.f;
		const FVector Dir(FMath::Cos(A), FMath::Sin(A), 0);
		const float High = (30.f + 75.f * Hash(I, 143)) * K * Out;
		if (High < 2.f) { continue; }
		const FVector Foot = Feet + Dir * (R * (0.75 + 0.35 * Hash(I, 145))) - FVector(0, 0, 8);
		BSPvpShapes::Tube(Solid, Foot, Foot + Dir * (High * 0.45) + FVector(0, 0, High), 13.f + 12.f * Hash(I, 147), 3.f, 5, Shade(DarkIron, 0.8f + 0.7f * Hash(I, 149)));
	}
	// poussière au pied
	for (int32 I = 0; I < 9; ++I)
	{
		const float Age = Wrap(T * (0.7f + 0.5f * Hash(I, 131)) + Hash(I, 133), 1.f), A = 6.28f * Hash(I, 135) + Age * 2.f;
		const FVector D = Feet + FVector(FMath::Cos(A), FMath::Sin(A), 0) * (R * (0.8 + 0.9 * Age)) + FVector(0, 0, 25.0 + 60.0 * Age);
		BSPvpShapes::Puff(Dust, Eye, D, 45.f + 75.f * Age, BSVfxMath::HexToLinear(TEXT("#6E6258"), Iron), 0.4f * (0.3f + 0.7f * K) * (1.f - Age) * SmoothStep(0.f, 0.2f, Age) * Out, I);
	}
}
