#include "Vfx/BSBuildForms.h"

#include "Items/BSItemEffects.h"
#include "Vfx/BSVfxRecipes.h"

namespace BSBuildFormsDetail
{
	const FVector Sky(0, 0, 1);
	/** Trait net, sans bruit de flamme (FBSVfxMesh::UVs). */
	const FVector2D Crisp(0.0, -1.0);

	/** Où l'on dessine, et avec quelle force. */
	struct FPen
	{
		FBSVfxMesh& Glow;
		FBSVfxMesh& Solid;
		FVector Eye;
		float Ref = 4.f;
		FBSFormPalette C;

		FLinearColor Light(const FLinearColor& Color, float Energy) const { return BSVfxMath::WithAlpha(Color, Energy / FMath::Max(Ref, 0.1f)); }
	};

	FVector Between(const FVector& A, const FVector& B, float T) { return A + (B - A) * static_cast<double>(T); }
	float Ease(float T) { const float K = 1.f - FMath::Clamp(T, 0.f, 1.f); return 1.f - K * K * K; }

	/** Un éclat dans son repère : base, axe, large, épais. */
	struct FShard
	{
		FVector Base, X, Y, Z;
		float Length = 100.f, Width = 10.f, Thick = 4.f, Bend = 0.f, Blunt = 0.f, Root = 0.6f, Tip = 0.f;
	};

	/** Largeur en T le long de l'éclat : le pied, le ventre, la pointe. */
	float Profile(const FShard& S, float T)
	{
		if (S.Blunt > 0.5f) { return FMath::Lerp(S.Root, S.Blunt, T); }
		if (S.Tip > 0.f) { return FMath::Lerp(S.Root, 1.f, FMath::Min(T / 0.12f, 1.f)) * (1.f - BSVfxMath::SmoothStep(0.f, 1.f, FMath::Max((T - S.Tip) / FMath::Max(1.f - S.Tip, 0.05f), 0.f))); }
		const float Belly = FMath::Lerp(S.Root, 1.f, BSVfxMath::SmoothStep(0.f, 0.3f, T));
		return Belly * FMath::Lerp(FMath::Sqrt(FMath::Max(1.f - T, 0.f)), 1.f, S.Blunt);
	}

	/** Heat : 0 = matière froide, 1 = tout juste sortie de la forge. */
	void DrawShard(const FPen& Pen, const FShard& S, float Edge, bool bLight, float Heat)
	{
		if (S.Length < 1.f) { return; }
		constexpr int32 MaxN = 8;
		const int32 N = FMath::Abs(S.Bend) > 1.f || S.Blunt <= 0.5f ? MaxN : 3;
		FVector Mid[MaxN + 1], L[MaxN + 1], R[MaxN + 1], F[MaxN + 1], B[MaxN + 1];
		for (int32 I = 0; I <= N; ++I)
		{
			const float T = static_cast<float>(I) / static_cast<float>(N);
			const float W = S.Width * 0.5f * Profile(S, T);
			const float H = S.Thick * 0.5f * Profile(S, T);
			Mid[I] = S.Base + S.X * static_cast<double>(S.Length * T) + S.Y * static_cast<double>(S.Bend * T * T);
			L[I] = Mid[I] + S.Y * static_cast<double>(W);
			R[I] = Mid[I] - S.Y * static_cast<double>(W);
			F[I] = Mid[I] + S.Z * static_cast<double>(H);
			B[I] = Mid[I] - S.Z * static_cast<double>(H);
		}
		if (!bLight)
		{
			const FLinearColor Hot = BSVfxMath::Mix(Pen.C.Matter, Pen.C.Body, 0.7f * Heat);
			for (int32 I = 0; I < N; ++I)
			{
				const float T = static_cast<float>(I) / static_cast<float>(N);
				const FLinearColor A = BSVfxMath::Mix(BSVfxMath::Mix(Hot, FLinearColor(0.f, 0.f, 0.f), 0.45f), Hot, FMath::Min(T * 2.5f, 1.f));
				const FLinearColor Bright(A.R * 1.35f, A.G * 1.35f, A.B * 1.35f, 1.f);
				Pen.Solid.Quad(L[I], L[I + 1], F[I + 1], F[I], A, A, Bright, Bright, Crisp, Crisp, Crisp, Crisp);
				Pen.Solid.Quad(F[I], F[I + 1], R[I + 1], R[I], Bright, Bright, A, A, Crisp, Crisp, Crisp, Crisp);
				Pen.Solid.Quad(R[I], R[I + 1], B[I + 1], B[I], A, A, Bright, Bright, Crisp, Crisp, Crisp, Crisp);
				Pen.Solid.Quad(B[I], B[I + 1], L[I + 1], L[I], Bright, Bright, A, A, Crisp, Crisp, Crisp, Crisp);
			}
			if (S.Blunt > 0.5f) { Pen.Solid.Quad(L[N], F[N], R[N], B[N], Hot, Hot, Hot, Hot, Crisp, Crisp, Crisp, Crisp); }
		}
		const float Power = Edge * (1.f + 2.2f * Heat);
		const FLinearColor Line = Pen.Light(BSVfxMath::Mix(Pen.C.Body, Pen.C.Core, 0.45f + 0.4f * Heat), Power);
		const FLinearColor Off = BSVfxMath::WithAlpha(Pen.C.Body, 0.f);
		const float Halo = FMath::Clamp(S.Width * 0.24f, 1.4f, 5.f) * (1.f + Heat);
		if (bLight)
		{
			// Une lame sans matière : cœur blanc, bords à la couleur
			const FLinearColor Rim = Pen.Light(Pen.C.Body, Power * 0.45f);
			const FLinearColor Heart = Pen.Light(BSVfxMath::Mix(Pen.C.Body, Pen.C.Core, 0.6f), Power);
			for (int32 I = 0; I < N; ++I)
			{
				Pen.Glow.Quad(L[I], L[I + 1], Mid[I + 1], Mid[I], Rim, Rim, Heart, Heart, Crisp, Crisp, Crisp, Crisp);
				Pen.Glow.Quad(Mid[I], Mid[I + 1], R[I + 1], R[I], Heart, Heart, Rim, Rim, Crisp, Crisp, Crisp, Crisp);
			}
		}
		if (Edge <= 0.f) { return; }
		for (int32 Way = 0; Way < 2; ++Way)
		{
			const FVector* const P = Way == 0 ? L : R;
			for (int32 I = 0; I < N; ++I)
			{
				const FVector D = (P[I + 1] - P[I]).GetSafeNormal();
				FVector Out = FVector::CrossProduct(D, (P[I] - Pen.Eye).GetSafeNormal()).GetSafeNormal();
				if (FVector::DotProduct(Out, P[I] - Mid[I]) < 0.0) { Out = Out * -1.0; }
				const FVector H = Out * static_cast<double>(Halo);
				// Le trait passe un peu devant la matière : il ne scintille pas dans ses pans
				const FVector Fore = (Pen.Eye - P[I]).GetSafeNormal() * 1.2;
				Pen.Glow.Quad(P[I] + H + Fore, P[I + 1] + H * (I + 1 == N ? 0.2 : 1.0) + Fore, P[I + 1] + Fore, P[I] + Fore, Off, Off, Line, Line, Crisp, Crisp, Crisp, Crisp);
				Pen.Glow.Quad(P[I] + Fore, P[I + 1] + Fore, P[I + 1] - H * 0.5 + Fore, P[I] - H * 0.5 + Fore, Line, Line, Off, Off, Crisp, Crisp, Crisp, Crisp);
			}
		}
		if (S.Blunt > 0.5f)
		{
			const FVector Up = S.X * static_cast<double>(Halo) + (Pen.Eye - Mid[N]).GetSafeNormal() * 1.2;
			Pen.Glow.Quad(L[N], R[N], R[N] + Up, L[N] + Up, Line, Line, Off, Off, Crisp, Crisp, Crisp, Crisp);
		}
	}

