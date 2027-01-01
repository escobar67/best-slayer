#include "Vfx/BSFormMatter.h"

namespace BSFormMatterDetail
{
	using BSFormMatter::FPen;
	using BSFormMatter::FShard;

	const FVector Sky(0, 0, 1);
	/** Trait net, sans bruit de flamme (FBSVfxMesh::UVs). */
	const FVector2D Crisp(0.0, -1.0);

	/** Un sommet de matière : place, clarté de la matière, chaleur. */
	struct FSpot
	{
		FVector P;
		float Tone = 1.f, Heat = 0.f;
	};

	FVector Out(const FVector& Way, const FVector& At, const FVector& Eye)
	{
		return FVector::CrossProduct(Way, (At - Eye).GetSafeNormal()).GetSafeNormal();
	}

	FVector Between3(const FVector& A, const FVector& B, double T) { return A + (B - A) * T; }

	/** Grain d'une pièce : d'où viennent ses UV de roche, et à quelle échelle. */
	struct FGrain
	{
		FVector O, U, V;
		/** Finesse en travers et le long : inégales, elles donnent un métal brossé. */
		float Scale = 4.f, Long = 4.f;
		FVector2D Shift;
		FVector2D At(const FVector& P) const
		{
			const FVector D = P - O;
			return FVector2D(Shift.X + FVector::DotProduct(D, U) * 0.01 * Scale, Shift.Y + FVector::DotProduct(D, V) * 0.01 * Long);
		}
	};
	FGrain GrainOf(const FShard& S, float Scale, float Long = 0.f)
	{
		FGrain G;
		G.O = S.Base;
		G.U = S.Y;
		G.V = S.X;
		G.Scale = Scale;
		G.Long = Long > 0.f ? Long : Scale;
		G.Shift = FVector2D(static_cast<double>(BSFormMatter::Roll(S.Seed, 91)), static_cast<double>(BSFormMatter::Roll(S.Seed, 92)));
		return G;
	}

	/**
	 * Reflet du ciel sur une facette : ce qui fait lire du métal ou du verre, le matériau commun étant mat. Gloss : sa force.
	 */
	float Sheen(const FPen& Pen, const FVector& At, const FVector& N, float Gloss)
	{
		const FVector V = (Pen.Eye - At).GetSafeNormal();
		const double Facing = FMath::Abs(FVector::DotProduct(N, V));
		const FVector Bounce = N * (2.0 * FVector::DotProduct(N, V)) - V;
		const float Up = BSVfxMath::SmoothStep(-0.1f, 0.95f, static_cast<float>(Bounce.Z));
		const float Rim = static_cast<float>((1.0 - Facing) * (1.0 - Facing));
		return 1.f + Gloss * (1.7f * Up * Up + 0.6f * Rim - 0.35f);
	}

	/** Une facette opaque. N : sa normale vers le dehors ; celle qui tourne le dos à l'œil n'est pas dessinée. */
	void Facet(const FPen& Pen, const FGrain& G, const FVector& N, float Gloss, const FSpot& A, const FSpot& B, const FSpot& C, const FSpot& D, bool bTri = false)
	{
		const FVector Mid = (A.P + B.P + C.P) / 3.0;
		if (FVector::DotProduct(N, Pen.Eye - Mid) <= 0.0) { return; }
		const float Shine = Sheen(Pen, Mid, N, Gloss);
		FBSVfxMesh* const Rock = Pen.Glow.Stone;
		const auto Tone = [&](const FSpot& S)
		{
			// La chaleur prend la couleur du héros, la matière froide garde la sienne
			const float Warm = BSVfxMath::SmoothStep(0.03f, 0.4f, S.Heat);
			const float K = S.Tone * Shine;
			FLinearColor Cold(Pen.C.Matter.R * K, Pen.C.Matter.G * K, Pen.C.Matter.B * K, 1.f);
			const FLinearColor Hot = BSVfxMath::Mix(Pen.C.Body, Pen.C.Core, 0.3f * BSVfxMath::SmoothStep(0.7f, 1.f, S.Heat));
			FLinearColor T = BSVfxMath::Mix(Cold, Hot, Warm);
			T.A = Rock ? FMath::Clamp(S.Heat, 0.f, 1.f) : 1.f;
			return T;
		};
		FBSVfxMesh& To = Rock ? *Rock : Pen.Solid;
		const auto Uv = [&](const FSpot& S) { FVector2D U = G.At(S.P); if (!Rock) { U.Y -= 60.0; } return U; };
		if (bTri) { To.Tri(A.P, B.P, C.P, Tone(A), Tone(B), Tone(C), Uv(A), Uv(B), Uv(C)); return; }
		To.Quad(A.P, B.P, C.P, D.P, Tone(A), Tone(B), Tone(C), Tone(D), Uv(A), Uv(B), Uv(C), Uv(D));
	}
	/** Facette dont la normale se tire des coins, tournée du côté de Side. */
	void Pane(const FPen& Pen, const FGrain& G, const FVector& Side, float Gloss, const FSpot& A, const FSpot& B, const FSpot& C, const FSpot& D)
	{
		FVector N = FVector::CrossProduct(C.P - A.P, D.P - B.P).GetSafeNormal();
		if (N.IsNearlyZero()) { return; }
		if (FVector::DotProduct(N, Side) < 0.0) { N = N * -1.0; }
		Facet(Pen, G, N, Gloss, A, B, C, D);
	}

	/** Largeur en T le long de la lame : le pied, le ventre, la pointe. */
	float Profile(const FShard& S, float T)
	{
		if (S.Tip > 0.f) { return FMath::Lerp(S.Root, 1.f, FMath::Min(T / 0.12f, 1.f)) * (1.f - FMath::Pow(FMath::Max((T - S.Tip) / FMath::Max(1.f - S.Tip, 0.05f), 0.f), 1.25f)); }
		return FMath::Lerp(S.Root, 1.f, BSVfxMath::SmoothStep(0.f, 0.3f, T)) * FMath::Pow(FMath::Max(1.f - T, 0.f), 0.6f);
	}

	/** Une pièce plate montre toujours sa belle face : inutile de bâtir son dos. */
	FShard Turned(const FPen& Pen, const FShard& In)
	{
		FShard S = In;
		if (FVector::DotProduct(S.Z, Pen.Eye - S.Base) < 0.0) { S.Z = S.Z * -1.0; }
		// Contre l'œil, la pièce s'amincit jusqu'à disparaître : une matière opaque ne peut pas fondre
		S.Width *= Pen.Near;
		S.Thick *= Pen.Near;
		return S;
	}

