#include "Vfx/BSAaaTear.h"

namespace BSAaaTear
{
	namespace
	{
		constexpr float FullTurn = 6.2831853f;
		const FVector Up(0, 0, 1);
		const FVector2D Crisp(0.0, -1.0);
		const FVector2D Solid(0.5, 10.5);
		/** Cassures de l'éclair, et points entre deux cassures. */
		constexpr int32 Knots = 9;
		constexpr int32 PerKnot = 3;
		constexpr int32 Nodes = Knots * PerKnot;

		FVector2D Torn(float Across, float Along, int32 Seed) { return FVector2D(Across, FMath::Clamp(Along, 0.f, 0.999f) + 10.f * static_cast<float>(1 + Seed % 8)); }

		/** Valeur qui saute d'un palier à l'autre, Rate fois par seconde, sans à-coup. */
		float Jag(int32 I, float Beat)
		{
			const float B = Beat + 7.f * BSVfxMath::Hash(I, 21);
			const int32 Step = FMath::FloorToInt(B);
			return FMath::Lerp(BSVfxMath::Hash(I, 30 + Step % 61), BSVfxMath::Hash(I, 30 + (Step + 1) % 61), BSVfxMath::SmoothStep(0.f, 1.f, B - static_cast<float>(Step)));
		}

		struct FShape
		{
			FVector Foot, Side, Out;
			float Low = 0.f, High = 0.f;
			/** Hauteurs, milieu et les deux lèvres de chaque nœud (cm, dans le plan de la déchirure). */
			float Z[Nodes + 1], Mid[Nodes + 1], Lip[2][Nodes + 1];
			/** Part visible du trait : il descend du ciel, et se rétracte en son milieu. */
			float From = 0.f, To = 1.f;

			FVector At(float X, float Zz, float D = 0.f) const { return Foot + Side * static_cast<double>(X) + Up * static_cast<double>(Zz) + Out * static_cast<double>(D); }
			/** Point entre les lèvres : S de −1 à 1, T de 0 (pied) à 1 (pointe). */
			FVector Between(float S, float T, float D = 0.f) const
			{
				const float K = FMath::Clamp(T, 0.f, 0.9999f) * static_cast<float>(Nodes);
				const int32 I = FMath::FloorToInt(K);
				const float F = K - static_cast<float>(I);
				const float L = FMath::Lerp(Lip[0][I], Lip[0][I + 1], F), R = FMath::Lerp(Lip[1][I], Lip[1][I + 1], F);
				return At(FMath::Lerp(L, R, 0.5f + 0.5f * S), FMath::Lerp(Z[I], Z[I + 1], F), D);
			}
			/** Point du fond : il suit la fente sans épouser ses dents, et reste entre les lèvres. */
			FVector Inside(float X, float T, float D) const
			{
				const float K = FMath::Clamp(T, 0.f, 0.9999f) * static_cast<float>(Nodes);
				const int32 I = FMath::FloorToInt(K);
				const float F = K - static_cast<float>(I);
				const float L = FMath::Lerp(Lip[0][I], Lip[0][I + 1], F), R = FMath::Lerp(Lip[1][I], Lip[1][I + 1], F);
				const float Pad = 0.08f * (R - L);
				return At(FMath::Clamp(X * Deep, L + Pad, R - Pad), FMath::Lerp(Z[I], Z[I + 1], F), D);
			}
			/** Demi-largeur du fond (cm). */
			float Deep = 0.f;
			bool Seen(int32 I) const
			{
				const float T = (static_cast<float>(I) + 0.5f) / static_cast<float>(Nodes);
				return T >= From && T <= To;
			}
		};
	}

	float CrackAt(const FBSVfxSheet& Cfg, float AgeS)
	{
		const float K = FMath::Clamp(AgeS / FMath::Max(Cfg.N(TEXT("crack_s"), 0.22f), 0.02f), 0.f, 1.f);
		return K * K;
	}

	float OpenAt(const FBSVfxSheet& Cfg, float OpenS)
	{
		if (OpenS < 0.f) { return 0.f; }
		const float X = OpenS / FMath::Max(Cfg.N(TEXT("open_s"), 0.35f), 0.05f);
		const float Snap = 1.f - FMath::Exp(-2.6f * X) * FMath::Cos(4.6f * X);
		return FMath::Max(Snap, 0.f) * (1.f - Cfg.N(TEXT("breath"), 0.07f) * (0.5f - 0.5f * FMath::Cos(OpenS * 2.2f)));
	}

	float Surge(const FBSVfxSheet& Cfg, float SurgeS)
	{
		if (SurgeS < 0.f) { return 0.f; }
		const float K = FMath::Clamp(1.f - SurgeS / FMath::Max(Cfg.N(TEXT("surge_s"), 0.45f), 0.05f), 0.f, 1.f);
		return K * K;
	}