	/** Bande courbe dans le plan (F, Lat) autour de Center, entre deux rayons ; Show(T) la dévoile. */
	template <typename FShow>
	void Band(const FPen& Pen, const FVector& Center, const FVector& F, const FVector& Lat, float Rin, float Rout, float HalfDeg, float Side, float Energy, FShow Show, float V = -1.f)
	{
		constexpr int32 N = 30;
		FVector P[N + 1][3];
		FLinearColor C[N + 1][3];
		for (int32 I = 0; I <= N; ++I)
		{
			const float T = static_cast<float>(I) / static_cast<float>(N);
			const float A = FMath::DegreesToRadians(FMath::Lerp(-HalfDeg, HalfDeg, T)) * Side;
			const FVector D = F * static_cast<double>(FMath::Cos(A)) + Lat * static_cast<double>(FMath::Sin(A));
			const float Fat = FMath::Pow(FMath::Max(FMath::Sin(PI * T), 0.f), 0.55f);
			const float Wide = (Rout - Rin) * Fat;
			P[I][0] = Center + D * static_cast<double>(Rout + 5.f * Fat);
			P[I][1] = Center + D * static_cast<double>(Rout - Wide * 0.12f);
			P[I][2] = Center + D * static_cast<double>(Rout - Wide);
			const float K = Show(T);
			C[I][0] = BSVfxMath::WithAlpha(Pen.C.Body, 0.f);
			C[I][1] = Pen.Light(Pen.C.Core, Energy * K);
			C[I][2] = Pen.Light(Pen.C.Deep, Energy * 0.3f * K);
		}
		for (int32 I = 0; I < N; ++I)
		{
			const FVector2D U0(0.0, V < 0.f ? -1.0 : V + static_cast<double>(I) / N), U1(0.0, V < 0.f ? -1.0 : V + static_cast<double>(I + 1) / N);
			const FLinearColor M0 = Pen.Light(Pen.C.Body, C[I][1].A * Pen.Ref * 0.85f), M1 = Pen.Light(Pen.C.Body, C[I + 1][1].A * Pen.Ref * 0.85f);
			Pen.Glow.Quad(P[I][0], P[I + 1][0], P[I + 1][1], P[I][1], C[I][0], C[I + 1][0], C[I + 1][1], C[I][1], U0, U1, U1, U0);
			Pen.Glow.Quad(P[I][1], P[I + 1][1], P[I + 1][2], P[I][2], M0, M1, C[I + 1][2], C[I][2], U0, U1, U1, U0);
		}
	}

	/**
	 * Croissant tourné vers l'œil : vu de derrière le héros, un arc à plat ne serait qu'un trait. Lift le décale vers le haut (cm) ;
	 * WideCm : épaisseur à l'écran, au milieu.
	 */
	template <typename FShow>
	void Crescent(const FPen& Pen, const FVector& Center, const FVector& F, const FVector& Lat, float R, float HalfDeg, float Side, float WideCm, float Lift, float Energy, FShow Show)
	{
		constexpr int32 N = 30;
		FVector P[N + 1];
		for (int32 I = 0; I <= N; ++I)
		{
			const float A = FMath::DegreesToRadians(FMath::Lerp(-HalfDeg, HalfDeg, static_cast<float>(I) / N)) * Side;
			P[I] = Center + (F * static_cast<double>(FMath::Cos(A)) + Lat * static_cast<double>(FMath::Sin(A))) * static_cast<double>(R) + Sky * static_cast<double>(Lift);
		}
		FVector Out[N + 1];
		for (int32 I = 0; I <= N; ++I)
		{
			const FVector Along = (P[FMath::Min(I + 1, N)] - P[FMath::Max(I - 1, 0)]).GetSafeNormal();
			Out[I] = FVector::CrossProduct(Along, (P[I] - Pen.Eye).GetSafeNormal()).GetSafeNormal();
			if (Out[I].Z < 0.0) { Out[I] = Out[I] * -1.0; }
		}
		for (int32 I = 0; I < N; ++I)
		{
			FVector E[2][4];
			FLinearColor C[2][4];
			for (int32 J = 0; J < 2; ++J)
			{
				const float T = static_cast<float>(I + J) / static_cast<float>(N);
				const float Wide = WideCm * FMath::Pow(FMath::Max(FMath::Sin(PI * T), 0.f), 0.8f), K = Show(T) * Energy;
				const FVector W = Out[I + J] * static_cast<double>(Wide);
				E[J][0] = P[I + J] + W * 0.62;
				E[J][1] = P[I + J] + W * 0.5;
				E[J][2] = P[I + J] + W * 0.28;
				E[J][3] = P[I + J] - W * 0.5;
				C[J][0] = BSVfxMath::WithAlpha(Pen.C.Body, 0.f);
				C[J][1] = Pen.Light(Pen.C.Core, K);
				C[J][2] = Pen.Light(Pen.C.Body, K * 0.75f);
				C[J][3] = Pen.Light(Pen.C.Deep, K * 0.12f);
			}
			for (int32 J = 0; J < 3; ++J) { Pen.Glow.Quad(E[0][J], E[1][J], E[1][J + 1], E[0][J + 1], C[0][J], C[1][J], C[1][J + 1], C[0][J + 1], Crisp, Crisp, Crisp, Crisp); }
		}
	}

	/** Pointe de lumière de A vers A + D × Length, large au pied, dans le plan de Wide. */
	void Ray(const FPen& Pen, const FVector& A, const FVector& D, const FVector& Wide, float Length, float WidthCm, float Energy)
	{
		if (Length < 1.f || Energy <= 0.01f) { return; }
		const FVector W = Wide * static_cast<double>(WidthCm * 0.5f);
		const FVector Tip = A + D * static_cast<double>(Length);
		const FVector Belly = A + D * static_cast<double>(Length * 0.07f);
		const FLinearColor Rim = Pen.Light(Pen.C.Body, Energy * 0.35f), Heart = Pen.Light(BSVfxMath::Mix(Pen.C.Body, Pen.C.Core, 0.7f), Energy);
		Pen.Glow.Tri(A, Belly + W, Belly, Heart, Rim, Heart, Crisp, Crisp, Crisp);
		Pen.Glow.Tri(A, Belly, Belly - W, Heart, Heart, Rim, Crisp, Crisp, Crisp);
		Pen.Glow.Tri(Belly + W, Tip, Belly, Rim, Rim, Heart, Crisp, Crisp, Crisp);
		Pen.Glow.Tri(Belly, Tip, Belly - W, Heart, Rim, Rim, Crisp, Crisp, Crisp);
	}