	/** Lame taillée en rangs et en pans ; Across : pans en travers (place, relief, chaleur, clarté). */
	struct FRib { float Y = 0.f, Z = 0.f, Heat = 0.f, Tone = 1.f; };
	constexpr int32 MaxRows = 13, MaxRibs = 7;

	struct FBlade
	{
		FSpot G[MaxRows + 1][MaxRibs];
		FVector Mid[MaxRows + 1];
		float T[MaxRows + 1];
		int32 Rows = 0, Ribs = 0;
	};

	/** Chips : creux des éclats sur les bords ; Wobble : martelage des pans ; HeatAt(T, rang) : chaleur le long de la lame. */
	template <typename FHeat>
	void Forge(const FShard& S, const FRib* Ribs, int32 Num, int32 Rows, float Chips, float Wobble, FHeat HeatAt, FBlade& B)
	{
		using BSFormMatter::Roll;
		B.Rows = Rows;
		B.Ribs = Num;
		for (int32 I = 0; I <= Rows; ++I)
		{
			const float Slip = I == 0 || I == Rows ? 0.f : (Roll(S.Seed, I) - 0.5f) * 0.55f;
			const float T = (static_cast<float>(I) + Slip) / static_cast<float>(Rows);
			B.T[I] = T;
			B.Mid[I] = S.Base + S.X * static_cast<double>(S.Length * T) + S.Y * static_cast<double>(S.Bend * T * T);
			const float W = S.Width * 0.5f * Profile(S, T), H = S.Thick * 0.5f * FMath::Min(Profile(S, T) * 1.3f, 1.f);
			const float Hot = HeatAt(T, I);
			for (int32 J = 0; J < Num; ++J)
			{
				const bool bEdge = J == 0 || J + 1 == Num;
				const float R = Roll(S.Seed, 40 + I * 9 + J);
				float Y = Ribs[J].Y, Z = Ribs[J].Z;
				// Un bord sur trois a perdu un éclat franc, les autres à peine
				if (bEdge && I > 0 && I < Rows) { Y *= 1.f - Chips * (R > 0.78f ? 1.f : 0.12f * R); }
				if (!bEdge) { Y += (R - 0.5f) * Wobble * 0.3f; Z *= 1.f + (Roll(S.Seed, 140 + I * 9 + J) - 0.5f) * Wobble; }
				FSpot& G = B.G[I][J];
				G.P = B.Mid[I] + S.Y * static_cast<double>(W * Y) + S.Z * static_cast<double>(H * Z);
				G.Tone = Ribs[J].Tone * (0.85f + 0.3f * R);
				G.Heat = FMath::Clamp(FMath::Max(Ribs[J].Heat * Hot, S.Forge * (0.95f - 0.5f * R) * (1.f - 0.35f * T)), 0.f, 1.f);
			}
		}
	}
	void Lay(const FPen& Pen, const FShard& S, const FGrain& Grain, const FBlade& B, float Gloss)
	{
		for (int32 I = 0; I < B.Rows; ++I)
		{
			for (int32 J = 0; J + 1 < B.Ribs; ++J) { Pane(Pen, Grain, S.Z, Gloss, B.G[I][J], B.G[I + 1][J], B.G[I + 1][J + 1], B.G[I][J + 1]); }
		}
	}

	/** Pièce longue à deux pans, de A à B : une branche, une flèche. */
	void Bar(const FPen& Pen, const FGrain& G, const FVector& A, const FVector& B, const FVector& Z, float Wa, float Wb, float High, float Gloss, float HeatA = 0.f, float HeatB = 0.f, float Tone = 1.f)
	{
		const FVector D = (B - A).GetSafeNormal();
		const FVector Y = FVector::CrossProduct(Z, D).GetSafeNormal();
		const FVector H = Z * static_cast<double>(High);
		const FSpot La{A + Y * static_cast<double>(Wa * 0.5f), Tone * 0.7f, HeatA * 0.4f}, Lb{B + Y * static_cast<double>(Wb * 0.5f), Tone * 0.7f, HeatB * 0.4f};
		const FSpot Ra{A - Y * static_cast<double>(Wa * 0.5f), Tone * 0.7f, HeatA * 0.4f}, Rb{B - Y * static_cast<double>(Wb * 0.5f), Tone * 0.7f, HeatB * 0.4f};
		const FSpot Ma{A + H, Tone * 1.2f, HeatA}, Mb{B + H * static_cast<double>(FMath::Min(Wb / FMath::Max(Wa, 0.1f), 1.f)), Tone * 1.2f, HeatB};
		Pane(Pen, G, Z, Gloss, La, Lb, Mb, Ma);
		Pane(Pen, G, Z, Gloss, Ma, Mb, Rb, Ra);
	}
	/** Anneau à deux pans, autour de At. */
	void Ring(const FPen& Pen, const FGrain& G, const FVector& At, const FVector& X, const FVector& Y, const FVector& Z, float R, float Wide, float High, float Gloss, float Forge)
	{
		constexpr int32 N = 12;
		const auto Spot = [&](int32 I, float Rr, float Hh, float Tone)
		{
			const float A = 2.f * PI * static_cast<float>(I % N) / static_cast<float>(N);
			return FSpot{At + (X * static_cast<double>(FMath::Cos(A)) + Y * static_cast<double>(FMath::Sin(A))) * static_cast<double>(Rr) + Z * static_cast<double>(Hh), Tone, Forge * 0.7f};
		};
		for (int32 I = 0; I < N; ++I)
		{
			Pane(Pen, G, Z, Gloss, Spot(I, R, 0.f, 0.7f), Spot(I + 1, R, 0.f, 0.7f), Spot(I + 1, R - Wide * 0.5f, High, 1.2f), Spot(I, R - Wide * 0.5f, High, 1.2f));
			Pane(Pen, G, Z, Gloss, Spot(I, R - Wide * 0.5f, High, 1.2f), Spot(I + 1, R - Wide * 0.5f, High, 1.2f), Spot(I + 1, R - Wide, 0.f, 0.6f), Spot(I, R - Wide, 0.f, 0.6f));
		}
	}