	float HeightCm(const FBSVfxSheet& Cfg, float SizeK) { return (Cfg.N(TEXT("lift_m"), 0.12f) + Cfg.N(TEXT("height_m"), 4.7f)) * 100.f * SizeK; }

	float Near(const FBSVfxSheet& Cfg, float DistCm)
	{
		return FMath::Clamp((DistCm - Cfg.N(TEXT("near_hide_m"), 2.2f) * 100.f) / FMath::Max((Cfg.N(TEXT("near_full_m"), 6.f) - Cfg.N(TEXT("near_hide_m"), 2.2f)) * 100.f, 1.f), 0.f, 1.f);
	}

	float ShaderTime(float TimeS, bool bCalm) { return FMath::Fmod(FMath::Max(TimeS, 0.f) * (bCalm ? 0.35f : 1.f), 900.f); }

	FPane Pane(const FBSVfxSheet& Cfg, const FTear& Tear, float DistCm)
	{
		FPane Out;
		const float Fade = FMath::Clamp(Tear.Fade, 0.f, 1.f);
		Out.LiftM = Cfg.N(TEXT("lift_m"), 0.12f);
		Out.HighM = Cfg.N(TEXT("height_m"), 4.7f);
		Out.HalfM = Cfg.N(TEXT("half_width_m"), 1.15f) * Cfg.N(TEXT("pane_wide"), 1.1f);
		Out.TimeS = ShaderTime(Tear.TimeS, Tear.bCalm);
		// Elle se referme en deux temps : les lèvres se rejoignent, puis le trait se rétracte vers son milieu
		Out.Open = FMath::Max(Tear.Open, 0.f) * BSVfxMath::SmoothStep(0.35f, 1.f, Fade);
		Out.From = FMath::Max(1.f - Tear.Crack, 0.5f - 1.5f * Fade);
		Out.To = FMath::Min(1.f, 0.5f + 1.5f * Fade);
		if (!Tear.bCalm)
		{
			const float Clap = Tear.OpenS >= 0.f ? FMath::Exp(-7.f * Tear.OpenS) : 0.f;
			// Avant l'ouverture, la fêlure bat comme le repère du HUD (1,5 fois par seconde)
			const float Omen = (1.f - FMath::Clamp(Tear.Open, 0.f, 1.f)) * (0.35f + 0.35f * FMath::Sin(FullTurn * 1.5f * Tear.TimeS));
			Out.Rush = FMath::Max(FMath::Max(Surge(Cfg, Tear.SurgeS), Clap), Omen) * Fade;
		}
		else { Out.Rush = 0.3f * Surge(Cfg, Tear.SurgeS) * Fade; }
		Out.Force = Tear.Crack <= 0.001f || Fade <= 0.001f ? 0.f : Near(Cfg, DistCm);
		return Out;
	}

	void Arc(FBSVfxMesh& Glow, const FVector& A, const FVector& B, const FVector& Camera, float SwayCm, float WidthCm, int32 Seed,
		const FLinearColor& Core, const FLinearColor& Sheath, bool bFork)
	{
		constexpr int32 Steps = 7;
		const FVector Way = B - A;
		const FVector Across = FVector::CrossProduct(Way, (A + B) * 0.5 - Camera).GetSafeNormal();
		const FVector Depth = FVector::CrossProduct(Way, Across).GetSafeNormal();
		FVector P[Steps + 1];
		for (int32 I = 0; I <= Steps; ++I)
		{
			const float T = static_cast<float>(I) / static_cast<float>(Steps);
			// Cassures alternées, nulles aux deux bouts : un éclair, pas une vague
			const float Kink = (I == 0 || I == Steps) ? 0.f : (I % 2 == 0 ? 1.f : -1.f) * FMath::Lerp(0.15f, 1.f, BSVfxMath::Hash(Seed + I, 51));
			const float Along = (I == 0 || I == Steps) ? 0.f : 0.45f * (BSVfxMath::Hash(Seed + I, 52) - 0.5f) / static_cast<float>(Steps);
			P[I] = A + Way * static_cast<double>(T + Along) + Across * static_cast<double>(Kink * SwayCm) + Depth * static_cast<double>(SwayCm * (BSVfxMath::Hash(Seed + I, 53) - 0.5f));
		}
		const auto Strand = [&](const FVector& Pa, const FVector& Pb, float Ka, float Kb)
		{
			const FVector Edge = FVector::CrossProduct(Pb - Pa, Pa - Camera).GetSafeNormal();
			const auto Lit = [](const FLinearColor& C, float K) { return BSVfxMath::WithAlpha(C, C.A * K); };
			const FVector Ca = Edge * static_cast<double>(WidthCm * (0.35f + 0.65f * Ka)), Cb = Edge * static_cast<double>(WidthCm * (0.35f + 0.65f * Kb));
			Glow.Quad(Pa - Ca, Pa + Ca, Pb + Cb, Pb - Cb, Lit(Core, Ka), Lit(Core, Ka), Lit(Core, Kb), Lit(Core, Kb), Crisp, Crisp, Crisp, Crisp);
			const FLinearColor None = BSVfxMath::WithAlpha(Sheath, 0.f);
			for (const double S : {-6.0, 6.0})
			{
				Glow.Quad(Pa, Pa + Ca * S, Pb + Cb * S, Pb, Lit(Sheath, Ka), None, None, Lit(Sheath, Kb), Crisp, Crisp, Crisp, Crisp);
			}
		};
		for (int32 I = 0; I < Steps; ++I)
		{
			Strand(P[I], P[I + 1], 1.f - 0.75f * static_cast<float>(I) / static_cast<float>(Steps), 1.f - 0.75f * static_cast<float>(I + 1) / static_cast<float>(Steps));
		}
		if (bFork)
		{
			const int32 At = 2 + FMath::FloorToInt(BSVfxMath::Hash(Seed, 54) * 3.f);
			const double Reach = Way.Size() * static_cast<double>(FMath::Lerp(0.2f, 0.42f, BSVfxMath::Hash(Seed, 55)));
			const FVector Lean = (Way.GetSafeNormal() * 0.8 + Across * (BSVfxMath::Hash(Seed, 56) < 0.5f ? -0.75 : 0.75)).GetSafeNormal();
			const FVector Elbow = P[At] + Lean * (Reach * 0.5) - Across * static_cast<double>(SwayCm * 0.5f);
			Strand(P[At], Elbow, 0.5f, 0.32f);
			Strand(Elbow, P[At] + Lean * Reach, 0.32f, 0.05f);
		}
	}