	/** Repère d'un coup : l'axe, et son travers penché comme l'arc d'origine (FBSVfxSim::BuildBlade). */
	void SwingAxes(const FBSFormSwing& S, FVector& F, FVector& Lat)
	{
		F = S.Dir.IsNearlyZero() ? FVector(1, 0, 0) : S.Dir.GetSafeNormal();
		const FVector Lat0 = FVector::CrossProduct(FMath::Abs(F.Z) > 0.95 ? FVector(1, 0, 0) : Sky, F).GetSafeNormal();
		const FVector Up0 = FVector::CrossProduct(F, Lat0);
		const float Tilt = FMath::DegreesToRadians(S.TiltDeg);
		Lat = Lat0 * static_cast<double>(FMath::Cos(Tilt)) + Up0 * static_cast<double>(FMath::Sin(Tilt));
	}

	/** Présence d'une pièce qui naît à Born (0 à 1 de la vie du coup), puis s'éteint. */
	float Blink(float L, float Born, float Lasts)
	{
		const float K = (L - Born) / FMath::Max(Lasts, 0.01f);
		return K <= 0.f || K >= 1.f ? 0.f : FMath::Min(K / 0.15f, 1.f) * (1.f - K * K);
	}

	/** Lame de l'Aube : deux tranchants séparés par un vide, et des rayons qui en jaillissent vers l'extérieur. */
	void StrokeDawn(const FPen& Pen, const FBSFormSwing& S, float L, float Loud)
	{
		FVector F, Lat;
		SwingAxes(S, F, Lat);
		constexpr float Sweep = 0.34f;
		const float Head = FMath::Min(L / Sweep, 1.f) * 1.08f;
		const auto Show = [&](float T) { return (1.f - BSVfxMath::SmoothStep(Head - 0.06f, Head + 0.01f, T)) * BSVfxMath::SmoothStep(L * 1.3f - 0.5f, L * 1.3f - 0.12f, T) * (1.f - L * L); };
		const bool bTurn = S.HalfDeg > 120.f;
		const float Half = bTurn ? 110.f : S.HalfDeg;
		const float Wide = (S.bFinisher ? 58.f : 42.f) * S.Weight;
		const float Energy = (S.bFinisher ? 3.f : 2.5f) * Loud;
		// Deux tranchants superposés, comme les deux lames de l'épée ; le vide entre eux reste noir
		Crescent(Pen, S.Center, F, Lat, S.ReachCm, Half, S.Side, Wide, 26.f, Energy, Show);
		Crescent(Pen, S.Center, F, Lat, S.ReachCm * 0.86f, Half * 0.9f, S.Side, Wide * 0.7f, -34.f, Energy * 0.85f, Show);
		// Les rayons montent du tranchant haut : un soleil qui se lève derrière la lame
		const int32 Rays = S.bFinisher ? 9 : 7;
		for (int32 I = 0; I < Rays; ++I)
		{
			const float T = (static_cast<float>(I) + 0.7f) / (static_cast<float>(Rays) + 0.4f);
			const float K = FMath::Min(Blink(L, T * Sweep, 0.62f), Show(T) * 1.4f);
			if (K <= 0.02f) { continue; }
			const float A = FMath::DegreesToRadians(FMath::Lerp(-Half, Half, T)) * S.Side;
			const FVector D = F * static_cast<double>(FMath::Cos(A)) + Lat * static_cast<double>(FMath::Sin(A));
			const FVector Root = S.Center + D * static_cast<double>(S.ReachCm) + Sky * static_cast<double>(26.f + Wide * 0.4f * FMath::Sin(PI * T));
			const float Lean = (T - 0.5f) * 1.5f * S.Side;
			const FVector Aim = (Sky + Lat * static_cast<double>(Lean)).GetSafeNormal();
			const FVector W = FVector::CrossProduct(Aim, (Root - Pen.Eye).GetSafeNormal()).GetSafeNormal();
			const float Big = I % 2 == 0 ? 1.f : 0.58f;
			Ray(Pen, Root, Aim, W, (S.bFinisher ? 104.f : 66.f) * Big * S.Weight * Ease((L - T * Sweep) / 0.2f), (S.bFinisher ? 27.f : 19.f) * Big, Energy * K);
		}
	}

	/** Reine des Braises : les lames de la couronne se rabattent de chaque côté comme deux ailes ; le milieu reste vide, on y voit les ennemis. */
	void StrokeWings(const FPen& Pen, const FBSFormSwing& S, float L, float Loud)
	{
		const FVector F = BSVfxMath::Flat(S.Dir);
		const FVector Right(-F.Y, F.X, 0.0);
		const float Beat = Ease(L / 0.5f);
		const int32 Plumes = S.bFinisher ? 5 : 4;
		for (const double Way : {-1.0, 1.0})
		{
			// Un coup simple n'abat que l'aile de sa main ; le final abat les deux
			if (!S.bFinisher && Way * static_cast<double>(S.Side) < 0.0) { continue; }
			for (int32 I = 0; I < Plumes; ++I)
			{
				const float K = static_cast<float>(I) / static_cast<float>(Plumes - 1);
				const float Fade = Blink(L, 0.05f * static_cast<float>(I), 0.78f) * Loud;
				if (Fade <= 0.02f) { continue; }
				const float Lift = FMath::DegreesToRadians(FMath::Lerp(78.f, 34.f, K) - FMath::Lerp(58.f, 48.f, K) * Beat);
				const FVector D = (Right * (Way * static_cast<double>(FMath::Cos(Lift))) + Sky * static_cast<double>(FMath::Sin(Lift)) + F * static_cast<double>(0.55f * Beat)).GetSafeNormal();
				const FVector W = FVector::CrossProduct(D, F).GetSafeNormal();
				FShard P;
				P.Base = S.Center + D * 62.0 + Sky * static_cast<double>(26.f - 22.f * K);
				P.X = D;
				P.Y = W;
				P.Z = FVector::CrossProduct(D, W);
				P.Length = (S.bFinisher ? 172.f : 128.f) * (1.f - 0.3f * K) * (0.3f + 0.7f * Ease(L / 0.2f));
				P.Width = S.bFinisher ? 15.f : 12.f;
				P.Bend = 26.f * (W.Z < 0.0 ? 1.f : -1.f);
				P.Root = 0.3f;
				DrawShard(Pen, P, 1.9f * Fade, true, 0.f);
			}
		}
	}