	/** Un bloc : sa face aux coins ébréchés, ses flancs, son dessus. Repère : Y en travers, X vers le haut, Z vers l'avant. */
	struct FBlock { double Y0, Y1, X0, X1, Front, Back; };
	void Lump(const FPen& Pen, const FGrain& Wall, const FShard& S, const FBlock& B, int32 Seed, float Under, bool bTop)
	{
		using BSFormMatter::Roll;
		const float Tone = 0.5f + 0.85f * Roll(Seed, 1);
		const double Ys[4] = {B.Y0, B.Y1, B.Y1, B.Y0}, Xs[4] = {B.X0, B.X0, B.X1, B.X1};
		const double Cy = (B.Y0 + B.Y1) * 0.5, Cx = (B.X0 + B.X1) * 0.5;
		const double Small = FMath::Min(B.Y1 - B.Y0, B.X1 - B.X0);
		// Aucun bloc n'est d'équerre : il tourne, il bascule, il rentre ou sort de l'alignement
		const double Spin = (Roll(Seed, 40) - 0.5) * 0.2 * FMath::Min(Small * 2.2 / FMath::Max(B.Y1 - B.Y0, 1.0), 1.0), Yawn = (Roll(Seed, 41) - 0.5) * 0.34, Nod = (Roll(Seed, 42) - 0.5) * 0.3;
		const auto At = [&](double Y, double X, double Z)
		{
			const double Dy = Y - Cy, Dx = X - Cx;
			return S.Base + S.Y * (Cy + Dy - Dx * Spin) + S.X * (Cx + Dx + Dy * Spin) + S.Z * (Z + Dy * Yawn + Dx * Nod);
		};
		// Chaque bloc vient d'un autre coin de la carrière : sa roche est tirée, tournée et agrandie à part
		FGrain G = Wall;
		G.Shift = FVector2D(static_cast<double>(Roll(Seed, 43)), static_cast<double>(Roll(Seed, 44)));
		G.Scale = G.Long = Wall.Scale * (0.7f + 0.9f * Roll(Seed, 45));
		const double Turn = 6.2832 * static_cast<double>(Roll(Seed, 46));
		G.U = S.Y * FMath::Cos(Turn) + S.X * FMath::Sin(Turn);
		G.V = S.X * FMath::Cos(Turn) - S.Y * FMath::Sin(Turn);
		FSpot Face[4], Rim[4];
		for (int32 I = 0; I < 4; ++I)
		{
			// Un coin sur trois a sauté : la cassure mange le bloc
			const float R = Roll(Seed, 10 + I);
			const bool bBroken = R > 0.68f;
			const double Cut = Small * (bBroken ? 0.3 + 0.9 * static_cast<double>(R - 0.68f) : 0.06 + 0.12 * static_cast<double>(R));
			const double Lost = bBroken ? Small * (0.1 + 0.6 * static_cast<double>(R - 0.68f)) : 0.0;
			const double Dy = Ys[I] < Cy ? 1.0 : -1.0, Dx = Xs[I] < Cx ? 1.0 : -1.0;
			const float Hot = I < 2 ? Under : 0.f;
			Face[I] = FSpot{At(Ys[I] + Dy * Cut, Xs[I] + Dx * Cut, B.Front + (Roll(Seed, 20 + I) - 0.5) * 1.6), Tone * (0.92f + 0.2f * R), Hot * 0.1f};
			Rim[I] = FSpot{At(Ys[I] + Dy * Lost, Xs[I] + Dx * Lost, B.Front - Cut * 0.75), Tone * 1.12f, FMath::Max(Hot * 0.5f, S.Forge * 0.35f * Roll(Seed, 30 + I))};
		}
		Pane(Pen, G, S.Z, 0.1f, Face[0], Face[1], Face[2], Face[3]);
		for (int32 I = 0; I < 4; ++I)
		{
			const int32 K = (I + 1) % 4;
			Pane(Pen, G, S.Z, 0.1f, Rim[I], Rim[K], Face[K], Face[I]);
		}
		// Flancs et dessus : l'épaisseur se voit, c'est un mur et pas une image
		FGrain Side = G;
		Side.U = S.Z;
		Side.V = S.X;
		for (int32 Way = 0; Way < 2; ++Way)
		{
			const int32 A = Way == 0 ? 0 : 1, C = Way == 0 ? 3 : 2;
			FSpot Da = Rim[A], Dc = Rim[C];
			Da.P = Da.P - S.Z * (B.Front - B.Back);
			Dc.P = Dc.P - S.Z * (B.Front - B.Back);
			Da.Tone = Dc.Tone = Tone * 0.8f;
			Da.Heat = Dc.Heat = 0.f;
			Pane(Pen, Side, S.Y * (Way == 0 ? -1.0 : 1.0), 0.1f, Rim[A], Rim[C], Dc, Da);
		}
		if (bTop)
		{
			FSpot Da = Rim[3], Db = Rim[2];
			Da.P = Da.P - S.Z * (B.Front - B.Back);
			Db.P = Db.P - S.Z * (B.Front - B.Back);
			Da.Heat = Db.Heat = 0.f;
			FGrain Lid = G;
			Lid.U = S.Y;
			Lid.V = S.Z;
			Pane(Pen, Lid, S.X, 0.1f, Rim[3], Rim[2], Db, Da);
		}
	}
}

float BSFormMatter::Roll(int32 Seed, int32 I)
{
	uint32 H = static_cast<uint32>(Seed) * 2654435761u + static_cast<uint32>(I) * 40503u + 2166136261u;
	H ^= H >> 15;
	H *= 2246822519u;
	H ^= H >> 13;
	H *= 3266489917u;
	H ^= H >> 16;
	return static_cast<float>(H & 0xFFFFFFu) / 16777216.f;
}