	void Draw(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FBSVfxSheet& Cfg, const FTear& Tear, const FVector& Camera)
	{
		const float Dist = static_cast<float>(FVector2D(Camera.X - Tear.Foot.X, Camera.Y - Tear.Foot.Y).Size());
		const float Clear = Near(Cfg, Dist);
		const float Fade = FMath::Clamp(Tear.Fade, 0.f, 1.f);
		if (Clear <= 0.001f || Fade <= 0.001f || Tear.Crack <= 0.001f)
		{
			return;
		}
		const float K = Tear.SizeK, T = Tear.TimeS;
		const float Rush = Surge(Cfg, Tear.SurgeS);
		// Il se referme en deux temps : les lèvres se rejoignent, puis le trait se rétracte
		const float Shut = BSVfxMath::SmoothStep(0.35f, 1.f, Fade);
		const float Open = Tear.Open * Shut * (1.f + Cfg.N(TEXT("surge_wide"), 0.2f) * Rush);
		const float Ajar = FMath::Clamp(Open, 0.f, 1.f);
		const float Beat = Tear.bCalm ? 1.5f : 9.f;
		const auto Lum = [&Tear, Clear](const FLinearColor& C, float Energy) { return BSVfxMath::WithAlpha(C, FMath::Clamp(Energy * Clear / FMath::Max(Tear.EnergyRef, 0.1f), 0.f, 1.f)); };
		const FLinearColor Body = Tear.Color;
		const FLinearColor Hot = BSVfxMath::Mix(Body, FLinearColor(1.f, 1.f, 1.f), Cfg.N(TEXT("core_white"), 0.34f));
		const FLinearColor Deep(Body.R * 0.4f, Body.G * 0.25f, Body.B * 0.45f);
		const FLinearColor Ink(0.004f + 0.012f * Body.R, 0.002f, 0.003f + 0.012f * Body.B);

		FShape S;
		S.Foot = Tear.Foot;
		S.Out = Tear.Toward;
		S.Side = FVector::CrossProduct(Up, Tear.Toward).GetSafeNormal();
		S.Low = Cfg.N(TEXT("lift_m"), 0.12f) * 100.f * K;
		S.High = HeightCm(Cfg, K);
		S.From = FMath::Max(1.f - Tear.Crack, 0.5f - 1.5f * Fade);
		S.To = FMath::Min(1.f, 0.5f + 1.5f * Fade);
		const float Sway = Cfg.N(TEXT("zigzag_m"), 0.3f) * 100.f * K;
		const float Wide = Cfg.N(TEXT("half_width_m"), 1.15f) * 100.f * K;
		S.Deep = Wide * FMath::Max(Open, 0.05f);
		// Avant l'ouverture, la fêlure bat comme le repère du HUD (1,5 fois par seconde) et s'épaissit : c'est elle qui prévient
		const float Omen = 4.2f + (Tear.bCalm ? 0.f : 2.6f * FMath::Sin(FullTurn * 1.5f * T));
		float Bend[Knots + 1];
		for (int32 I = 0; I <= Knots; ++I)
		{
			Bend[I] = (I % 2 == 0 ? -1.f : 1.f) * FMath::Lerp(0.3f, 1.f, BSVfxMath::Hash(Tear.Seed + I, 11)) * Sway;
		}
		for (int32 I = 0; I <= Nodes; ++I)
		{
			const int32 Knot = FMath::Min(I / PerKnot, Knots - 1);
			const float F = static_cast<float>(I - Knot * PerKnot) / static_cast<float>(PerKnot);
			const float U = static_cast<float>(I) / static_cast<float>(Nodes);
			S.Z[I] = FMath::Lerp(S.Low, S.High, U);
			S.Mid[I] = FMath::Lerp(Bend[Knot], Bend[Knot + 1], F) * (0.35f + 0.65f * FMath::Sin(PI * U));
			// Plus large sous la poitrine d'un monstre que sous sa pointe ; jamais fermée d'un trait rond
			const float Gape = FMath::Pow(FMath::Max(FMath::Sin(PI * FMath::Pow(U, 0.8f)), 0.f), 0.72f);
			for (int32 L = 0; L < 2; ++L)
			{
				const float Rag = FMath::Lerp(0.6f, 1.22f, BSVfxMath::Hash(Tear.Seed + Knot * 2 + L, 12)) * (1.f - F) + FMath::Lerp(0.6f, 1.22f, BSVfxMath::Hash(Tear.Seed + (Knot + 1) * 2 + L, 12)) * F;
				const float Tooth = (I % 2 == 0 ? 1.f : -1.f) * 0.09f * BSVfxMath::Hash(Tear.Seed + I * 2 + L, 13);
				const float Shiver = (Jag(I * 2 + L, T * Beat) - 0.5f) * (3.f + 9.f * Ajar) * K;
				const float Half = FMath::Max(Gape * (Rag + Tooth) * Wide * Open + Shiver * FMath::Min(1.f, 4.f * Gape), FMath::Lerp(Omen * FMath::Min(2.5f * Gape, 1.f), 0.6f, Ajar) * K);
				S.Lip[L][I] = S.Mid[I] + (L == 0 ? -Half : Half);
			}
		}

		// 1. Fumée sombre derrière : elle détache le rouge d'un ciel de jour comme d'un mur éclairé
		const float Smoke = Cfg.N(TEXT("smoke"), 0.5f) * (0.35f + 0.65f * Ajar) * Fade * Clear;
		for (int32 I = 0; I < Nodes; I += 3)
		{
			for (int32 L = 0; L < 2; ++L)
			{
				const float Side = L == 0 ? -1.f : 1.f;
				const float X = S.Lip[L][I] + Side * 14.f * K, Z = S.Z[I] + 24.f * K;
				if (!S.Seen(I)) { continue; }
				const float R = (38.f + 52.f * BSVfxMath::Hash(Tear.Seed + I + L, 14)) * K * (0.6f + 0.4f * Ajar);
				const float Drift = 14.f * K * FMath::Sin(T * 0.8f + static_cast<float>(I + 5 * L));
				const FLinearColor C = BSVfxMath::WithAlpha(FLinearColor(0.02f + 0.03f * Body.R, 0.012f, 0.014f + 0.02f * Body.B), Smoke);
				const float V = 10.f * static_cast<float>(1 + (I + L) % 8);
				Dust.Quad(S.At(X - R + Drift, Z - R, -22.f), S.At(X + R + Drift, Z - R, -22.f), S.At(X + R + Drift, Z + R * 1.4f, -22.f), S.At(X - R + Drift, Z + R * 1.4f, -22.f),
					C, C, C, C, FVector2D(0, V), FVector2D(1, V), FVector2D(1, V + 0.999), FVector2D(0, V + 0.999));
			}
		}

		// 2. L'autre côté : noir, éclairé par ses propres lèvres
		const float Void = FMath::Min(Ajar * 5.f, 1.f) * FMath::Min(Clear * 1.6f, 1.f); // tout près, le noir part avec ses lèvres : jamais une plaque sombre sans bord
		const float Lean = static_cast<float>(FVector::DotProduct(Camera - Tear.Foot, S.Side)) / FMath::Max(Dist, 1.f);
		if (Void > 0.01f)
		{
			for (int32 I = 0; I < Nodes; ++I)
			{
				if (!S.Seen(I)) { continue; }
				const FLinearColor C = BSVfxMath::WithAlpha(Ink, Void);
				// Deux couches : le bruit de la matière laisserait voir le décor à travers une seule
				for (int32 Coat = 0; Coat < 2; ++Coat)
				{
					const float D = -14.f + 5.f * static_cast<float>(Coat);
					Dust.Quad(S.At(S.Lip[0][I], S.Z[I], D), S.At(S.Lip[1][I], S.Z[I], D), S.At(S.Lip[1][I + 1], S.Z[I + 1], D), S.At(S.Lip[0][I + 1], S.Z[I + 1], D), C, C, C, C, Solid, Solid, Solid, Solid);
				}
			}
			// Nappes d'orage à trois profondeurs : elles glissent quand on tourne autour, le bord non
			const float Storm = Cfg.N(TEXT("storm"), 1.5f) * Ajar * (1.f + 0.3f * Rush);
			for (int32 Sheet = 0; Sheet < 9; ++Sheet)
			{
				const float Far = 0.35f + 0.65f * static_cast<float>(Sheet % 3) * 0.5f;
				// Elle glisse avec l'angle, sort d'un côté et revient de l'autre, éteinte au passage
				const float Way = 2.6f * BSVfxMath::Hash(Tear.Seed + Sheet, 15) + 0.12f * FMath::Sin(T * 0.7f + static_cast<float>(Sheet)) - 1.1f * (Lean + Tear.Swung) * Far;
				const float C = Way - 2.6f * static_cast<float>(FMath::FloorToInt(Way / 2.6f)) - 1.3f;
				const float Shown = BSVfxMath::SmoothStep(0.f, 0.45f, 1.3f - FMath::Abs(C));
				const float H = FMath::Lerp(0.3f, 0.7f, BSVfxMath::Hash(Tear.Seed + Sheet, 16));
				const float Base = 0.04f + 0.42f * BSVfxMath::Hash(Tear.Seed + Sheet, 17), Tall = FMath::Lerp(0.34f, 0.56f, BSVfxMath::Hash(Tear.Seed + Sheet, 18));
				const FLinearColor Tone = BSVfxMath::Mix(Body, Deep, Far);
				constexpr int32 Steps = 6;
				for (int32 I = 0; I < Steps; ++I)
				{
					const float A = static_cast<float>(I) / static_cast<float>(Steps), B = static_cast<float>(I + 1) / static_cast<float>(Steps);
					const auto Lit = [&](float V) { return Lum(Tone, Storm * Shown * (1.1f - Far) * FMath::Sin(PI * V)); };
					const auto P = [&](float X, float V) { return S.Inside(X + 0.3f * FMath::Sin(3.f * V + static_cast<float>(Sheet)), Base + Tall * V, -6.f); };
					Glow.Quad(P(C - H, A), P(C + H, A), P(C + H, B), P(C - H, B), Lit(A), Lit(A), Lit(B), Lit(B), Torn(-1.f, A, Sheet), Torn(1.f, A, Sheet), Torn(1.f, B, Sheet), Torn(-1.f, B, Sheet));
				}
			}
			// Le souffle d'une sortie : il lèche les lèvres, le milieu reste noir pour que le monstre s'y découpe
			if (Rush > 0.01f)
			{
				for (int32 I = 0; I < Nodes; ++I)
				{
					const FLinearColor C = Lum(Body, 0.24f * Rush), M = Lum(Body, 0.0f * Rush);
					const FVector A = S.At(S.Mid[I], S.Z[I], -4.f), B = S.At(S.Mid[I + 1], S.Z[I + 1], -4.f);
					for (int32 L = 0; L < 2; ++L)
					{
						Glow.Quad(A, S.At(S.Lip[L][I], S.Z[I], -4.f), S.At(S.Lip[L][I + 1], S.Z[I + 1], -4.f), B, M, C, C, M, Crisp, Crisp, Crisp, Crisp);
					}
				}
			}
		}

		// 3. Les lèvres : trait vif, lueur qui mord vers le noir, flammèches électriques arrachées vers le haut
		const float Strike = Tear.bCalm ? 0.f : FMath::Max(FMath::Max(1.f - T / 0.3f, Tear.OpenS >= 0.f ? 1.f - Tear.OpenS / 0.3f : 0.f), 0.f); // il tombe, puis les lèvres claquent
		const float Edge = Cfg.N(TEXT("edge_energy"), 4.2f) * (1.f + 1.1f * Strike + 0.7f * Rush) * (0.75f + 0.25f * Ajar);
		const float Thick = FMath::Clamp(Dist / 1200.f, 1.f, 2.2f); // de loin, un trait plus fin qu'un pixel scintille
		const float Fringe = Cfg.N(TEXT("fringe_m"), 0.62f) * 100.f * K * (0.5f + 0.5f * Ajar);
		for (int32 I = 0; I < Nodes; ++I)
		{
			if (!S.Seen(I)) { continue; }
			for (int32 L = 0; L < 2; ++L)
			{
				const float Side = L == 0 ? -1.f : 1.f;
				const float P0 = 0.45f + 0.75f * Jag(I + 100 + 50 * L, T * Beat * 0.6f), P1 = 0.45f + 0.75f * Jag(I + 101 + 50 * L, T * Beat * 0.6f);
				// Le trait s'affine aux pointes et s'épaissit aux cassures
				const auto Core = [&](int32 J) { return (1.1f + 2.2f * FMath::Sin(PI * static_cast<float>(J) / static_cast<float>(Nodes)) * FMath::Lerp(0.6f, 1.2f, BSVfxMath::Hash(Tear.Seed + J, 19))) * K * Thick; };
				const auto Band = [&](float In0, float Out0, float In1, float Out1, float Rise, const FLinearColor& Ci0, const FLinearColor& Ci1, const FLinearColor& Co, bool bTorn)
				{
					const FVector A = S.At(S.Lip[L][I] + Side * In0, S.Z[I]), B = S.At(S.Lip[L][I + 1] + Side * In1, S.Z[I + 1]);
					const FVector C = S.At(S.Lip[L][I + 1] + Side * Out1, S.Z[I + 1] + Rise), D = S.At(S.Lip[L][I] + Side * Out0, S.Z[I] + Rise);
					const float V0 = static_cast<float>(I) / static_cast<float>(Nodes), V1 = static_cast<float>(I + 1) / static_cast<float>(Nodes);
					const int32 Cell = Tear.Seed + L * 3;
					Glow.Quad(A, B, C, D, Ci0, Ci1, Co, Co, bTorn ? Torn(0.f, V0, Cell) : Crisp, bTorn ? Torn(0.f, V1, Cell) : Crisp, bTorn ? Torn(1.f, V1, Cell) : Crisp, bTorn ? Torn(1.f, V0, Cell) : Crisp);
				};
				const FLinearColor None = BSVfxMath::WithAlpha(Body, 0.f);
				const float C0 = Core(I), C1 = Core(I + 1);
				Band(-C0, C0, -C1, C1, 0.f, Lum(Hot, Edge * P0), Lum(Hot, Edge * P1), Lum(Hot, Edge * 0.5f * (P0 + P1)), false);
				Band(C0, C0 * 5.f, C1, C1 * 5.f, 0.f, Lum(Body, Edge * 0.8f * P0), Lum(Body, Edge * 0.8f * P1), None, false);
				if (Ajar > 0.05f)
				{
					const float In0 = FMath::Min(30.f * K, 0.8f * FMath::Abs(S.Lip[L][I] - S.Mid[I])), In1 = FMath::Min(30.f * K, 0.8f * FMath::Abs(S.Lip[L][I + 1] - S.Mid[I + 1]));
					Band(0.f, -In0, 0.f, -In1, 0.f, Lum(Body, Edge * 0.42f * P0), Lum(Body, Edge * 0.42f * P1), None, false);
				}
				Band(0.f, Fringe, 0.f, Fringe, Fringe * 0.9f, Lum(Body, Edge * 0.34f), Lum(Body, Edge * 0.34f), Lum(Deep, Edge * 0.05f), true);
				Band(0.f, Fringe * 2.4f, 0.f, Fringe * 2.4f, 0.f, Lum(Body, Edge * 0.045f), Lum(Body, Edge * 0.045f), None, false);
			}
		}

		// 4. Les arcs : cinq qui s'arrachent, deux qui recousent la plaie, un qui cherche le sol sans le toucher, un vers le ciel
		const float ArcEnergy = Cfg.N(TEXT("arc_energy"), 5.f) * FMath::Min(Fade * 2.f, 1.f);
		const float ArcCm = Cfg.N(TEXT("arc_width_cm"), 1.7f) * K * FMath::Clamp(Dist / 1200.f, 0.8f, 2.2f); // de loin, un éclair d'un pixel disparaît
		const int32 Arcs = Cfg.I(TEXT("arcs"), 9);
		for (int32 A = 0; A < Arcs; ++A)
		{
			const float Rate = (Tear.bCalm ? 0.6f : 2.7f) * FMath::Lerp(0.75f, 1.3f, BSVfxMath::Hash(Tear.Seed + A, 41));
			const float Run = T * Rate + BSVfxMath::Hash(Tear.Seed + A, 42);
			const int32 Life = FMath::FloorToInt(Run);
			const float U = Run - static_cast<float>(Life);
			const float Lit = Tear.bCalm ? FMath::Sin(PI * U) * 0.5f : (1.f - U) * (1.f - U) * (U > 0.18f && U < 0.27f ? 0.35f : 1.f); // il claque, hoquette, s'éteint
			const int32 Path = Tear.Seed * 13 + A * 101 + (Life % 89) * 7;
			const auto H = [Path](int32 N) { return BSVfxMath::Hash(Path, N); };
			const int32 L = H(61) < 0.5f ? 0 : 1;
			const float Side = L == 0 ? -1.f : 1.f;
			const int32 Kind = A % 9;
			const bool bSew = Kind == 4 || Kind == 5, bGround = Kind == 6, bSky = Kind == 8;
			const float Along = bGround ? FMath::Lerp(0.12f, 0.4f, H(62)) : FMath::Lerp(0.2f, 0.92f, H(62));
			if (Along < S.From || Along > S.To || (Ajar < 0.3f && !bSky && A % 3 != 0)) { continue; }
			FVector From = S.Between(Side, Along), To;
			if (bSew) { To = S.Between(-Side, FMath::Clamp(Along + 0.3f * (H(63) - 0.5f), 0.05f, 0.95f)); }
			else if (bGround) { To = S.At(S.Lip[L][3] + Side * FMath::Lerp(35.f, 80.f, H(63)) * K, FMath::Lerp(60.f, 85.f, H(63)) * K, FMath::Lerp(15.f, 60.f, H(64)) * K); }
			else if (bSky) { From = S.At(S.Mid[Nodes], S.High - 4.f * K); To = From + S.Side * static_cast<double>((H(63) - 0.5f) * 170.f * K) + Up * static_cast<double>(FMath::Lerp(150.f, 330.f, H(64)) * K); }
			else { To = From + S.Side * static_cast<double>(Side * FMath::Lerp(60.f, 190.f, H(63)) * K) + Up * static_cast<double>(FMath::Lerp(-40.f, 150.f, H(64)) * K) + S.Out * static_cast<double>(90.f * K * H(65)); }
			const float Power = ArcEnergy * Lit * (bSew ? 0.6f : 1.f);
			Arc(Glow, From, To, Camera, static_cast<float>((To - From).Size()) * 0.09f, ArcCm, Path, Lum(Hot, Power), Lum(Body, Power * 0.3f), !bSew && !bGround);
			if (bGround && Lit > 0.05f)
			{
				// Où il s'éteint, en l'air : quelques gouttes de métal fondu sautent
				for (int32 M = 0; M < 5; ++M)
				{
					const float Yaw = FullTurn * BSVfxMath::Hash(Path + M, 66), Fly = 55.f * K * FMath::Lerp(0.4f, 1.f, BSVfxMath::Hash(Path + M, 67));
					const auto Hop = [&](float V) { return To + (S.Side * static_cast<double>(FMath::Cos(Yaw)) + S.Out * static_cast<double>(FMath::Sin(Yaw))) * static_cast<double>(Fly * V) + Up * static_cast<double>(FMath::Max(150.f * K * V * (1.f - V), 0.f)); };
					const FVector Head = Hop(U), Tail = Hop(FMath::Max(U - 0.12f, 0.f));
					const FVector W = FVector::CrossProduct(Head - Tail, Head - Camera).GetSafeNormal() * 1.3;
					Glow.Tri(Head - W, Head + W, Tail, Lum(Hot, 4.f * (1.f - U)), Lum(Hot, 4.f * (1.f - U)), Lum(Body, 0.f), Crisp, Crisp, Crisp);
				}
			}
		}

		const float Detail = FMath::Clamp((5200.f - Dist) / 1500.f, 0.f, 1.f);
		if (Detail <= 0.f) { return; }

		// 5. L'air cassé : éclats sombres au tranchant rouge, tenus autour des lèvres, soufflés à chaque sortie, ravalés à la fermeture
		const int32 Shards = FMath::RoundToInt(Cfg.N(TEXT("shards"), 18.f) * Detail);
		for (int32 I = 0; I < Shards; ++I)
		{
			const auto H = [&](int32 N) { return BSVfxMath::Hash(Tear.Seed + I, N); };
			const int32 L = I % 2;
			const float Side = L == 0 ? -1.f : 1.f;
			const float V = FMath::Lerp(0.1f, 0.97f, H(71));
			if (V < S.From || V > S.To) { continue; }
			const float Push = (FMath::Lerp(12.f, 95.f, H(72) * H(72)) * Ajar + 70.f * Rush * H(73)) * K;
			const FVector C = S.Between(Side, V, (FMath::Lerp(-10.f, 55.f, H(74)) + 60.f * Rush) * K) + S.Side * static_cast<double>(Side * Push) + Up * static_cast<double>(9.f * K * FMath::Sin(T * FMath::Lerp(0.5f, 1.1f, H(75)) + 6.f * H(76)));
			const float Size = FMath::Lerp(6.f, 24.f, H(77) * H(77)) * K * (0.25f + 0.75f * Ajar);
			const float Spin = T * FMath::Lerp(-0.7f, 0.7f, H(78)) + FullTurn * H(79), Tip = 0.9f * FMath::Sin(T * 0.6f + 5.f * H(80));
			const FVector Ax = S.Side * static_cast<double>(FMath::Cos(Spin)) + Up * static_cast<double>(FMath::Sin(Spin));
			const FVector Ay = (Up * static_cast<double>(FMath::Cos(Spin)) - S.Side * static_cast<double>(FMath::Sin(Spin))) * static_cast<double>(FMath::Cos(Tip)) + S.Out * static_cast<double>(FMath::Sin(Tip));
			const FVector P0 = C + Ax * static_cast<double>(Size * 1.5f), P1 = C + Ay * static_cast<double>(Size * 0.55f), P2 = C - Ax * static_cast<double>(Size * 0.8f), P3 = C - Ay * static_cast<double>(Size * 0.4f);
			const FLinearColor Glass = BSVfxMath::WithAlpha(FLinearColor(0.02f + 0.05f * Body.R, 0.016f, 0.02f + 0.04f * Body.B), Clear * Fade);
			Dust.Quad(P0, P1, P2, P3, Glass, Glass, Glass, Glass, Solid, Solid, Solid, Solid);
			// Le tranchant tourné vers la plaie prend sa lumière
			const FVector E0 = Side > 0.f ? P2 : P0, E1 = I % 3 == 0 ? P1 : P3;
			const FVector W = FVector::CrossProduct(E1 - E0, E0 - Camera).GetSafeNormal() * static_cast<double>(1.1f * K);
			const float Shine = 2.6f * (0.5f + 0.5f * Jag(I + 300, T * 2.f)) * Fade;
			Glow.Quad(E0 - W, E0 + W, E1 + W * 0.3, E1 - W * 0.3, Lum(Hot, Shine), Lum(Hot, Shine), Lum(Body, Shine * 0.5f), Lum(Body, Shine * 0.5f), Crisp, Crisp, Crisp, Crisp);
			Glow.Tri(E0, E1, C, Lum(Body, Shine * 0.3f), Lum(Body, Shine * 0.3f), Lum(Body, 0.f), Crisp, Crisp, Crisp);
		}

		// 6. Escarbilles qui montent des lèvres ; gerbe vers l'arène à chaque sortie
		const int32 Embers = FMath::RoundToInt(Cfg.N(TEXT("embers"), 22.f) * Detail * (0.3f + 0.7f * Ajar));
		for (int32 I = 0; I < Embers; ++I)
		{
			const auto H = [&](int32 N) { return BSVfxMath::Hash(Tear.Seed + I, N); };
			const float Run = T * FMath::Lerp(0.35f, 0.8f, H(81)) + H(82);
			const float U = Run - static_cast<float>(FMath::FloorToInt(Run));
			const float Side = I % 2 == 0 ? -1.f : 1.f;
			const FVector P = S.Between(Side, FMath::Clamp(H(83), 0.03f, 0.9f)) + S.Side * static_cast<double>((Side * 70.f * U + 12.f * FMath::Sin(T * 3.f + static_cast<float>(I))) * K)
				+ Up * static_cast<double>(130.f * U * K) + S.Out * static_cast<double>(70.f * H(84) * U * K);
			const FVector R = FVector::CrossProduct(Up, P - Camera).GetSafeNormal() * static_cast<double>(1.5f * K * Thick * (1.2f - U));
			const FVector Tall = Up * static_cast<double>(4.f * K * Thick * (1.2f - U));
			const FLinearColor C = Lum(Hot, 3.4f * FMath::Sin(PI * U) * Fade);
			Glow.Quad(P - Tall, P + R, P + Tall, P - R, C, C, C, C, Crisp, Crisp, Crisp, Crisp);
		}
		if (Rush > 0.01f)
		{
			const float U = FMath::Clamp(Tear.SurgeS / FMath::Max(Cfg.N(TEXT("surge_s"), 0.45f), 0.05f), 0.f, 1.f);
			for (int32 I = 0; I < 30; ++I)
			{
				const auto H = [&](int32 N) { return BSVfxMath::Hash(Tear.Seed + I, N); };
				const float Ease = 1.f - (1.f - U) * (1.f - U);
				const auto Fly = [&](float V) { return S.Between(1.6f * (H(91) - 0.5f), 0.1f + 0.75f * H(92)) + (S.Side * static_cast<double>(3.2f * (H(91) - 0.5f)) + S.Out + Up * static_cast<double>(0.9f * (H(93) - 0.35f))) * static_cast<double>(FMath::Lerp(120.f, 330.f, H(94)) * V * K); };
				const FVector Head = Fly(Ease), Tail = Fly(FMath::Max(Ease - 0.16f, 0.f));
				if (Head.Z < Tear.Foot.Z) { continue; }
				const FVector W = FVector::CrossProduct(Head - Tail, Head - Camera).GetSafeNormal() * static_cast<double>(1.8f * K);
				Glow.Tri(Head - W, Head + W, Tail, Lum(Hot, 5.f * (1.f - U)), Lum(Hot, 5.f * (1.f - U)), Lum(Body, 0.f), Crisp, Crisp, Crisp);
			}
		}
	}
}