	/** Pan de muraille debout : pierre, arête de lumière et créneau. */
	void Merlon(const FPen& Pen, const FVector& Foot, const FVector& Face, float Up, float WideCm, float HighCm, float Edge)
	{
		if (Up <= 0.02f) { return; }
		const FVector Side(-Face.Y, Face.X, 0.0);
		FShard B;
		B.Base = Foot - Sky * static_cast<double>(HighCm * (1.f - Up));
		B.X = Sky;
		B.Y = Side;
		B.Z = Face;
		B.Length = HighCm;
		B.Width = WideCm;
		B.Thick = 26.f;
		B.Blunt = 0.86f;
		B.Root = 1.f;
		DrawShard(Pen, B, Edge, false, 0.f);
		for (const double Way : {-1.0, 1.0})
		{
			FShard T = B;
			T.Base = B.Base + Sky * static_cast<double>(HighCm - 1.f) + Side * (Way * static_cast<double>(WideCm) * 0.29);
			T.Length = HighCm * 0.26f;
			T.Width = WideCm * 0.3f;
			T.Thick = 22.f;
			T.Blunt = 0.92f;
			DrawShard(Pen, T, Edge, false, 0.f);
		}
	}

	float RiseOf(float L, float Born, float Lasts)
	{
		const float K = (L - Born) / FMath::Max(Lasts, 0.01f);
		if (K <= 0.f || K >= 1.f) { return 0.f; }
		return Ease(K / 0.18f) * (1.f - BSVfxMath::SmoothStep(0.62f, 1.f, K));
	}

	/** Citadelle vivante : un pan de rempart crénelé se dresse sur l'arc du coup. */
	void StrokeWall(const FPen& Pen, const FBSFormSwing& S, float L, float Loud)
	{
		const FVector F = BSVfxMath::Flat(S.Dir);
		const int32 N = S.bFinisher ? 5 : 3;
		for (int32 I = 0; I < N; ++I)
		{
			const float T = (static_cast<float>(I) + 0.5f) / static_cast<float>(N);
			const float Order = S.bFinisher ? FMath::Abs(T - 0.5f) * 2.f : S.Side > 0.f ? T : 1.f - T;
			const FVector D = BSVfxMath::Yaw(F, FMath::Lerp(-S.HalfDeg, S.HalfDeg, T));
			FVector Foot = S.Center + D * static_cast<double>(S.ReachCm);
			Foot.Z = static_cast<double>(S.FloorZ);
			Merlon(Pen, Foot, D * -1.0, RiseOf(L, Order * 0.2f, 0.8f), S.bFinisher ? 84.f : 70.f, S.bFinisher ? 118.f : 82.f, 2.3f * Loud);
		}
	}

	/** Spectre de Demain : l'aiguille d'un cadran balaie le coup et laisse ses graduations ; une seconde aiguille la suit, en retard. */
	void StrokeHands(const FPen& Pen, const FBSFormSwing& S, float L, float Loud)
	{
		FVector F, Lat;
		SwingAxes(S, F, Lat);
		const float Half = FMath::Min(S.HalfDeg, 100.f);
		for (int32 Hand = 0; Hand < 2; ++Hand)
		{
			const float Born = 0.3f * static_cast<float>(Hand);
			const float K = (L - Born) / 0.42f;
			if (K <= 0.f || K >= 1.6f) { continue; }
			const float T = Ease(K);
			const float Fade = (1.f - BSVfxMath::SmoothStep(0.9f, 1.6f, K)) * Loud * (Hand == 0 ? 1.f : 0.75f);
			// Trois traînées raides derrière l'aiguille : un mouvement d'horloge, pas un croissant
			for (int32 I = 0; I < 4; ++I)
			{
				const float At = T - 0.1f * static_cast<float>(I) * (1.f - 0.5f * T);
				if (At < 0.f) { continue; }
				const float A = FMath::DegreesToRadians(FMath::Lerp(-Half, Half, At)) * S.Side;
				const FVector D = F * static_cast<double>(FMath::Cos(A)) + Lat * static_cast<double>(FMath::Sin(A));
				FShard P;
				P.Base = S.Center + D * 34.0;
				// La face large de l'aiguille regarde l'œil : à plat, elle ne serait qu'un trait
				const FVector W = FVector::CrossProduct(D, (P.Base + D * 90.0 - Pen.Eye).GetSafeNormal()).GetSafeNormal();
				P.X = D;
				P.Y = W;
				P.Z = FVector::CrossProduct(D, W);
				P.Length = (S.ReachCm * (Hand == 0 ? 1.06f : 0.74f) - 34.f);
				P.Width = (Hand == 0 ? 15.f : 22.f) * (1.f - 0.2f * static_cast<float>(I));
				P.Root = 0.3f;
				P.Tip = 0.72f;
				DrawShard(Pen, P, (I == 0 ? 2.f : 0.9f - 0.22f * static_cast<float>(I)) * Fade, true, 0.f);
			}
		}
		const int32 Ticks = S.bFinisher ? 11 : 8;
		for (int32 I = 0; I < Ticks; ++I)
		{
			const float T = static_cast<float>(I) / static_cast<float>(Ticks - 1);
			const float K = Blink(L, T * 0.24f, 0.72f);
			const float A = FMath::DegreesToRadians(FMath::Lerp(-Half, Half, T)) * S.Side;
			const FVector D = F * static_cast<double>(FMath::Cos(A)) + Lat * static_cast<double>(FMath::Sin(A));
			const FVector W = FVector::CrossProduct(D, (S.Center + D * static_cast<double>(S.ReachCm) - Pen.Eye).GetSafeNormal()).GetSafeNormal();
			const float Long = I % 3 == 0 ? 46.f : 26.f;
			Ray(Pen, S.Center + D * static_cast<double>(S.ReachCm * 1.02f + Long), D * -1.0, W, Long, I % 3 == 0 ? 17.f : 11.f, 2.6f * K * Loud);
		}
	}

	/** Arcaniste : le coup laisse derrière lui une rangée de cristaux taillés, dressés l'un après l'autre, reliés par un trait droit. */
	void StrokeFacets(const FPen& Pen, const FBSFormSwing& S, float L, float Loud)
	{
		FVector F, Lat;
		SwingAxes(S, F, Lat);
		const float Half = FMath::Min(S.HalfDeg, 100.f);
		const int32 Count = S.bFinisher ? 7 : 5;
		FVector Before = FVector::ZeroVector;
		for (int32 I = 0; I < Count; ++I)
		{
			const float T = static_cast<float>(I) / static_cast<float>(Count - 1);
			const float Born = 0.3f * T;
			const float A = FMath::DegreesToRadians(FMath::Lerp(-Half, Half, T)) * S.Side;
			const FVector D = F * static_cast<double>(FMath::Cos(A)) + Lat * static_cast<double>(FMath::Sin(A));
			const FVector At = S.Center + D * static_cast<double>(S.ReachCm);
			const float K = Blink(L, Born, 0.7f) * Loud;
			if (K > 0.02f)
			{
				// Cristal debout, penché vers l'extérieur du coup : deux pointes, le ventre au milieu
				const FVector X = (Sky + Lat * static_cast<double>((T - 0.5f) * 1.1f * S.Side)).GetSafeNormal();
				FShard P;
				P.X = X;
				P.Y = FVector::CrossProduct(X, (At - Pen.Eye).GetSafeNormal()).GetSafeNormal();
				P.Z = FVector::CrossProduct(X, P.Y);
				P.Length = (S.bFinisher ? 128.f : 92.f) * (I % 2 == 0 ? 1.f : 0.66f) * Ease((L - Born) / 0.14f);
				P.Width = P.Length * 0.27f;
				P.Thick = P.Width;
				P.Root = 0.12f;
				P.Base = At - X * static_cast<double>(P.Length * 0.45f);
				DrawShard(Pen, P, 2.2f * K, true, 0.f);
				if (I > 0)
				{
					const FVector W = FVector::CrossProduct(At - Before, At - Pen.Eye).GetSafeNormal();
					Ray(Pen, At, (Before - At).GetSafeNormal(), W, static_cast<float>((Before - At).Size()), 9.f, 1.7f * K);
				}
			}
			Before = At;
		}
	}