void BSFormMatter::Steel(const FPen& Pen, const FShard& In)
{
	using namespace BSFormMatterDetail;
	if (In.Length < 2.f || Pen.Near < 0.05f) { return; }
	const FShard S = Turned(Pen, In);
	const float C = FMath::Clamp(S.Core, -0.7f, 0.7f);
	const FRib Ribs[7] = {{-1.f, 0.f, 0.f, 2.1f}, {FMath::Lerp(-1.f, C - 0.13f, 0.4f), 0.85f, 0.f, 0.7f}, {C - 0.13f, 1.f, 0.05f, 1.05f}, {C, 0.25f, 1.f, 0.4f},
		{C + 0.13f, 1.f, 0.05f, 1.05f}, {FMath::Lerp(C + 0.13f, 1.f, 0.6f), 0.85f, 0.f, 0.7f}, {1.f, 0.f, 0.f, 2.1f}};
	FBlade B;
	// La lumière jaillit de la garde et meurt avant la pointe, par à-coups
	Forge(S, Ribs, 7, S.Length > 60.f ? 12 : 6, 0.2f, 0.12f, [&](float T, int32 I)
	{
		return FMath::Min(S.Light * FMath::Pow(FMath::Max(1.f - T * 1.12f, 0.f), 1.15f) * (0.45f + 0.9f * Roll(S.Seed, 300 + I)) * (T < 0.05f ? 0.6f : 1.f), 1.f);
	}, B);
	Lay(Pen, S, GrainOf(S, 34.f, 4.f), B, 2.1f);
	// Tranchant vif : un seul bord, par reflets, jamais d'un bout à l'autre
	const int32 Edge = S.Core > 0.f ? 0 : 6;
	for (int32 I = 1; I < B.Rows; ++I)
	{
		const auto Spark = [&](int32 K) { const float R = Roll(S.Seed, 330 + K); return R * R * FMath::Sin(PI * FMath::Clamp(B.T[K], 0.f, 1.f)) * 0.55f * FMath::Min(S.Light, 1.f); };
		const FVector Fore = S.Z * 0.5;
		const FVector P0 = B.G[I][Edge].P + Fore, P1 = B.G[I + 1][Edge].P + Fore;
		const double Thin = 0.07;
		const FVector Q0 = P0 + (B.G[I][Edge == 0 ? 1 : 5].P + Fore - P0) * Thin, Q1 = P1 + (B.G[I + 1][Edge == 0 ? 1 : 5].P + Fore - P1) * Thin;
		const FLinearColor A = Pen.Light(Pen.C.Core, Spark(I)), Z = Pen.Light(Pen.C.Core, I + 1 == B.Rows ? 0.f : Spark(I + 1));
		Pen.Glow.Quad(P0, P1, Q1, Q0, A, Z, BSVfxMath::WithAlpha(Z, 0.f), BSVfxMath::WithAlpha(A, 0.f), Crisp, Crisp, Crisp, Crisp);
	}
	// Souffle de lumière au bas de la gouttière
	if (S.Light > 0.3f)
	{
		const int32 Top = FMath::Max(B.Rows / 2, 1);
		const FVector Foot = B.G[0][3].P, Head = B.G[Top][3].P;
		Lick(Pen, Foot, (Head - Foot).GetSafeNormal(), static_cast<float>((Head - Foot).Size()) * (0.9f + 0.1f * FMath::Sin(Pen.Clock * 5.f + static_cast<float>(S.Seed))), S.Width * 1.1f, 0.42f * S.Light, static_cast<float>(S.Seed % 7 + 1));
	}
}

void BSFormMatter::Ember(const FPen& Given, const FShard& In)
{
	using namespace BSFormMatterDetail;
	// Le métal qui rougit est plus sombre et plus rouge que sa flamme
	FPen Pen = Given;
	Pen.C.Body = FLinearColor(Given.C.Body.R, Given.C.Body.G * 0.5f, Given.C.Body.B * 0.35f, 1.f);
	Pen.C.Core = Given.C.Body;
	FShard S = Turned(Pen, In);
	const float Left = 1.f - S.Burnt;
	S.Length *= 0.25f + 0.75f * Left;
	S.Width *= FMath::Sqrt(FMath::Max(Left, 0.f));
	if (S.Length < 2.f || S.Width < 0.6f) { return; }
	const FRib Ribs[5] = {{-1.f, 0.f, 0.06f, 1.5f}, {-0.48f, 0.75f, 0.22f, 1.1f}, {0.05f, 1.f, 0.95f, 0.6f}, {0.55f, 0.7f, 0.16f, 1.3f}, {1.f, 0.f, 0.03f, 1.8f}};
	FBlade B;
	Forge(S, Ribs, 5, S.Length > 45.f ? 9 : 6, 0.42f, 0.8f, [&](float T, int32 I)
	{
		// Le cœur brûle, la pointe a refroidi ; en se consumant, le feu remonte jusqu'à elle
		const float Cool = 1.f - BSVfxMath::SmoothStep(0.25f + 0.7f * S.Burnt, 0.85f + 0.5f * S.Burnt, T);
		const float Pulse = 0.88f + 0.12f * FMath::Sin(Pen.Clock * 3.1f + 2.f * static_cast<float>(I) + static_cast<float>(S.Seed));
		return S.Light * (0.16f + 0.66f * Cool * (0.5f + 0.75f * Roll(S.Seed, 300 + I))) * Pulse;
	}, B);
	Lay(Pen, S, GrainOf(S, 5.f, 3.2f), B, 1.1f);
	// Flammèches : elles naissent sur le bord, montent, se détachent
	const int32 Flames = FMath::RoundToInt((S.Burnt > 0.f ? 5.f : 3.f) * Pen.Density);
	for (int32 K = 0; K < Flames; ++K)
	{
		const float Life = Pen.Clock * (1.1f + 0.7f * Roll(S.Seed, 400 + K)) + Roll(S.Seed, 410 + K);
		const int32 Turn = static_cast<int32>(Life);
		const float L = Life - static_cast<float>(Turn);
		const int32 Row = 1 + static_cast<int32>(Roll(S.Seed + Turn * 31, 420 + K) * static_cast<float>(B.Rows - 2));
		const FVector Foot = B.G[Row][Roll(S.Seed + Turn, 430 + K) > 0.5f ? 1 : 3].P;
		const FVector Rise = (Sky + S.X * 0.35 + S.Y * static_cast<double>(0.5f * (Roll(S.Seed + Turn, 440 + K) - 0.5f))).GetSafeNormal();
		const float Big = (0.55f + 0.75f * Roll(S.Seed + Turn, 450 + K)) * FMath::Min(S.Width * 1.05f, 20.f);
		Lick(Given, Foot + Rise * static_cast<double>(Big * 0.3f * L), Rise, Big * (0.7f + 0.9f * L), Big * 0.42f * (1.f - 0.5f * L), 1.5f * S.Light * FMath::Sin(PI * L), static_cast<float>((S.Seed + K * 3 + Turn) % 9 + 1));
	}
}

void BSFormMatter::Hand(const FPen& Pen, const FShard& In)
{
	using namespace BSFormMatterDetail;
	if (In.Length < 4.f || Pen.Near < 0.05f) { return; }
	const FShard S = Turned(Pen, In);
	const FGrain G = GrainOf(S, 34.f, 6.f);
	constexpr float Gloss = 2.6f;
	const float H = S.Thick * 0.5f, W = S.Width, Hub = W * 0.42f, Loop = W * 0.44f, LoopAt = 0.6f;
	const float HubT = Hub / S.Length, LoopT = Loop / S.Length, Hot = S.Forge;
	const auto At = [&](float T, float Y, float Z) { return S.Base + S.X * static_cast<double>(S.Length * T) + S.Y * static_cast<double>(W * Y) + S.Z * static_cast<double>(Z); };
	Ring(Pen, G, S.Base, S.X, S.Y, S.Z, Hub, Hub * 0.6f, H, Gloss, Hot);
	Ring(Pen, G, At(LoopAt, 0.f, 0.f), S.X, S.Y, S.Z, Loop, W * 0.19f, H, Gloss, Hot);
	// Une section du corps : deux flancs en biseau, l'un au ciel, l'autre dans l'ombre, et la rainure de lumière entre eux
	const auto Part = [&](float T0, float T1, float Half0, float Half1, float Slot0, float Slot1, float Lit0, float Lit1)
	{
		for (const float Way : {-1.f, 1.f})
		{
			const float Tone = Way > 0.f ? 1.5f : 0.55f;
			const FSpot Ea{At(T0, Way * Half0, 0.f), Tone * 0.8f, Hot * 0.4f}, Eb{At(T1, Way * Half1, 0.f), Tone * 0.8f, Hot * 0.3f};
			const FSpot Ca{At(T0, Way * Slot0, H), Tone * 1.15f, Hot * 0.7f}, Cb{At(T1, Way * Slot1, H), Tone * 1.15f, Hot * 0.5f};
			Pane(Pen, G, S.Z + S.Y * static_cast<double>(0.3f * Way), Gloss, Ea, Eb, Cb, Ca);
		}
		// Le fond de la rainure est noir ; le trait de lumière y court, plein au milieu, éteint avant les bords
		const FSpot A{At(T0, -Slot0, H * 0.4f), 0.15f, 0.f}, B{At(T1, -Slot1, H * 0.4f), 0.15f, 0.f}, C{At(T1, Slot1, H * 0.4f), 0.15f, 0.f}, D{At(T0, Slot0, H * 0.4f), 0.15f, 0.f};
		Pane(Pen, G, S.Z, 0.f, A, B, C, D);
		const FLinearColor Tint = Pen.C.Body, Zero = BSVfxMath::WithAlpha(Pen.C.Body, 0.f);
		const FLinearColor La = Pen.Light(Tint, 1.7f * S.Light * Lit0), Lb = Pen.Light(Tint, 1.7f * S.Light * Lit1);
		for (const float Way : {-1.f, 1.f})
		{
			// L'arête du dehors : un fil net de la couleur du héros, franc côté ciel, à peine dit côté ombre ; le flanc entre elle et la rainure reste du métal
			const float Lit = (Way > 0.f ? 1.25f : 0.3f) * S.Light;
			const FLinearColor Ra = Pen.Light(Tint, Lit), Rb = Pen.Light(Tint, Lit * (Half1 < 0.01f ? 0.4f : 1.f));
			const float Thin = FMath::Min(0.6f / FMath::Max(W, 1.f), 0.05f) * Way;
			Pen.Glow.Quad(At(T0, Way * Half0 + Thin, 0.3f), At(T1, Way * Half1 + Thin, 0.3f), At(T1, Way * Half1 - Thin, 0.5f), At(T0, Way * Half0 - Thin, 0.5f), Ra, Rb, Rb, Ra, Crisp, Crisp, Crisp, Crisp);
			Pen.Glow.Quad(At(T0, 0.f, H + 0.4f), At(T1, 0.f, H + 0.4f), At(T1, Way * Slot1 * 1.15f, H + 0.4f), At(T0, Way * Slot0 * 1.15f, H + 0.4f), La, Lb, Zero, Zero, Crisp, Crisp, Crisp, Crisp);
		}
	};
	const float Near = HubT * 0.8f, Far = LoopAt - LoopT * 0.88f, Waist = FMath::Lerp(Near, Far, 0.35f);
	Part(Near, Waist, 0.19f, 0.34f, 0.035f, 0.055f, 1.f, 0.9f);
	Part(Waist, Far, 0.34f, 0.16f, 0.055f, 0.03f, 0.9f, 0.55f);
	const float Neck = LoopAt + LoopT * 0.88f, Belly = FMath::Lerp(Neck, 1.f, 0.28f);
	Part(Neck, Belly, 0.15f, 0.35f, 0.02f, 0.045f, 0.4f, 0.7f);
	Part(Belly, 1.f, 0.35f, 0.004f, 0.045f, 0.002f, 0.7f, 0.05f);
	// Contrepoids derrière le moyeu : du métal seul
	Bar(Pen, G, At(-HubT * 0.8f, 0.f, 0.f), At(-0.19f, 0.f, 0.f), S.Z, W * 0.2f, W * 0.52f, H, Gloss, Hot * 0.5f, 0.f);
	Bar(Pen, G, At(-0.19f, 0.f, 0.f), At(-0.25f, 0.f, 0.f), S.Z, W * 0.52f, W * 0.1f, H, Gloss);
}