	EBSFormAnchor AnchorOf(const FString& Text, bool& bKnown)
	{
		bKnown = true;
		if (Text == TEXT("weapon")) { return EBSFormAnchor::Weapon; }
		if (Text == TEXT("crown")) { return EBSFormAnchor::Crown; }
		if (Text == TEXT("walls")) { return EBSFormAnchor::Walls; }
		if (Text == TEXT("heels")) { return EBSFormAnchor::Heels; }
		if (Text == TEXT("shoulder")) { return EBSFormAnchor::Shoulder; }
		bKnown = false;
		return EBSFormAnchor::Weapon;
	}

	float HueOf(const FLinearColor& C, float& OutSat)
	{
		const float Max = FMath::Max(C.R, FMath::Max(C.G, C.B)), Min = FMath::Min(C.R, FMath::Min(C.G, C.B));
		const float D = Max - Min;
		OutSat = Max > 1e-5f ? D / Max : 0.f;
		if (D < 1e-5f) { return 0.f; }
		const float H = Max == C.R ? (C.G - C.B) / D : Max == C.G ? 2.f + (C.B - C.R) / D : 4.f + (C.R - C.G) / D;
		return BSVfxMath::Wrap(H * 60.f, 360.f);
	}
}

bool FBSFormBook::Load(const FBSFlatJson& Json, TArray<FString>& OutErrors)
{
	using namespace BSBuildFormsDetail;
	const int32 Before = OutErrors.Num();
	Forms.Reset();
	const FString File = TEXT("formes_armes.json > ");
	const int32 Count = Json.ArrayNum(TEXT("forms"));
	for (int32 I = 0; I < Count; ++I)
	{
		const FString Root = FBSFlatJson::Key(FString(TEXT("forms")), I) + TEXT(".");
		const auto N = [&](const TCHAR* Key, float Or) { return Json.NumberOr(Root + Key, Or); };
		FBSFormDef D;
		D.Id = Json.TextOr(Root + TEXT("id"), FString());
		bool bKnown = false;
		D.Anchor = AnchorOf(Json.TextOr(Root + TEXT("anchor"), FString()), bKnown);
		if (D.Id.IsEmpty() || !bKnown) { OutErrors.Add(File + Root + TEXT("id, anchor : absent ou inconnu")); }
		D.bHeroTint = Json.BoolOr(Root + TEXT("hero_tint"), true);
		D.Color = Json.TextOr(Root + TEXT("color"), D.Color);
		D.Tint = N(TEXT("tint"), D.Tint);
		D.Steel = N(TEXT("steel"), D.Steel);
		D.OpenS = FMath::Max(N(TEXT("open_s"), D.OpenS), 0.05f);
		D.Stroke = Json.TextOr(Root + TEXT("stroke"), FString());
		D.bReplaces = Json.BoolOr(Root + TEXT("replaces"), false);
		D.StrokeS = FMath::Max(N(TEXT("stroke_s"), D.StrokeS), 0.05f);
		D.Gesture = Json.TextOr(Root + TEXT("gesture"), FString());
		D.Flight = Json.TextOr(Root + TEXT("flight"), FString());
		D.FlightS = FMath::Max(N(TEXT("flight_s"), D.FlightS), 0.05f);
		const int32 Num = Json.ArrayNum(Root + TEXT("pieces"));
		for (int32 K = 0; K < Num; ++K)
		{
			const FString Piece = FBSFlatJson::Key(Root + TEXT("pieces"), K) + TEXT(".");
			const auto P = [&](const TCHAR* Key, float Or) { return Json.NumberOr(Piece + Key, Or); };
			const auto V = [&](const TCHAR* Key)
			{
				const TArray<float> Xyz = Json.Numbers(Piece + Key);
				return Xyz.Num() == 3 ? FVector(Xyz[0], Xyz[1], Xyz[2]) : FVector::ZeroVector;
			};
			FBSFormPiece S;
			S.At = V(TEXT("at"));
			S.Step = V(TEXT("step"));
			S.Angle = P(TEXT("angle"), 0.f);
			S.Tilt = P(TEXT("tilt"), 0.f);
			S.Length = P(TEXT("length"), 0.f);
			S.Width = P(TEXT("width"), S.Width);
			S.Thick = P(TEXT("thick"), S.Thick);
			S.Bend = P(TEXT("bend"), 0.f);
			S.Blunt = P(TEXT("blunt"), 0.f);
			S.Root = P(TEXT("root"), S.Root);
			S.Tip = P(TEXT("tip"), S.Tip);
			S.bMirror = Json.BoolOr(Piece + TEXT("mirror"), false);
			S.Count = FMath::Clamp(Json.IntOr(Piece + TEXT("count"), 1), 1, 12);
			S.Fan = P(TEXT("fan"), 0.f);
			S.Grow = P(TEXT("grow"), 1.f);
			S.Delay = FMath::Clamp(P(TEXT("delay"), 0.f), 0.f, 0.9f);
			S.Edge = P(TEXT("edge"), S.Edge);
			S.bLight = Json.BoolOr(Piece + TEXT("light"), false);
			S.Drift = P(TEXT("drift"), 0.f);
			if (S.Length <= 0.f) { OutErrors.Add(File + Piece + TEXT("length : doit être positif")); }
			D.Pieces.Add(S);
		}
		if (Num == 0) { OutErrors.Add(File + Root + TEXT("pieces : liste vide")); }
		Forms.Add(D);
	}
	if (Count == 0) { OutErrors.Add(File + TEXT("forms : liste absente")); }
	return OutErrors.Num() == Before;
}

const FBSFormDef* FBSFormBook::Find(const FString& Id) const
{
	for (const FBSFormDef& D : Forms)
	{
		if (D.Id == Id) { return &D; }
	}
	return nullptr;
}

FString BSBuildForms::FormOf(const FString& SourceId)
{
	const FString Prefix = TEXT("transfo:");
	return SourceId.StartsWith(Prefix) ? SourceId.Mid(Prefix.Len(), SourceId.Len() - Prefix.Len()) : FString();
}