void BSFormMatter::Crystal(const FPen& Pen, const FShard& In)
{
	using namespace BSFormMatterDetail;
	if (In.Length < 2.f || Pen.Near < 0.05f) { return; }
	FShard S = In;
	S.Width *= Pen.Near;
	constexpr int32 Sides = 6, Rings = 4;
	// Pied étroit, ventre bas, épaule inégale, pointe décalée : la taille d'un vrai quartz
	const float Ts[Rings] = {0.f, 0.2f, 0.66f, 1.f}, Rs[Rings] = {0.5f, 1.f, 0.78f, 0.02f};
	FVector P[Rings][Sides];
	const float Lean = (Roll(S.Seed, 5) - 0.5f) * 0.5f;
	for (int32 R = 0; R < Rings; ++R)
	{
		for (int32 I = 0; I < Sides; ++I)
		{
			const float A = 2.f * PI * (static_cast<float>(I) + 0.35f * (Roll(S.Seed, 10 + I) - 0.5f)) / Sides + 0.35f;
			const float T = Ts[R] + (R == 2 ? (Roll(S.Seed, 20 + I) - 0.5f) * 0.26f : R == 1 ? (Roll(S.Seed, 30 + I) - 0.5f) * 0.3f : 0.f);
			const float Rr = S.Width * 0.5f * Rs[R] * (0.85f + 0.3f * Roll(S.Seed, 40 + I));
			P[R][I] = S.Base + S.X * static_cast<double>(S.Length * T) + S.Y * static_cast<double>(FMath::Cos(A) * Rr + (R == 3 ? Lean * S.Width : 0.f)) + S.Z * static_cast<double>(FMath::Sin(A) * Rr);
		}
	}
	const FLinearColor Foot(Pen.C.Matter.R * 0.5f, Pen.C.Matter.G * 0.5f, Pen.C.Matter.B * 0.5f, 1.f);
	const FLinearColor Deep = BSVfxMath::Mix(Pen.C.Matter, Pen.C.Body, 0.1f), Belly = BSVfxMath::Mix(Foot, Pen.C.Body, 0.13f);
	// Six pans, six clartés : deux vifs, deux moyens, deux presque noirs, jamais voisins de même force
	const float Lits[Sides] = {1.f, 0.12f, 0.55f, 0.05f, 0.8f, 0.24f};
	const auto Lit = [&](int32 I, int32 R) { return Lits[(I + S.Seed % Sides + (R == 2 ? 2 : 0)) % Sides]; };
	// La lumière monte : rien au pied, vive à la pointe
	const auto Inner = [&](int32 R, float Pick) { const float K[Rings] = {0.f, 0.015f, 0.32f, 1.15f}; return K[R] * (0.08f + 0.92f * Pick) * S.Light + S.Forge * 0.9f * (1.f - Ts[R]); };
	const FVector Near = (Pen.Eye - S.Base).GetSafeNormal() * 0.6;
	for (int32 R = 0; R + 1 < Rings; ++R)
	{
		for (int32 I = 0; I < Sides; ++I)
		{
			const int32 K = (I + 1) % Sides;
			const FVector& A = P[R][I];
			const FVector& B = P[R + 1][I];
			const FVector& C = P[R + 1][K];
			const FVector& D = P[R][K];
			FVector N = FVector::CrossProduct(C - A, D - B).GetSafeNormal();
			const FVector Away = (A + B + C + D) * 0.25 - (S.Base + S.X * FVector::DotProduct((A + B + C + D) * 0.25 - S.Base, S.X));
			if (FVector::DotProduct(N, Away) < 0.0) { N = N * -1.0; }
			const bool bFront = FVector::DotProduct(N, Pen.Eye - A) > 0.0;
			if (!bFront && !Pen.Veil) { continue; }
			const float Pick = Lit(I, R);
			if (bFront)
			{
				// Chaque pan renvoie autre chose : l'un prend le ciel, l'autre reste noir
				const float Shine = Sheen(Pen, A, N, 1.9f) * (0.25f + 1.5f * Pick) * (Pen.Veil && R > 0 ? 0.75f : 1.f);
				const auto Tone = [&](int32 At)
				{
					// Du noir de la roche au vert profond sans marche : le pied plein et le corps translucide se fondent au ventre
					FLinearColor T = At == 0 ? Foot : At == 1 ? Belly : Deep;
					T.R *= Shine; T.G *= Shine; T.B *= Shine;
					T.A = Pen.Veil && R > 0 ? FMath::Lerp(1.15f, 0.5f, Ts[At]) : 1.f;
					return T;
				};
				// Au pied, la roche est pleine ; au-dessus, on voit au travers
				if (Pen.Veil && R > 0)
				{
					const FVector2D Full(0.5, 0.5 + 10.0 * static_cast<double>(1 + (S.Seed + I) % 7));
					Pen.Veil->Quad(A, B, C, D, Tone(R), Tone(R + 1), Tone(R + 1), Tone(R), Full, Full, Full, Full);
				}
				else { Pen.Solid.Quad(A, B, C, D, Tone(R), Tone(R + 1), Tone(R + 1), Tone(R), Crisp, Crisp, Crisp, Crisp); }
			}
			// Les pans du fond brillent au travers, plus faibles : c'est ce qui la fait lire transparente
			const float Depth = bFront ? 1.f : 0.4f;
			if (!bFront && R == 0) { continue; }
			const FLinearColor Ca = Pen.Light(Pen.C.Body, Depth * Inner(R, Pick)), Cb = Pen.Light(BSVfxMath::Mix(Pen.C.Body, Pen.C.Core, 0.25f), Depth * Inner(R + 1, Pick));
			const FLinearColor Cc = Pen.Light(Pen.C.Body, Depth * Inner(R + 1, Pick) * 0.25f), Cd = Pen.Light(Pen.C.Body, Depth * Inner(R, Pick) * 0.2f);
			const FVector Fore = bFront ? Near : FVector::ZeroVector;
			Pen.Glow.Quad(A + Fore, B + Fore, C + Fore, D + Fore, Ca, Cb, Cc, Cd, Crisp, Crisp, Crisp, Crisp);
		}
	}
	// Un seul éclat : l'arête la plus proche de l'œil, du ventre à la pointe, avec un point vif à l'épaule
	int32 Best = 0;
	double Most = -1e9;
	for (int32 I = 0; I < Sides; ++I)
	{
		const double Toward = FVector::DotProduct(P[2][I] - S.Base, Near) + 0.02 * S.Width * static_cast<double>(Lit(I, 1));
		if (Toward > Most) { Most = Toward; Best = I; }
	}
	const FVector Spots[4] = {Between3(P[1][Best], P[2][Best], 0.35), Between3(P[1][Best], P[2][Best], 0.8), P[2][Best], Between3(P[2][Best], P[3][Best], 0.75)};
	const float Force[4] = {0.f, 0.9f, 2.6f, 0.f}, Wide[4] = {0.1f, 0.45f, 1.f, 0.1f};
	for (int32 K = 0; K < 3; ++K)
	{
		const FVector Out3 = Out((Spots[K + 1] - Spots[K]).GetSafeNormal(), Spots[K], Pen.Eye) * static_cast<double>(FMath::Clamp(S.Width * 0.055f, 0.5f, 1.6f));
		const FLinearColor Ca = Pen.Light(Pen.C.Core, Force[K] * FMath::Min(S.Light, 1.5f)), Cb = Pen.Light(Pen.C.Core, Force[K + 1] * FMath::Min(S.Light, 1.5f));
		const FLinearColor Zero = BSVfxMath::WithAlpha(Pen.C.Body, 0.f);
		for (const double Way : {-1.0, 1.0})
		{
			Pen.Glow.Quad(Spots[K] + Near * 2.0, Spots[K + 1] + Near * 2.0, Spots[K + 1] + Near * 2.0 + Out3 * (Way * static_cast<double>(Wide[K + 1])), Spots[K] + Near * 2.0 + Out3 * (Way * static_cast<double>(Wide[K])), Ca, Cb, Zero, Zero, Crisp, Crisp, Crisp, Crisp);
		}
	}
}

void BSFormMatter::Masonry(const FPen& Pen, const FShard& In, float Rise, int32 Merlons)
{
	using namespace BSFormMatterDetail;
	if (Rise <= 0.02f || Pen.Near < 0.05f) { return; }
	FShard S = Turned(Pen, In);
	if (FVector::DotProduct(FVector::CrossProduct(S.Z, S.X), S.Y) < 0.0) { S.Y = S.Y * -1.0; }
	const FGrain Main = GrainOf(S, 2.2f);
	const int32 Courses = FMath::Clamp(FMath::RoundToInt(S.Length / (17.f * S.Block)), 2, 8);
	const double Front = S.Thick * 0.5, Back = -Front;
	const double CourseH = static_cast<double>(S.Length) / Courses;
	const double Joint = 1.3;
	double X = 0.0;
	for (int32 C = 0; C <= Courses; ++C)
	{
		const bool bCrown = C == Courses;
		const float Arrive = FMath::Clamp(Rise * static_cast<float>(Courses + 2) - static_cast<float>(C), 0.f, 1.f);
		if (Arrive <= 0.f) { break; }
		const double High = bCrown ? CourseH * 1.35 : CourseH * (0.68 + 0.64 * static_cast<double>(Roll(S.Seed, C)));
		// Fruit du mur : le pied est plus large ; l'assise sous les créneaux dépasse d'un doigt
		const float T = static_cast<float>(C) / static_cast<float>(Courses);
		const double Half = S.Width * 0.5 * (1.0 + 0.1 * (1.0 - static_cast<double>(T)) + (C + 1 == Courses ? 0.07 : 0.0));
		const double Shelf = C + 1 == Courses ? 2.2 : 0.0;
		const double Drop = (1.0 - static_cast<double>(Arrive)) * 14.0;
		if (bCrown)
		{
			if (Merlons <= 0) { break; }
			const double Step = 2.0 * Half / (static_cast<double>(Merlons) * 1.55 - 0.55);
			for (int32 I = 0; I < Merlons; ++I)
			{
				const int32 Seed = S.Seed + 700 + I * 13;
				// Un créneau tombé laisse le ciel dans la crête
				if (Merlons > 2 && Roll(Seed, 12) > 0.78f) { continue; }
				const double Y0 = -Half + static_cast<double>(I) * Step * 1.55 + (Roll(Seed, 6) - 0.5) * 3.0;
				// Aucun créneau n'a la hauteur du voisin ; l'un d'eux a perdu sa moitié
				const double Tall = High * (Roll(S.Seed, 60 + I) > 0.72f ? 0.5 : 0.85 + 0.35 * static_cast<double>(Roll(Seed, 3)));
				const FBlock B{Y0 + 0.6, Y0 + Step * (0.6 + 0.3 * static_cast<double>(Roll(Seed, 4))), X + Joint * 0.5 + Drop, X + Tall + Drop, Front + 1.0, FMath::Max(Front - 12.0, Back)}; // un parapet mince : de biais, le ciel passe entre deux créneaux
				Lump(Pen, Main, S, B, Seed, 0.f, true);
			}
			break;
		}
		const int32 Wide = FMath::Max(FMath::RoundToInt(2.f * static_cast<float>(Half) / (FMath::Clamp(S.Width / 4.f, 19.f, 42.f) * S.Block)), 1);
		const bool bShift = C % 2 == 1;
		const int32 Blocks = bShift ? Wide + 1 : Wide;
		double Y = -Half;
		for (int32 I = 0; I < Blocks; ++I)
		{
			const int32 Seed = S.Seed + C * 29 + I * 7 + 100;
			const double Share = bShift ? (I == 0 || I == Blocks - 1 ? 0.5 : 1.0) : 1.0;
			double Y1 = I + 1 == Blocks ? Half : Y + 2.0 * Half * Share / Wide * (0.55 + 0.9 * static_cast<double>(Roll(Seed, 2)));
			Y1 = FMath::Min(Y1, Half);
			// Le noyau, en retrait : le sombre des joints et des trous
			const auto Deep = [&](double Yy, double Xx) { return FSpot{S.Base + S.Y * Yy + S.X * Xx + S.Z * (Front - 7.0), 0.3f, S.Forge * 0.8f}; };
			const double Full = High + Drop + (C + 1 == Courses ? -1.0 : 1.5); // il chevauche l'assise suivante : aucun jour dans les joints
			// Quelques blocs manquent : un trou dans le mur
			const bool bGone = C > 0 && C + 1 < Courses && Roll(Seed, 12) > 0.88f;
			Pane(Pen, Main, S.Z, 0.f, Deep(Y, X + Drop), Deep(Y1, X + Drop), Deep(Y1, X + Full), Deep(Y, X + Full));
			if (Y1 - Y > 4.0 && !bGone)
			{
				// Quelques joints seulement laissent sortir la lumière, plus souvent au pied
				const float Hot = Roll(Seed, 7) > 0.66f + 0.2f * T ? S.Light * (0.6f + 0.4f * Roll(Seed, 8)) : 0.f;
				const FBlock B{Y + Joint * 0.5, Y1 - Joint * 0.5, X + Joint * 0.5 + Drop, X + High - Joint * 0.5 + Drop, Front + Shelf + 7.0 * static_cast<double>(Roll(Seed, 5)) - 2.5, Back};
				Lump(Pen, Main, S, B, Seed, Hot, C + 1 == Courses);
				if (Hot > 0.f)
				{
					const auto At = [&](double Yy, double Xx) { return S.Base + S.Y * Yy + S.X * Xx + S.Z * (Front - 1.6); };
					const double Mid = FMath::Lerp(static_cast<float>(Y), static_cast<float>(Y1), 0.3f + 0.4f * Roll(Seed, 9)), Low = X - Joint * 0.6, Top = X + Joint * 0.9;
					const FSpot A{At(Y, Low), 0.3f, 0.f}, A1{At(Y, Top), 0.3f, 0.f}, M{At(Mid, Low), 1.f, Hot}, M1{At(Mid, Top), 1.f, Hot}, E{At(Y1, Low), 0.3f, 0.1f}, E1{At(Y1, Top), 0.3f, 0.1f};
					Pane(Pen, Main, S.Z, 0.f, A, M, M1, A1);
					Pane(Pen, Main, S.Z, 0.f, M, E, E1, M1);
				}
			}
			Y = Y1;
			if (Y >= Half - 1.0) { break; }
		}
		X += High;
	}
}