bool BSBuildForms::IsRiftViolet(const FLinearColor& C)
{
	float Sat = 0.f;
	const float Hue = BSBuildFormsDetail::HueOf(C, Sat);
	return Sat > 0.3f && Hue > 245.f && Hue < 312.f;
}

FBSFormPalette BSBuildForms::PaletteOf(const FBSFormDef& Def, const FBSVfxConfig& Cfg, const FString& HeroId, const FLinearColor& Own)
{
	const FBSVfxRamp& Ramp = HeroId == TEXT("severe") ? Cfg.SevereRamp : HeroId == TEXT("breche") ? Cfg.BrecheRamp : HeroId == TEXT("demain_9") ? Cfg.DemainRamp : Cfg.FantassinRamp;
	const FLinearColor White(1.f, 1.f, 1.f), Black(0.f, 0.f, 0.f);
	FBSFormPalette P;
	P.Body = Def.bHeroTint ? Ramp.Body : Own;
	P.Core = Def.bHeroTint ? Ramp.Core : BSVfxMath::Mix(Own, White, 0.7f);
	if (IsRiftViolet(P.Body)) { P.Body = IsRiftViolet(P.Core) ? Cfg.Metal : P.Core; }
	if (IsRiftViolet(P.Core)) { P.Core = BSVfxMath::Mix(P.Body, White, 0.7f); }
	P.Deep = BSVfxMath::Mix(P.Body, Black, 0.62f);
	P.Matter = BSVfxMath::Mix(FLinearColor(Def.Steel, Def.Steel * 1.02f, Def.Steel * 1.06f), P.Body, Def.Tint);
	P.Matter.A = 1.f;
	return P;
}

void BSBuildForms::Forge(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const TArray<FBSFormHold>& Holds, const FBSFormPalette& Colors)
{
	for (const FBSFormHold& H : Holds)
	{
		FBSVfxEmit E;
		E.Count = FMath::Max(22 / FMath::Max(Holds.Num(), 1), 8);
		E.Speed = 1.1f;
		E.Size = 0.9f;
		E.Life = 1.1f;
		E.Radius = 16.f;
		Sim.Burst(Cfg.Bursts.Sparks, E, H.At + H.Along * 50.0, (H.Along + FVector(0, 0, 0.6)).GetSafeNormal(), BSVfxMath::Mix(Colors.Body, Colors.Core, 0.5f));
		E.Count = 6;
		E.DelayS = 0.22f;
		Sim.Burst(Cfg.Bursts.Embers, E, H.At + H.Along * 90.0, FVector(0, 0, 1), Colors.Body);
	}
	if (Holds.Num() == 0) { return; }
	FBSVfxLight L;
	L.At = Holds[0].At + Holds[0].Along * 60.0;
	L.Color = Colors.Body;
	L.Energy = 3.2f;
	L.RangeCm = 520.f;
	L.Rise = 0.18f;
	L.Life = 0.75f;
	Sim.Add(L);
}

void BSBuildForms::Trail(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To, const FBSFormPalette& Colors)
{
	const FVector Way = To - From;
	const FVector D = BSVfxMath::Flat(Way);
	for (int32 I = 0; I < 3; ++I)
	{
		FBSVfxEmit E;
		E.Count = 5;
		E.Speed = 0.7f;
		E.Size = 0.8f;
		E.Life = 0.8f;
		E.Radius = 30.f;
		E.DelayS = 0.07f * static_cast<float>(I);
		Sim.Burst(Cfg.Bursts.Sparks, E, From + Way * (0.25 + 0.3 * I), (D * 0.5 + FVector(0, 0, 1)).GetSafeNormal(), BSVfxMath::Mix(Colors.Body, Colors.Core, 0.4f));
	}
	FBSVfxLight L;
	L.At = From + Way * 0.4 + FVector(0, 0, 60);
	L.Color = Colors.Body;
	L.Energy = 2.6f;
	L.RangeCm = 420.f;
	L.Life = 0.3f;
	Sim.Add(L);
}

bool FBSFormShow::Wear(const FBSFormDef& Def, const FBSFormPalette& Colors)
{
	for (FWorn& W : Worn)
	{
		if (W.Def.Id == Def.Id)
		{
			W.Colors = Colors; // couleurs relues : le mode daltonien a pu changer
			return false;
		}
	}
	FWorn W;
	W.Def = Def;
	W.Colors = Colors;
	Worn.Add(W);
	return true;
}

float FBSFormShow::Opened(int32 I) const
{
	return FMath::Clamp(Worn[I].Age / Worn[I].Def.OpenS, 0.f, 1.f);
}

bool FBSFormShow::Swing(const FBSFormSwing& S)
{
	// L'éveil parle d'abord ; les facettes d'une famille ne se dessinent que sans lui
	int32 Best = -1;
	for (int32 I = 0; I < Worn.Num(); ++I)
	{
		if (!Worn[I].Def.Stroke.IsEmpty() && (Best == -1 || (Worn[I].Def.bReplaces && !Worn[Best].Def.bReplaces) || (Worn[I].Def.bHeroTint && !Worn[Best].Def.bHeroTint))) { Best = I; }
	}
	if (Best == -1) { return false; }
	FStroke K;
	K.Form = Best;
	K.S = S;
	K.Life = Worn[Best].Def.StrokeS * (S.bFinisher ? 1.2f : 1.f);
	K.Seed = ++Serial;
	if (Strokes.Num() >= MaxStrokes) { Strokes.RemoveAt(0); }
	Strokes.Add(K);
	return Worn[Best].Def.bReplaces;
}

bool FBSFormShow::Cue(const FBSItemCue& Cue, FVector& OutFrom, FVector& OutTo, int32& OutForm)
{
	for (int32 I = 0; I < Worn.Num(); ++I)
	{
		if (Worn[I].Def.Gesture.IsEmpty() || !(Worn[I].Def.Gesture == Cue.Effect)) { continue; }
		OutForm = I;
		OutFrom = Cue.From * 100.0;
		OutTo = Cue.To * 100.0;
		if (Cue.Shape == EBSItemCue::Ready) { return true; } // l'arme elle-même annonce le geste
		FFlight F;
		F.Form = I;
		F.From = OutFrom;
		F.To = OutTo;
		F.Radius = Cue.Radius * 100.f;
		F.Life = Worn[I].Def.FlightS;
		F.Seed = ++Serial;
		if (Flights.Num() >= MaxFlights) { Flights.RemoveAt(0); }
		Flights.Add(F);
		if (Worn[I].Def.Anchor == EBSFormAnchor::Shoulder) { Regrow = 0.f; }
		return true;
	}
	return false;
}

void FBSFormShow::Tick(float Dt)
{
	Clock += Dt;
	Regrow += Dt;
	for (FWorn& W : Worn) { W.Age += Dt; }
	for (int32 I = Strokes.Num() - 1; I >= 0; --I)
	{
		Strokes[I].Age += Dt;
		if (Strokes[I].Age >= Strokes[I].Life) { Strokes.RemoveAt(I); }
	}
	for (int32 I = Flights.Num() - 1; I >= 0; --I)
	{
		Flights[I].Age += Dt;
		if (Flights[I].Age >= Flights[I].Life) { Flights.RemoveAt(I); }
	}
}