void BSFormMatter::Slash(const FPen& Pen, const TArray<FSlashPoint>& Path, const FLinearColor& Head, const FLinearColor& Tail, float LineCm, float Energy, int32 Seed)
{
	using namespace BSFormMatterDetail;
	const int32 N = Path.Num() - 1;
	const double Cell = 10.0 * static_cast<double>(Seed % 8 + 1);
	for (int32 I = 0; I < N; ++I)
	{
		const FSlashPoint* const E[2] = {&Path[I], &Path[I + 1]};
		if (E[0]->Show <= 0.01f && E[1]->Show <= 0.01f) { continue; }
		FVector Edge[2], Fine[2], Mid[2], Far[2];
		FLinearColor Ch[2], Cmid[2], Cz[2], Cl[2];
		double V[2];
		for (int32 K = 0; K < 2; ++K)
		{
			const FVector B = E[K]->Back;
			const double Long = FMath::Max(B.Size(), 0.01);
			const FVector D = B / Long;
			// Le fil respire : par endroits il perce, par endroits il manque
			const float R = Roll(Seed, 500 + (I + K) / 2);
			const float Show = E[K]->Show * Energy;
			Edge[K] = E[K]->P - D * 0.8;
			Fine[K] = E[K]->P + D * static_cast<double>(LineCm);
			Mid[K] = E[K]->P + D * FMath::Max(Long * 0.3, static_cast<double>(LineCm));
			Far[K] = E[K]->P + B * static_cast<double>(0.75f + 0.5f * Roll(Seed, 540 + I + K));
			Ch[K] = Pen.Light(BSVfxMath::Mix(Tail, Head, 0.25f + 0.5f * R), Show * (0.12f + 0.75f * R * R));
			Cl[K] = Pen.Light(BSVfxMath::Mix(Head, Tail, 0.8f), Show * 0.13f);
			Cmid[K] = Pen.Light(Tail, Show * 0.075f);
			Cz[K] = BSVfxMath::WithAlpha(Tail, 0.f);
			V[K] = Cell + static_cast<double>(I + K) / N * 7.0;
		}
		Pen.Glow.Quad(Edge[0], Edge[1], Fine[1], Fine[0], Ch[0], Ch[1], Cl[1], Cl[0], Crisp, Crisp, Crisp, Crisp);
		Pen.Glow.Quad(Fine[0], Fine[1], Mid[1], Mid[0], Cl[0], Cl[1], Cmid[1], Cmid[0], FVector2D(0.1, V[0]), FVector2D(0.1, V[1]), FVector2D(0.35, V[1]), FVector2D(0.35, V[0]));
		Pen.Glow.Quad(Mid[0], Mid[1], Far[1], Far[0], Cmid[0], Cmid[1], Cz[1], Cz[0], FVector2D(0.35, V[0]), FVector2D(0.35, V[1]), FVector2D(1.0, V[1]), FVector2D(1.0, V[0]));
	}
}

void BSFormMatter::Ray(const FPen& Pen, const FVector& A, const FVector& Dir, float Length, float WidthCm, float Energy)
{
	using namespace BSFormMatterDetail;
	if (Length < 1.f || Energy <= 0.01f) { return; }
	const FVector W = Out(Dir, A, Pen.Eye) * static_cast<double>(WidthCm * 0.5f);
	const FVector Tip = A + Dir * static_cast<double>(Length), Mid = A + Dir * static_cast<double>(Length * 0.38f);
	const FLinearColor Zero = BSVfxMath::WithAlpha(Pen.C.Body, 0.f), Foot = Pen.Light(BSVfxMath::Mix(Pen.C.Body, Pen.C.Core, 0.5f), Energy), Half = Pen.Light(Pen.C.Body, Energy * 0.4f);
	for (const double Way : {-1.0, 1.0})
	{
		Pen.Glow.Quad(A + W * Way, Mid + W * (0.55 * Way), Mid, A, Zero, Zero, Half, Foot, Crisp, Crisp, Crisp, Crisp);
		Pen.Glow.Tri(Mid + W * (0.55 * Way), Tip, Mid, Zero, Zero, Half, Crisp, Crisp, Crisp);
	}
}

void BSFormMatter::Lick(const FPen& Pen, const FVector& A, const FVector& Dir, float Length, float WidthCm, float Energy, float Seed)
{
	using namespace BSFormMatterDetail;
	if (Length < 1.f || Energy <= 0.01f) { return; }
	const FVector W = Out(Dir, A, Pen.Eye) * static_cast<double>(WidthCm * 0.5f);
	const FVector Mid = A + Dir * static_cast<double>(Length * 0.4f), Tip = A + Dir * static_cast<double>(Length);
	const double V = 10.0 * static_cast<double>(Seed);
	const FLinearColor Hot = Pen.Light(BSVfxMath::Mix(Pen.C.Body, Pen.C.Core, 0.3f), Energy), Mild = Pen.Light(Pen.C.Body, Energy * 0.7f), Zero = BSVfxMath::WithAlpha(Pen.C.Deep, 0.f);
	Pen.Glow.Quad(A + W * 0.6, Mid + W, Mid - W, A - W * 0.6, Hot, Mild, Mild, Hot, FVector2D(1.0, V), FVector2D(1.0, V + 0.4), FVector2D(-1.0, V + 0.4), FVector2D(-1.0, V));
	Pen.Glow.Tri(Mid + W, Tip, Mid - W, Mild, Zero, Mild, FVector2D(1.0, V + 0.4), FVector2D(0.0, V + 1.0), FVector2D(-1.0, V + 0.4));
}