void FBSFormShow::Draw(const FVector& Eye, float EnergyRef, float Calm, bool bBody, FBSVfxMesh& Glow, FBSVfxMesh& Solid) const
{
	using namespace BSBuildFormsDetail;
	for (int32 Index = 0; bBody && Index < Worn.Num(); ++Index)
	{
		const FWorn& W = Worn[Index];
		const FPen Pen{Glow, Solid, Eye, EnergyRef, W.Colors};
		const float Open = Opened(Index);
		for (int32 HoldAt = 0; HoldAt < W.Holds.Num(); ++HoldAt)
		{
			const FBSFormHold& H = W.Holds[HoldAt];
			const FVector X = H.Along.GetSafeNormal();
			FVector Y = H.bFaceEye ? FVector::CrossProduct((Eye - H.At).GetSafeNormal(), X).GetSafeNormal() : (H.Side - X * FVector::DotProduct(H.Side, X)).GetSafeNormal();
			if (Y.IsNearlyZero())
			{
				FVector Unused;
				BSVfxMath::Basis(X, Y, Unused);
			}
			// Deux talons en miroir : la grande aiguille est en haut des deux côtés
			if (W.Def.Anchor == EBSFormAnchor::Heels && FVector::DotProduct(Y, H.Side) < 0.0) { Y = Y * -1.0; }
			const FVector Z = FVector::CrossProduct(X, Y);
			for (int32 PieceAt = 0; PieceAt < W.Def.Pieces.Num(); ++PieceAt)
			{
				const FBSFormPiece& P = W.Def.Pieces[PieceAt];
				for (int32 K = 0; K < P.Count; ++K)
				{
					// Chaque pièce sort à son tour, dépasse un peu sa taille, puis se pose
					const float Local = FMath::Clamp((Open - P.Delay) / FMath::Max(1.f - P.Delay - 0.25f, 0.2f), 0.f, 1.f);
					const float Pop = Local <= 0.f ? 0.f : Ease(Local) + 0.22f * FMath::Sin(PI * Local) * (1.f - Local);
					const float Heat = 1.f - BSVfxMath::SmoothStep(0.45f, 1.f, Open);
					const float Back = W.Def.Anchor == EBSFormAnchor::Shoulder ? Ease((Regrow - 0.25f - 0.12f * static_cast<float>(K)) / 0.5f) : 1.f;
					if (Pop <= 0.01f || Back <= 0.01f) { continue; }
					for (int32 Way = 0; Way < (P.bMirror ? 2 : 1); ++Way)
					{
						const double M = Way == 0 ? 1.0 : -1.0;
						const double Float = static_cast<double>(P.Drift * FMath::Sin(Clock * 2.1f + 1.7f * static_cast<float>(K) + 0.9f * static_cast<float>(PieceAt) + static_cast<float>(HoldAt)));
						const float A = FMath::DegreesToRadians(P.Angle + P.Fan * static_cast<float>(K));
						const float Tl = FMath::DegreesToRadians(P.Tilt);
						const FVector At = P.At + P.Step * static_cast<double>(K);
						FShard S;
						S.Base = H.At + (X * (At.X + Float) + Y * (At.Y * M) + Z * At.Z) * static_cast<double>(H.Scale);
						S.X = (X * static_cast<double>(FMath::Cos(A) * FMath::Cos(Tl)) + Y * (M * static_cast<double>(FMath::Sin(A) * FMath::Cos(Tl))) + Z * static_cast<double>(FMath::Sin(Tl))).GetSafeNormal();
						S.Y = (Y * (M * static_cast<double>(FMath::Cos(A))) - X * static_cast<double>(FMath::Sin(A))).GetSafeNormal();
						S.Z = FVector::CrossProduct(S.X, S.Y);
						const float Size = FMath::Pow(P.Grow, static_cast<float>(K)) * H.Scale;
						S.Length = P.Length * Size * Pop * Back;
						S.Width = P.Width * FMath::Min(Size, 1.15f) * FMath::Min(0.4f + 0.6f * Pop, 1.1f);
						S.Thick = P.Thick;
						S.Bend = P.Bend * Size * Pop;
						S.Blunt = P.Blunt;
						S.Root = P.Root;
						S.Tip = P.Tip;
						DrawShard(Pen, S, P.Edge, P.bLight, Heat);
					}
				}
			}
		}
	}
	for (const FStroke& K : Strokes)
	{
		if (!Worn.IsValidIndex(K.Form)) { continue; }
		const FWorn& W = Worn[K.Form];
		const FPen Pen{Glow, Solid, Eye, EnergyRef, W.Colors};
		const float L = FMath::Clamp(K.Age / K.Life, 0.f, 1.f);
		const float Loud = 1.f - 0.5f * Calm * BSVfxMath::SmoothStep(0.15f, 0.45f, L);
		if (W.Def.Stroke == TEXT("aube")) { StrokeDawn(Pen, K.S, L, Loud); }
		else if (W.Def.Stroke == TEXT("ailes")) { StrokeWings(Pen, K.S, L, Loud); }
		else if (W.Def.Stroke == TEXT("muraille")) { StrokeWall(Pen, K.S, L, Loud); }
		else if (W.Def.Stroke == TEXT("aiguilles")) { StrokeHands(Pen, K.S, L, Loud); }
		else if (W.Def.Stroke == TEXT("prismes")) { StrokeFacets(Pen, K.S, L, Loud); }
	}
	for (const FFlight& Q : Flights)
	{
		if (!Worn.IsValidIndex(Q.Form)) { continue; }
		const FWorn& W = Worn[Q.Form];
		const FPen Pen{Glow, Solid, Eye, EnergyRef, W.Colors};
		const float L = FMath::Clamp(Q.Age / Q.Life, 0.f, 1.f);
		const float Loud = 1.f - 0.4f * Calm;
		const FVector D = BSVfxMath::Flat(Q.To - Q.From);
		const FVector Side(-D.Y, D.X, 0.0);
		const FVector Now = Between(Q.From, Q.To, FMath::Pow(FMath::Clamp(L * 1.05f, 0.f, 1.f), 0.8f));
		if (W.Def.Flight == TEXT("soleil"))
		{
			// Un demi-soleil debout file droit devant, de face : l'aube se lève sur la ligne
			const float K = FMath::Min(L / 0.12f, 1.f) * (1.f - BSVfxMath::SmoothStep(0.75f, 1.f, L)) * Loud;
			const float R = Q.Radius * (0.9f + 0.6f * Ease(L / 0.4f));
			const FVector Heart(Now.X, Now.Y, Now.Z - 80.0);
			const auto Whole = [K](float T) { return K * (0.45f + 0.55f * FMath::Sin(PI * T)); };
			Band(Pen, Heart, Sky, Side, R * 0.72f, R, 88.f, 1.f, 3.8f, Whole);
			// Deux images en retard : il file, il ne flotte pas
			for (int32 I = 1; I <= 2; ++I)
			{
				const FVector Past = Between(Heart, FVector(Q.From.X, Q.From.Y, Heart.Z), 0.16f * static_cast<float>(I));
				Band(Pen, Past, Sky, Side, R * (0.9f - 0.12f * I), R * (0.97f - 0.12f * I), 86.f, 1.f, 1.7f - 0.5f * I, Whole);
			}
			for (int32 I = 0; I < 9; ++I)
			{
				const float A = FMath::DegreesToRadians(-80.f + 20.f * static_cast<float>(I));
				const FVector Out = Sky * static_cast<double>(FMath::Cos(A)) + Side * static_cast<double>(FMath::Sin(A));
				const FVector Wide = Side * static_cast<double>(FMath::Cos(A)) - Sky * static_cast<double>(FMath::Sin(A));
				Ray(Pen, Heart + Out * static_cast<double>(R * 1.04f), Out, Wide, R * (I % 2 == 0 ? 0.7f : 0.4f), R * 0.24f, 3.6f * K);
			}
		}
		else if (W.Def.Flight == TEXT("retour"))
		{
			// Les braises rentrent à la couronne : trois lames courbes qui se croisent, la pointe vers la reine
			for (int32 I = 0; I < 3; ++I)
			{
				const float Late = 0.12f * static_cast<float>(I);
				const float T = FMath::Clamp((L - Late) / (1.f - 0.24f), 0.f, 1.f);
				if (T <= 0.f || T >= 1.f) { continue; }
				const auto Path = [&](float V) { return Between(Q.From, Q.To, V) + Side * static_cast<double>(FMath::Sin(PI * V) * Q.Radius * (static_cast<float>(I) - 1.f) * 1.5f) + Sky * static_cast<double>(FMath::Sin(PI * V) * 45.f); };
				const FVector Nose = Path(T), Tail = Path(FMath::Max(T - 0.2f, 0.f));
				FShard P;
				P.X = (Nose - Tail).GetSafeNormal();
				if (P.X.IsNearlyZero()) { continue; }
				P.Y = FVector::CrossProduct(P.X, (Nose - Eye).GetSafeNormal()).GetSafeNormal();
				P.Z = FVector::CrossProduct(P.X, P.Y);
				P.Base = Tail;
				P.Length = static_cast<float>((Nose - Tail).Size()) + 60.f;
				P.Width = 34.f;
				P.Root = 0.15f;
				P.Bend = 16.f * (static_cast<float>(I) - 1.f);
				DrawShard(Pen, P, 2.6f * FMath::Min((1.f - T) / 0.15f, 1.f) * Loud, true, 0.f);
			}
		}
		else if (W.Def.Flight == TEXT("muraille"))
		{
			// Le rempart marche : ses pans se dressent l'un derrière l'autre jusqu'au bout de la ligne
			const float Long = static_cast<float>((Q.To - Q.From).Size());
			const int32 N = FMath::Clamp(FMath::RoundToInt(Long / 115.f), 3, 7);
			for (int32 I = 0; I < N; ++I)
			{
				const float T = (static_cast<float>(I) + 0.6f) / static_cast<float>(N);
				FVector Foot = Between(Q.From, Q.To, T);
				Foot = Foot - Sky * 90.0; // le trait part à hauteur de poitrine (BSItemGesture > ChestLift)
				Merlon(Pen, Foot, D * -1.0, RiseOf(L, 0.42f * T, 0.58f), Q.Radius * 1.75f, 58.f + 40.f * T, 2.f * Loud);
			}
		}
		else if (W.Def.Flight == TEXT("horloge"))
		{
			// Demain arrive : les deux aiguilles se referment sur la cible, comme une paire de ciseaux
			const float K = FMath::Min(L / 0.08f, 1.f) * (1.f - BSVfxMath::SmoothStep(0.55f, 1.f, L)) * Loud;
			const FVector Mid = Q.From + Sky * 95.0;
			const FVector View = (Mid - Eye).GetSafeNormal();
			const FVector Across = FVector::CrossProduct(Sky, View).GetSafeNormal();
			const FVector Rise = FVector::CrossProduct(View, Across);
			for (int32 Hand = 0; Hand < 2; ++Hand)
			{
				const float A = FMath::DegreesToRadians(FMath::Lerp(118.f, 14.f, Ease(L / 0.4f)) * (Hand == 0 ? 1.f : -1.f) + 24.f);
				FShard P;
				P.X = Rise * static_cast<double>(FMath::Cos(A)) + Across * static_cast<double>(FMath::Sin(A));
				P.Y = Across * static_cast<double>(FMath::Cos(A)) - Rise * static_cast<double>(FMath::Sin(A));
				P.Z = View;
				const float Long = Q.Radius * (Hand == 0 ? 2.1f : 1.4f);
				P.Base = Mid - P.X * static_cast<double>(Long * 0.3f);
				P.Length = Long;
				P.Width = Hand == 0 ? 24.f : 36.f;
				P.Root = 0.3f;
				P.Tip = 0.7f;
				DrawShard(Pen, P, 3.3f * K, true, 0.f);
			}
			for (int32 I = 0; I < 12; ++I)
			{
				const float A = FMath::DegreesToRadians(30.f * static_cast<float>(I));
				const FVector Out = Rise * static_cast<double>(FMath::Cos(A)) + Across * static_cast<double>(FMath::Sin(A));
				const FVector Wide = Across * static_cast<double>(FMath::Cos(A)) - Rise * static_cast<double>(FMath::Sin(A));
				const float R = Q.Radius * 1.12f;
				Ray(Pen, Mid + Out * static_cast<double>(R), Out * -1.0, Wide, I % 3 == 0 ? 62.f : 34.f, I % 3 == 0 ? 21.f : 13.f, 2.6f * K);
			}
		}
		else if (W.Def.Flight == TEXT("lances"))
		{
			// Un des prismes de l'épaule part comme une lance droite, sa traîne tendue derrière lui
			const float T = Ease(FMath::Min(L * 1.35f, 1.f));
			const float K = (1.f - BSVfxMath::SmoothStep(0.6f, 1.f, L)) * Loud;
			const FVector Tip = Between(Q.From, Q.To, T);
			FShard P;
			P.X = (Q.To - Q.From).GetSafeNormal();
			P.Y = FVector::CrossProduct(P.X, (Tip - Eye).GetSafeNormal()).GetSafeNormal();
			P.Z = FVector::CrossProduct(P.X, P.Y);
			P.Length = 120.f;
			P.Width = 30.f;
			P.Thick = 24.f;
			P.Root = 0.3f;
			P.Base = Tip - P.X * static_cast<double>(P.Length);
			if (L < 0.7f) { DrawShard(Pen, P, 3.f * K, false, 0.4f); }
			P.Base = Q.From;
			P.Length = FMath::Max(static_cast<float>((Tip - Q.From).Size()) - 60.f, 1.f);
			P.Width = 18.f * (1.f - 0.6f * L);
			P.Root = 0.1f;
			DrawShard(Pen, P, 2.1f * K, true, 0.f);
		}
	}
}
