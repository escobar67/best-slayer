#include "Enemies/BSEnemyFx.h"

#include "Enemies/BSEnemySpecialBrains.h"
#include "Enemies/BSLateAttack.h"
#include "Vfx/BSVfxConfig.h"
#include "Vfx/BSVfxSim.h"

namespace BSEnemyFxDetail
{
	const FVector UpAxis(0, 0, 1);
	/** V < 0 : forme nette, sans bruit. */
	constexpr float Crisp = -1.f;
	constexpr float Pi2 = 6.2831853f;

	FVector2D Uv(float Across, float Along, int32 Seed)
	{
		return FVector2D(Across, FMath::Clamp(Along, 0.f, 0.999f) + 10.f * static_cast<float>(1 + Seed % 8));
	}

	FLinearColor Lit(const FLinearColor& C, float Energy, float Ref) { return BSVfxMath::WithAlpha(C, Energy / FMath::Max(Ref, 0.01f)); }

	FBSVfxEmit Emit(float Count, float Speed = 1.f, float Size = 1.f, float Life = 1.f, float RadiusCm = 0.f, float Alpha = 1.f, float DelayS = 0.f)
	{
		FBSVfxEmit E;
		E.Count = FMath::Max(FMath::RoundToInt(Count), 1);
		E.Speed = Speed;
		E.Size = Size;
		E.Life = Life;
		E.Radius = RadiusCm;
		E.Alpha = Alpha;
		E.DelayS = DelayS;
		return E;
	}

	FBSVfxBurst Open(const FBSVfxBurst& Base, float Deg)
	{
		FBSVfxBurst B = Base;
		B.SpreadDeg = Deg;
		return B;
	}

	void Lamp(FBSVfxSim& Sim, const FVector& At, const FLinearColor& Color, float Energy, float RangeCm, float LifeS, float DelayS = 0.f)
	{
		FBSVfxLight L;
		L.At = At;
		L.Color = Color;
		L.Energy = Energy;
		L.RangeCm = RangeCm;
		L.Life = LifeS;
		L.Rise = 0.03f;
		L.DelayS = DelayS;
		Sim.Add(L);
	}

	/** Ruban de A à B tourné vers la caméra. Ra, Rb : demi-largeurs ; Seed < 0 : bords doux sans bruit. */
	void Ribbon(FBSVfxMesh& M, const FVector& A, const FVector& B, float Ra, float Rb, const FVector& Camera, const FLinearColor& Ca, const FLinearColor& Cb,
		int32 Seed, float Va = 0.f, float Vb = 1.f)
	{
		const FVector Axis = (B - A).GetSafeNormal();
		const FVector Side = FVector::CrossProduct(Axis, Camera - (A + B) * 0.5).GetSafeNormal();
		if (Seed >= 0)
		{
			M.Quad(A - Side * Ra, A + Side * Ra, B + Side * Rb, B - Side * Rb, Ca, Ca, Cb, Cb,
				Uv(-1.f, Va, Seed), Uv(1.f, Va, Seed), Uv(1.f, Vb, Seed), Uv(-1.f, Vb, Seed));
			return;
		}
		// Sans bruit, le dégradé vient des couleurs : clair au centre, éteint aux bords
		const FLinearColor Za = BSVfxMath::WithAlpha(Ca, 0.f), Zb = BSVfxMath::WithAlpha(Cb, 0.f);
		const FVector2D T(0.0, Crisp);
		M.Quad(A - Side * Ra, A, B, B - Side * Rb, Za, Ca, Cb, Zb, T, T, T, T);
		M.Quad(A, A + Side * Ra, B + Side * Rb, B, Ca, Za, Zb, Cb, T, T, T, T);
	}

	/** Rideau debout de A à B : braise au pied, déchirée vers le haut. */
	void Curtain(FBSVfxMesh& M, const FVector& A, const FVector& B, float Ha, float Hb, const FLinearColor& Ca, const FLinearColor& Cb, int32 Seed, float Va, float Vb)
	{
		// Le pied est au centre du bruit (U = 0), le haut sur son bord (U = 1)
		M.Quad(A, B, B + UpAxis * Hb, A + UpAxis * Ha, Ca, Cb, BSVfxMath::WithAlpha(Cb, 0.f), BSVfxMath::WithAlpha(Ca, 0.f),
			Uv(0.f, Va, Seed), Uv(0.f, Vb, Seed), Uv(1.f, Vb, Seed), Uv(1.f, Va, Seed));
	}

	/** Écart de hauteur au-delà duquel un morceau d'annonce est recoupé, et nombre de coupes en deux. */
	constexpr float SplitCm = 12.f;
	constexpr int32 SplitMax = 4;

	/** Trop raide pour être du sol (plus de 50°) : c'est la face d'une marche, on n'y dessine rien. */
	bool IsCliff(const FVector& A, const FVector& B)
	{
		const double Dz = FMath::Abs(A.Z - B.Z);
		return Dz > SplitCm * 0.5 && Dz > 1.2 * FVector(A.X - B.X, A.Y - B.Y, 0.0).Size();
	}

	/** Trace un trait posé au sol, de T0 à T1 : recoupé près des marches, coupé net à leur bord. Point(T) ; Draw(A, B, Ta, Tb). */
	template <typename FPoint, typename FDraw>
	void Trace(const FPoint& Point, float T0, float T1, const FDraw& Draw, int32 Depth = 0)
	{
		const FVector A = Point(T0), B = Point(T1);
		if (FMath::Abs(A.Z - B.Z) > SplitCm && Depth < SplitMax)
		{
			const float M = (T0 + T1) * 0.5f;
			Trace(Point, T0, M, Draw, Depth + 1);
			Trace(Point, M, T1, Draw, Depth + 1);
			return;
		}
		if (!IsCliff(A, B))
		{
			Draw(A, B, T0, T1);
		}
	}

	/** Même règle pour un pan de sol (U, V de 0 à 1), coins déjà lus. Point(U, V) ; Draw(A, B, C, D, U0, V0, U1, V1). */
	template <typename FPoint, typename FDraw>
	void Pave(const FPoint& Point, const FVector& A, const FVector& B, const FVector& C, const FVector& D, float U0, float V0, float U1, float V1, const FDraw& Draw,
		int32 Depth = 0)
	{
		const double Top = FMath::Max(FMath::Max(A.Z, B.Z), FMath::Max(C.Z, D.Z)), Low = FMath::Min(FMath::Min(A.Z, B.Z), FMath::Min(C.Z, D.Z));
		if (Top - Low > SplitCm && Depth < SplitMax)
		{
			const float Um = (U0 + U1) * 0.5f, Vm = (V0 + V1) * 0.5f;
			const FVector M = Point(Um, Vm), Ab = Point(Um, V0), Cd = Point(Um, V1), Ad = Point(U0, Vm), Bc = Point(U1, Vm);
			// Une rampe régulière se dessine d'un seul tenant : seules les marches sont recoupées
			auto IsMid = [](const FVector& P, const FVector& Q, const FVector& R) { return FMath::Abs((P.Z + Q.Z) * 0.5 - R.Z) < 2.0; };
			if (!(IsMid(A, B, Ab) && IsMid(C, D, Cd) && IsMid(A, D, Ad) && IsMid(B, C, Bc) && IsMid(A, C, M)))
			{
				Pave(Point, A, Ab, M, Ad, U0, V0, Um, Vm, Draw, Depth + 1);
				Pave(Point, Ab, B, Bc, M, Um, V0, U1, Vm, Draw, Depth + 1);
				Pave(Point, Ad, M, Cd, D, U0, Vm, Um, V1, Draw, Depth + 1);
				Pave(Point, M, Bc, C, Cd, Um, Vm, U1, V1, Draw, Depth + 1);
				return;
			}
		}
		if (!IsCliff(A, B) && !IsCliff(B, C) && !IsCliff(C, D) && !IsCliff(D, A) && !IsCliff(A, C))
		{
			Draw(A, B, C, D, U0, V0, U1, V1);
		}
	}

	template <typename FPoint, typename FDraw>
	void Pave(const FPoint& Point, float U0, float V0, float U1, float V1, const FDraw& Draw)
	{
		Pave(Point, Point(U0, V0), Point(U1, V0), Point(U1, V1), Point(U0, V1), U0, V0, U1, V1, Draw);
	}

	FVector Between(const FVector& A, const FVector& B, float K) { return A + (B - A) * static_cast<double>(K); }
	FVector2D Between(const FVector2D& A, const FVector2D& B, float K)
	{
		return FVector2D(A.X + (B.X - A.X) * static_cast<double>(K), A.Y + (B.Y - A.Y) * static_cast<double>(K));
	}

	/** Trait au sol, épais de Half × 2, net et doux aux bords. */
	void GroundLine(FBSVfxMesh& M, const FVector& A, const FVector& B, float HalfA, float HalfB, const FLinearColor& Ca, const FLinearColor& Cb)
	{
		const FVector Dir = BSVfxMath::Flat(B - A);
		const FVector Side(-Dir.Y, Dir.X, 0.0);
		const FLinearColor Za = BSVfxMath::WithAlpha(Ca, 0.f), Zb = BSVfxMath::WithAlpha(Cb, 0.f);
		const FVector2D T(0.0, Crisp);
		M.Quad(A - Side * HalfA, A, B, B - Side * HalfB, Za, Ca, Cb, Zb, T, T, T, T);
		M.Quad(A, A + Side * HalfA, B + Side * HalfB, B, Ca, Za, Zb, Cb, T, T, T, T);
	}

	/** Écart latéral de la crevasse (−1 à 1) au point I de son tracé : brisée, jamais une ligne droite. */
	float Jag(int32 Seed, int32 I)
	{
		return FMath::Clamp((BSVfxMath::Hash(Seed * 31 + I, 5) - 0.5f) * 1.4f * ((I % 2) == 0 ? 1.f : -0.7f) + 0.3f * FMath::Sin(static_cast<float>(I + Seed) * 1.7f), -1.f, 1.f);
	}

	/** Axe de la crevasse à T (0 à 1) de sa longueur, en travers (cm) ; les bouts restent au milieu du couloir. */
	float AxisAt(const FBSFissure& Zone, int32 Seed, float T, float Amp)
	{
		constexpr float Points = 11.f;
		const float F = FMath::Clamp(T, 0.f, 1.f) * Points;
		const int32 I = FMath::Min(FMath::FloorToInt(F), 10);
		const float K = F - static_cast<float>(I);
		const float Pinch = FMath::Min(1.f, 5.f * FMath::Min(T, 1.f - T) + 0.1f);
		return 2.f * Zone.HalfWidthCm * Amp * Pinch * FMath::Lerp(Jag(Seed, I), Jag(Seed, I + 1), K);
	}

	/** Chaleur : 1 jusqu'au bout du front, puis elle tombe avec la brûlure. */
	float HeatOf(const FBSFissure& Zone)
	{
		const float Since = Zone.Age - Zone.Telegraph;
		return Since <= Zone.Rush ? 1.f : FMath::Clamp(1.f - (Since - Zone.Rush) / FMath::Max(Zone.BurnTime, 0.01f), 0.f, 1.f);
	}

	/** Part de l'annonce déjà passée. */
	float WarnOf(const FBSFissure& Zone) { return FMath::Clamp(Zone.Age / FMath::Max(Zone.Telegraph, 0.01f), 0.f, 1.f); }
}

void FBSFloorPatch::Open(const FVector& Centre, float ReachCm, const FProbe& InProbe)
{
	Middle = Centre;
	Probe = InProbe;
	const int32 Half = FMath::CeilToInt(ReachCm / CellCm) + 1;
	Side = 2 * Half + 1;
	Corner = Centre - FVector(1.0, 1.0, 0.0) * static_cast<double>(static_cast<float>(Half) * CellCm);
	Heights.Reset();
	Known.Reset();
	FineStart.Reset();
	FineHeights.Reset();
	FineKnown.Reset();
	for (int32 I = 0; I < Side * Side; ++I)
	{
		Heights.Add(0.f);
		Known.Add(0);
		FineStart.Add(-1);
	}
}

bool FBSFloorPatch::IsAround(const FVector& Centre) const
{
	return Side > 0 && (Centre - Middle).Size() < static_cast<double>(CellCm * 0.5f);
}

float FBSFloorPatch::Read(const FVector& At) const
{
	float Found = 0.f;
	return Probe && Probe(At, Found) ? Found : static_cast<float>(Middle.Z);
}

float FBSFloorPatch::Node(int32 X, int32 Y) const
{
	const int32 I = Y * Side + X;
	if (!Known[I])
	{
		Known[I] = 1;
		Heights[I] = Read(Corner + FVector(static_cast<double>(X), static_cast<double>(Y), 0.0) * static_cast<double>(CellCm));
	}
	return Heights[I];
}

float FBSFloorPatch::FineNode(int32 Cell, int32 X, int32 Y, int32 I, int32 J) const
{
	const int32 At = FineStart[Cell] + J * (FineSteps + 1) + I;
	if (!FineKnown[At])
	{
		FineKnown[At] = 1;
		FineHeights[At] = Read(Corner + FVector(static_cast<double>(X), static_cast<double>(Y), 0.0) * static_cast<double>(CellCm)
			+ FVector(static_cast<double>(I), static_cast<double>(J), 0.0) * static_cast<double>(FineCm));
	}
	return FineHeights[At];
}

float FBSFloorPatch::Z(const FVector& At) const
{
	if (Side < 2)
	{
		return static_cast<float>(At.Z);
	}
	const float Fx = FMath::Clamp(static_cast<float>(At.X - Corner.X) / CellCm, 0.f, static_cast<float>(Side - 1));
	const float Fy = FMath::Clamp(static_cast<float>(At.Y - Corner.Y) / CellCm, 0.f, static_cast<float>(Side - 1));
	const int32 X = FMath::Min(FMath::FloorToInt(Fx), Side - 2), Y = FMath::Min(FMath::FloorToInt(Fy), Side - 2);
	const float A = Node(X, Y), B = Node(X + 1, Y), C = Node(X, Y + 1), D = Node(X + 1, Y + 1);
	const float Top = FMath::Max(FMath::Max(A, B), FMath::Max(C, D)), Low = FMath::Min(FMath::Min(A, B), FMath::Min(C, D));
	const float Kx = Fx - static_cast<float>(X), Ky = Fy - static_cast<float>(Y);
	if (Top - Low > RoughCm)
	{
		const int32 Cell = Y * Side + X;
		if (FineStart[Cell] < 0)
		{
			FineStart[Cell] = FineHeights.Num();
			for (int32 I = 0; I < (FineSteps + 1) * (FineSteps + 1); ++I)
			{
				FineHeights.Add(0.f);
				FineKnown.Add(0);
			}
		}
		const float Gx = Kx * FineSteps, Gy = Ky * FineSteps;
		const int32 I = FMath::Min(FMath::FloorToInt(Gx), FineSteps - 1), J = FMath::Min(FMath::FloorToInt(Gy), FineSteps - 1);
		const float Lx = Gx - static_cast<float>(I), Ly = Gy - static_cast<float>(J);
		const float Fa = FineNode(Cell, X, Y, I, J), Fb = FineNode(Cell, X, Y, I + 1, J), Fc = FineNode(Cell, X, Y, I, J + 1), Fd = FineNode(Cell, X, Y, I + 1, J + 1);
		if (FMath::Max(FMath::Max(Fa, Fb), FMath::Max(Fc, Fd)) - FMath::Min(FMath::Min(Fa, Fb), FMath::Min(Fc, Fd)) > RoughCm)
		{
			// Le bord de la marche passe ici : la hauteur du point lu le plus proche, jamais un entre-deux
			return Lx < 0.5f ? (Ly < 0.5f ? Fa : Fc) : (Ly < 0.5f ? Fb : Fd);
		}
		return FMath::Lerp(FMath::Lerp(Fa, Fb, Lx), FMath::Lerp(Fc, Fd, Lx), Ly);
	}
	return FMath::Lerp(FMath::Lerp(A, B, Kx), FMath::Lerp(C, D, Kx), Ky);
}

namespace BSEnemyFx
{
	using namespace BSEnemyFxDetail;

	// --- Tank --------------------------------------------------------------------------------------------------------

	FConeShare ShareCones(const TArray<FConeOmen>& Cones, int32 Self)
	{
		auto Meets = [&Cones, Self](int32 I)
		{
			const FConeOmen& A = Cones[Self];
			const FConeOmen& B = Cones[I];
			return (A.Feet + A.Fwd * (A.ReachCm * 0.6f) - B.Feet - B.Fwd * (B.ReachCm * 0.6f)).Size() < static_cast<double>(0.5f * (A.ReachCm + B.ReachCm));
		};
		float First = Cones[Self].LeftS;
		for (int32 I = 0; I < Cones.Num(); ++I)
		{
			if (I != Self && Meets(I)) { First = FMath::Min(First, Cones[I].LeftS); }
		}
		auto Lead = [First](const FConeOmen& Cone) { return 1.f - 0.75f * FMath::Clamp((Cone.LeftS - First) / 0.15f, 0.f, 1.f); };
		float Sum = 0.f;
		for (int32 I = 0; I < Cones.Num(); ++I)
		{
			if (I == Self || Meets(I)) { Sum += Lead(Cones[I]); }
		}
		FConeShare Share;
		Share.Front = Lead(Cones[Self]);
		Share.Veil = Share.Front / FMath::Max(Sum, 1.f);
		return Share;
	}

	void SlamCone(FBSVfxMesh& Glow, const FBSFloorPatch& Floor, const FVector& Feet, const FVector& Fwd, float ReachCm, float HalfDeg, float Progress, float TimeS,
		const FLinearColor& Color, float Ref, const FConeShare& Share)
	{
		const float K = FMath::Clamp(Progress, 0.f, 1.f);
		const float Beat = 0.85f + 0.15f * FMath::Sin(TimeS * (10.f + 16.f * K));
		auto On = [&](const FVector& Dir, float R) { return Floor.On(Feet + Dir * R, 3.f); };
		// Le front reste rouge « corps à corps » : à peine réchauffé, jamais pêche ni blanc
		const FLinearColor Hot = BSVfxMath::Mix(Color, FLinearColor(1.f, 0.35f, 0.12f), 0.06f);
		constexpr int32 Slices = 14;
		constexpr int32 Rings = 6;
		auto Ray = [&](int32 I) { return BSVfxMath::Yaw(Fwd, HalfDeg * (2.f * static_cast<float>(I) / Slices - 1.f)); };

		const float Front = ReachCm * K;
		// La limite reste lisible même quand un autre coup part avant : elle dit où ne pas être
		const float Limit = FMath::Lerp(0.5f, 1.f, Share.Front);
		// Voile : toute la zone d'emblée, à peine ; la part remplie, franche et mouvante. Un seul voile porte les deux
		const float Veil = 0.045f * FMath::Lerp(0.6f, 1.f, Share.Veil), Full = Veil + (0.16f + 0.16f * K) * Beat * Share.Veil;
		for (int32 I = 0; I < Slices; ++I)
		{
			const FVector D0 = Ray(I), D1 = Ray(I + 1);
			for (int32 J = 0; J < Rings; ++J)
			{
				// U : d'un rayon à l'autre ; V : du Tank vers le bord. Plus dense vers le bord : le pied du Tank reste lisible
				const float R0 = ReachCm * static_cast<float>(J) / Rings, R1 = ReachCm * static_cast<float>(J + 1) / Rings;
				auto Tex = [&](float U, float R) { return Between(Uv(0.25f, R / ReachCm, I), Uv(0.25f, R / ReachCm, I + 1), U); };
				auto Piece = [&](const FVector& A, const FVector& B, const FVector& C, const FVector& D, float U0, float U1, float Ra, float Rb, float Energy)
				{
					const FLinearColor Ca = Lit(Color, Energy * (0.35f + 0.65f * Ra / ReachCm), Ref), Cb = Lit(Color, Energy * (0.35f + 0.65f * Rb / ReachCm), Ref);
					Glow.Quad(A, B, C, D, Ca, Ca, Cb, Cb, Tex(U0, Ra), Tex(U1, Ra), Tex(U1, Rb), Tex(U0, Rb));
				};
				Pave([&](float U, float V) { return On(Between(D0, D1, U), FMath::Lerp(R0, R1, V)); }, 0.f, 0.f, 1.f, 1.f,
					[&](const FVector& A, const FVector& B, const FVector& C, const FVector& D, float U0, float V0, float U1, float V1)
					{
						const float Ra = FMath::Lerp(R0, R1, V0), Rb = FMath::Lerp(R0, R1, V1);
						if (Front > Ra + 0.5f && Front < Rb - 0.5f)
						{
							// Le front passe ici : le pan est partagé exactement sous lui
							const float Cut = (Front - Ra) / (Rb - Ra);
							const FVector Ad = Between(A, D, Cut), Bc = Between(B, C, Cut);
							Piece(A, B, Bc, Ad, U0, U1, Ra, Front, Full);
							Piece(Ad, Bc, C, D, U0, U1, Front, Rb, Veil);
							return;
						}
						Piece(A, B, C, D, U0, U1, Ra, Rb, Front >= Rb - 0.5f ? Full : Veil);
					});
			}
			// Front qui avance : braises debout, plus hautes à l'approche du coup
			if (Front > 12.f)
			{
				const FLinearColor C = Lit(Hot, (0.42f + 0.3f * K) * Beat * Share.Front, Ref);
				const float V0 = static_cast<float>(I) / Slices, V1 = static_cast<float>(I + 1) / Slices;
				Trace([&](float T) { return On(Between(D0, D1, T), Front); }, 0.f, 1.f, [&](const FVector& A, const FVector& B, float Ta, float Tb)
				{
					Curtain(Glow, A, B, 14.f + 26.f * K, 14.f + 26.f * K, C, C, 3, FMath::Lerp(V0, V1, Ta), FMath::Lerp(V0, V1, Tb));
					GroundLine(Glow, A, B, 5.f, 5.f, C, C);
				});
			}
			// Limite exacte de la portée
			const FLinearColor Edge = Lit(Color, (0.45f + 0.3f * K) * Limit, Ref);
			Trace([&](float T) { return On(Between(D0, D1, T), ReachCm); }, 0.f, 1.f,
				[&](const FVector& A, const FVector& B, float, float) { GroundLine(Glow, A, B, 3.5f, 3.5f, Edge, Edge); });
		}
		for (int32 S = -1; S <= 1; S += 2)
		{
			const FVector D = BSVfxMath::Yaw(Fwd, HalfDeg * static_cast<float>(S));
			constexpr int32 Bits = 6;
			for (int32 I = 0; I < Bits; ++I)
			{
				auto Line = [&](float T) { return Lit(Color, FMath::Lerp(0.25f, 0.6f + 0.25f * K, T) * Limit, Ref); };
				auto Flame = [&](float T) { return BSVfxMath::Mix(Lit(Color, 0.2f * Limit, Ref), Lit(Hot, (0.4f + 0.25f * K) * Limit, Ref), T); };
				Trace([&](float T) { return On(D, FMath::Lerp(25.f, ReachCm, T)); }, static_cast<float>(I) / Bits, static_cast<float>(I + 1) / Bits,
					[&](const FVector& A, const FVector& B, float T0, float T1)
					{
						GroundLine(Glow, A, B, FMath::Lerp(2.f, 4.f, T0), FMath::Lerp(2.f, 4.f, T1), Line(T0), Line(T1));
						Curtain(Glow, A, B, FMath::Lerp(3.f, 16.f + 14.f * K, T0), FMath::Lerp(3.f, 16.f + 14.f * K, T1), Flame(T0), Flame(T1), S + 5, T0, T1);
					});
			}
		}
	}

	// --- Fissureur ---------------------------------------------------------------------------------------------------

	float SlabUp(const FBSFissure& Zone, float Along, const FFissureLook& Look)
	{
		// Annonce : le sol se soulève en vague depuis le Fissureur et tremble, sans jamais se dresser
		const float Warn = WarnOf(Zone);
		const float Swell = 0.8f * BSVfxMath::SmoothStep(0.f, 1.f, FMath::Clamp(Warn * 1.7f - Along * 0.7f, 0.f, 1.f));
		const float Since = Zone.Age - Zone.Telegraph - Zone.Rush * Along;
		if (Since <= 0.f)
		{
			return Swell * (0.93f + 0.07f * FMath::Sin(Zone.Age * 46.f + Along * 23.f));
		}
		const float K = FMath::Clamp(Since / Look.RiseTime, 0.f, 1.f);
		const float Up = 1.f - FMath::Pow(1.f - K, 3.f) + 0.12f * FMath::Sin(K * PI);
		return FMath::Max(Up, Swell * (1.f - K)) * FMath::Clamp(HeatOf(Zone) / Look.SinkFrom, 0.f, 1.f);
	}

	void FissureSlabs(FBSVfxMesh* Rock, FBSVfxMesh* Glow, const FBSFissure& Zone, const FBSFloorPatch& Floor, int32 Seed, float Ref, const FFissureLook& Look)
	{
		const FVector Side(-Zone.Dir.Y, Zone.Dir.X, 0.0);
		const float Warn = WarnOf(Zone), Heat = HeatOf(Zone);
		const bool bErupting = Zone.Age > Zone.Telegraph;
		const int32 Rows = FMath::Max(FMath::FloorToInt((Zone.LengthCm - 50.f) / FMath::Max(Look.SlabStep, 1.f)), 1);
		for (int32 I = 0; I < Rows * 2; ++I)
		{
			auto H = [&](int32 K) { return BSVfxMath::Hash(Seed * 17 + I, K); };
			const float S = (I % 2) == 0 ? -1.f : 1.f;
			const float Along = (25.f + (static_cast<float>(I / 2) + 0.5f) * (Zone.LengthCm - 50.f) / static_cast<float>(Rows) + (H(31) - 0.5f) * Look.SlabStep * 0.5f) / Zone.LengthCm;
			const float Scale = 0.75f + 0.5f * H(34);
			const float Up = SlabUp(Zone, Along, Look);
			const FVector Half = Look.SlabSize * (0.5f * Scale);
			// Du bord de la crevasse au bord du couloir : la dalle couvre la largeur dangereuse, jamais au-delà
			const float Inner = Zone.HalfWidthCm * 0.36f + S * AxisAt(Zone, Seed, Along, Look.AxisAmp);
			const float Room = FMath::Max((Zone.HalfWidthCm - Inner) * 0.5f, 8.f);
			const float Wide = FMath::Clamp(static_cast<float>(Half.Y), Room * 0.85f, Room);
			const FVector Mid = Zone.Origin + Zone.Dir * (Zone.LengthCm * Along) + Side * (S * (Inner + Wide));
			const float Tilt = FMath::DegreesToRadians(FMath::Lerp(Look.TiltMin, Look.TiltMax, H(32))) * Up;
			const float Turn = (H(33) - 0.5f) * 40.f;
			const FVector Long = BSVfxMath::Yaw(Zone.Dir, Turn);
			const FVector Out = BSVfxMath::Yaw(Side * S, Turn);
			// Le front la soulève par son bord intérieur ; le bord extérieur reste pris dans le sol
			const FVector Across = Out * FMath::Cos(Tilt) - UpAxis * FMath::Sin(Tilt);
			const FVector Top = UpAxis * FMath::Cos(Tilt) + Out * FMath::Sin(Tilt);
			const FVector Centre = Floor.On(Mid, static_cast<float>(-1.6 * Half.Z) + Look.SlabRise * Up * Scale);
			// Coins cassés : aucune dalle n'est un cube
			FVector P[8];
			for (int32 K = 0; K < 8; ++K)
			{
				auto Chip = [&](int32 Axis) { return 1.f - 0.34f * H(40 + K * 3 + Axis); };
				P[K] = Centre + Long * (Half.X * ((K & 1) ? 1.0 : -1.0) * Chip(0)) + Across * (static_cast<double>(Wide) * ((K & 2) ? 1.0 : -1.0) * Chip(1))
					+ Top * (Half.Z * ((K & 4) ? 1.0 : -1.0) * ((K & 4) ? 1.0 - 0.12 * H(70 + K) : 1.0));
			}
			if (Rock)
			{
				static constexpr int32 Faces[6][4] = {{4, 5, 7, 6}, {0, 2, 3, 1}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
				const FVector Heart = (P[0] + P[1] + P[2] + P[3] + P[4] + P[5] + P[6] + P[7]) * 0.125;
				for (int32 F = 0; F < 6; ++F)
				{
					const FLinearColor C = BSVfxMath::Mix(Look.Rock, FLinearColor(0.f, 0.f, 0.f), F == 0 ? 0.55f + 0.2f * H(80) : 0.82f);
					const FVector2D T(0.0, Crisp);
					auto Face = [&](const FVector& A, const FVector& B, const FVector& D)
					{
						const bool bOut = FVector::DotProduct(FVector::CrossProduct(B - A, D - A), (A + B + D) / 3.0 - Heart) >= 0.0;
						Rock->Tri(A, bOut ? B : D, bOut ? D : B, C, C, C, T, T, T);
					};
					Face(P[Faces[F][0]], P[Faces[F][1]], P[Faces[F][2]]);
					Face(P[Faces[F][0]], P[Faces[F][2]], P[Faces[F][3]]);
				}
			}
			// Tranche côté lave : la chaleur monte du bas de la dalle
			const float Energy = bErupting ? 1.5f * Heat * Up : 0.75f * Warn * Up;
			if (Glow)
			{
				const FVector Off = Across * -0.8;
				const FLinearColor Low = Lit(Look.Hot, Energy, Ref), High = Lit(Look.Molten, Energy * 0.3f, Ref);
				const FVector2D T(0.0, Crisp);
				Glow->Quad(P[0] + Off, P[1] + Off, P[5] + Off, P[4] + Off, Low, Low, High, High, T, T, T, T);
			}
		}
	}

	void Fissure(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FBSFissure& Zone, const FBSFloorPatch& Floor, int32 Seed, const FView& View, const FFissureLook& Look)
	{
		const float Since = Zone.Age - Zone.Telegraph;
		const float Warn = WarnOf(Zone), Heat = HeatOf(Zone);
		const float Reach = Since < 0.f ? 0.f : FBSFissure::Reach(Since, Zone.Rush, Zone.LengthCm);
		const FVector Side(-Zone.Dir.Y, Zone.Dir.X, 0.0);
		/** Point du couloir : T le long (0 à 1), X en travers (cm). */
		auto At = [&](float T, float X, float Lift) { return Floor.On(Zone.Origin + Zone.Dir * (Zone.LengthCm * T) + Side * X, Lift); };
		const int32 Steps = FMath::Clamp(FMath::RoundToInt(Zone.LengthCm / 36.f), 6, 24);

		// Terre noircie : bouffées sombres couchées, en chapelet sur tout le couloir
		const float Fade = BSVfxMath::SmoothStep(0.f, 0.2f, Heat);
		const float Scorch = Since < 0.f ? 0.62f * Warn : FMath::Lerp(0.62f, 0.9f, FMath::Clamp(Since / FMath::Max(Zone.Rush, 0.01f), 0.f, 1.f)) * Fade;
		const int32 Blots = FMath::Max(FMath::RoundToInt(Zone.LengthCm / (Zone.HalfWidthCm * 0.9f)), 3);
		const FLinearColor Soot(0.012f, 0.009f, 0.008f, Scorch);
		for (int32 I = 0; I < Blots; ++I)
		{
			const float Mid = (static_cast<float>(I) + 0.5f) / static_cast<float>(Blots);
			const float Cell = 10.f * static_cast<float>(1 + (Seed + I * 3) % 8);
			for (int32 Q = 0; Q < 4; ++Q)
			{
				// En quatre morceaux au moins : elle épouse la pente
				const float Uq = 0.5f * static_cast<float>(Q % 2), Vq = 0.5f * static_cast<float>(Q / 2);
				auto P = [&](float U, float V) { return At(Mid + (2.f * U - 1.f) * Zone.HalfWidthCm * 1.15f / Zone.LengthCm, (2.f * V - 1.f) * Zone.HalfWidthCm * 1.12f, 1.5f); };
				auto T = [&](float U, float V) { return FVector2D(U * 0.999f, Cell + V * 0.999f); };
				Pave(P, Uq, Vq, Uq + 0.5f, Vq + 0.5f, [&](const FVector& A, const FVector& B, const FVector& C, const FVector& D, float U0, float V0, float U1, float V1)
				{
					Dust.Quad(A, B, C, D, Soot, Soot, Soot, Soot, T(U0, V0), T(U1, V0), T(U1, V1), T(U0, V1));
				});
			}
		}

		// Bords exacts du couloir : deux liserés de braise, plus vifs à l'approche de l'éruption
		if (Since < 0.f)
		{
			const FLinearColor C = Lit(Look.Omen, 0.18f + 0.55f * Warn * Warn, View.Ref);
			const float High = 5.f + 9.f * Warn;
			for (int32 I = 0; I < Steps; ++I)
			{
				const float T0 = static_cast<float>(I) / static_cast<float>(Steps), T1 = static_cast<float>(I + 1) / static_cast<float>(Steps);
				for (int32 S = -1; S <= 1; S += 2)
				{
					const float X = Zone.HalfWidthCm * static_cast<float>(S);
					Trace([&](float T) { return At(T, X, 3.f); }, T0, T1, [&](const FVector& A, const FVector& B, float Ta, float Tb)
					{
						GroundLine(Glow, A, B, 2.5f, 2.5f, C, C);
						Curtain(Glow, A, B, High, High, C, C, Seed + S + 2, Ta, Tb);
					});
				}
			}
			for (int32 I = 0; I < 4; ++I)
			{
				const float X0 = Zone.HalfWidthCm * (0.5f * static_cast<float>(I) - 1.f), X1 = X0 + Zone.HalfWidthCm * 0.5f;
				for (int32 E = 0; E < 2; ++E)
				{
					Trace([&](float X) { return At(static_cast<float>(E), X, 3.f); }, X0, X1, [&](const FVector& A, const FVector& B, float, float) { GroundLine(Glow, A, B, 2.f, 2.f, C, C); });
				}
			}
		}
		else if (Fade > 0.f)
		{
			// Le couloir brûle encore : son bord rougeoie, irrégulier comme une terre qui se consume, jamais un trait net
			auto Rim = [&](int32 I, int32 S) { return Zone.HalfWidthCm * static_cast<float>(S) * (0.9f + 0.1f * BSVfxMath::Hash(Seed * 13 + I, 50 + S)); };
			for (int32 I = 0; I < Steps; ++I)
			{
				const float T0 = static_cast<float>(I) / static_cast<float>(Steps), T1 = static_cast<float>(I + 1) / static_cast<float>(Steps);
				if (Reach <= T0 * Zone.LengthCm)
				{
					continue;
				}
				for (int32 S = -1; S <= 1; S += 2)
				{
					const float Xa = Rim(I, S), Xb = Rim(I + 1, S);
					const float Pulse = 0.7f + 0.3f * FMath::Sin(View.TimeS * 7.f + 2.3f * static_cast<float>(I * S + Seed));
					const FLinearColor C = Lit(Look.Molten, (0.35f + 0.55f * Heat) * Fade * Pulse, View.Ref);
					Trace([&](float T) { return At(T, FMath::Lerp(Xa, Xb, (T - T0) / (T1 - T0)), 3.f); }, T0, T1, [&](const FVector& A, const FVector& B, float Ta, float Tb)
					{
						GroundLine(Glow, A, B, 6.f, 6.f, C, C);
						Curtain(Glow, A, B, 9.f + 9.f * Heat, 9.f + 9.f * Heat, C, C, Seed + I + S + 2, Ta, Tb);
					});
				}
			}
		}

		const float Flick = 0.88f + 0.12f * FMath::Sin(View.TimeS * 17.f + static_cast<float>(Seed));
		for (int32 I = 0; I < Steps; ++I)
		{
			const float T0 = static_cast<float>(I) / static_cast<float>(Steps), T1 = static_cast<float>(I + 1) / static_cast<float>(Steps);
			const float X0 = AxisAt(Zone, Seed, T0, Look.AxisAmp), X1 = AxisAt(Zone, Seed, T1, Look.AxisAmp);
			/** Bande de demi-largeur H autour de l'axe. */
			auto Band = [&](float H, float U, int32 Cell, const FLinearColor& C)
			{
				// Éteinte aux deux bouts : elle meurt dans la terre au lieu d'être coupée net
				auto End = [&C](float T) { return BSVfxMath::WithAlpha(C, C.A * FMath::Clamp(7.f * FMath::Min(T, 1.f - T), 0.f, 1.f)); };
				// Ku en travers (0 à 1), Kv le long du tronçon
				auto Spot = [&](float Ku, float Kv) { return At(FMath::Lerp(T0, T1, Kv), FMath::Lerp(X0, X1, Kv) + H * (2.f * Ku - 1.f), 4.f); };
				Pave(Spot, 0.f, 0.f, 1.f, 1.f, [&](const FVector& A, const FVector& B, const FVector& C1, const FVector& D, float Ua, float Va, float Ub, float Vb)
				{
					const float Ta = FMath::Lerp(T0, T1, Va), Tb = FMath::Lerp(T0, T1, Vb), Wa = U * (2.f * Ua - 1.f), Wb = U * (2.f * Ub - 1.f);
					Glow.Quad(A, B, C1, D, End(Ta), End(Ta), End(Tb), End(Tb),
						Uv(Wa, Ta, Cell), Uv(Wb, Ta, Cell), Uv(Wb, Tb, Cell), Uv(Wa, Tb, Cell));
				});
			};
			if (Reach <= T0 * Zone.LengthCm)
			{
				// Annonce : la lave éclaire l'interstice entre les dalles, large et sourde ; ni trait net, ni branche
				const float Grown = FMath::Clamp(Warn * 1.7f - T0 * 0.7f, 0.f, 1.f);
				if (Grown > 0.f)
				{
					Band(Zone.HalfWidthCm * (0.1f + 0.12f * Grown), 0.95f, Seed, Lit(Look.Molten, (0.15f + 0.55f * Warn) * Grown * Flick, View.Ref));
				}
				continue;
			}
			// Lave : lèvres sombres et rouges, veine claire au fond ; elle se referme en refroidissant
			const float Fresh = FMath::Clamp(1.f - (Reach - T0 * Zone.LengthCm) / 160.f, 0.f, 1.f) * (Since <= Zone.Rush + 0.15f ? 1.f : 0.f);
			// Sol chauffé au rouge sombre sur toute la largeur qui blesse
			Band(Zone.HalfWidthCm, 0.95f, Seed + 5, Lit(Look.Molten, 0.34f * (0.4f + 0.6f * Heat) * Fade * Flick, View.Ref));
			const float Half = Zone.HalfWidthCm * (0.36f + 0.06f * Jag(Seed + 11, I)) * (0.45f + 0.55f * Heat);
			Band(Half, 0.95f, Seed, Lit(Look.Molten, (1.1f * Heat + 0.8f * Fresh) * Flick, View.Ref));
			Band(Half * 0.4f, 0.8f, Seed + 2, Lit(Look.Hot, (1.7f * Heat * Heat + 2.2f * Fresh) * Flick, View.Ref));
			// Chaleur debout : flammes basses au passage du front, puis simple air brûlant
			const float High = 26.f * Heat + 120.f * Fresh;
			const FLinearColor Flame = Lit(BSVfxMath::Mix(Look.Molten, Look.Hot, 0.6f), 0.45f * Heat + 1.3f * Fresh, View.Ref);
			const float Last = T1 * Zone.LengthCm >= Reach ? 4.f : High * (0.8f + 0.4f * BSVfxMath::Hash(Seed + I, 13));
			auto Part = [&](float T) { return (T - T0) / (T1 - T0); };
			Trace([&](float T) { return At(T, FMath::Lerp(X0, X1, Part(T)), 4.f); }, T0, T1, [&](const FVector& A, const FVector& B, float Ta, float Tb)
			{
				Curtain(Glow, A, B, FMath::Lerp(High, Last, Part(Ta)), FMath::Lerp(High, Last, Part(Tb)), Flame, Flame, Seed + I, Ta, Tb);
			});
		}
	}

	void DigBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, float Strength, const FLinearColor& Hot)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FVector P = At + UpAxis * 25.0;
		const FLinearColor Dirt(0.055f, 0.04f, 0.03f), Haze(0.05f, 0.042f, 0.036f);
		Sim.Burst(Open(Cfg.Bursts.Debris, 50.f), Emit(12.f * Strength, 1.f, 1.2f * Strength, 1.f, 60.f), P, UpAxis, Dirt);
		Sim.Burst(Open(Cfg.Bursts.Rock, 38.f), Emit(5.f * Strength, 0.8f, Strength, 1.f, 45.f), P, UpAxis, Cfg.Stone);
		Sim.Burst(Open(Cfg.Bursts.Smoke, 70.f), Emit(5.f * Strength, 1.f, 1.2f, 1.1f, 70.f, 0.75f), P + UpAxis * 20.0, UpAxis, Haze);
		Sim.Burst(Cfg.Bursts.Embers, Emit(9.f * Strength, 1.f, 1.f, 0.9f, 50.f), P, UpAxis, Hot);
		if (Strength > 1.f)
		{
			// Il ressort : la terre crache avant lui, c'est le signal de le punir
			Sim.Burst(Open(Cfg.Bursts.Sparks, 35.f), Emit(12.f, 0.9f, 1.f), P, UpAxis, Hot);
			Lamp(Sim, P + UpAxis * 40.0, Hot, 2.6f, 500.f, 0.35f);
		}
	}

	void TunnelTrail(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FLinearColor& Hot)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FVector P = At + UpAxis * 10.0;
		Sim.Burst(Open(Cfg.Bursts.Debris, 40.f), Emit(8.f, 0.75f, 1.5f, 0.9f, 45.f), P, UpAxis, FLinearColor(0.055f, 0.04f, 0.03f));
		Sim.Burst(Open(Cfg.Bursts.Smoke, 60.f), Emit(2.f, 0.6f, 1.2f, 0.9f, 30.f, 0.7f), P, UpAxis, FLinearColor(0.05f, 0.042f, 0.036f));
		Sim.Burst(Cfg.Bursts.Embers, Emit(4.f, 0.7f, 1.f, 0.8f, 35.f), P, UpAxis, Hot);
	}

	void FissureCrust(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSFissure& Zone, const FBSFloorPatch& Floor, float Along)
	{
		const FBSVfxFoeStones Foe(Sim);
		// Aux deux bords du couloir : la poussière dit la largeur, les dalles la montrent
		const FVector Side(-Zone.Dir.Y, Zone.Dir.X, 0.0);
		for (int32 S = -1; S <= 1; S += 2)
		{
			const FVector P = Floor.On(Zone.Origin + Zone.Dir * (Zone.LengthCm * Along) + Side * (Zone.HalfWidthCm * 0.8f * static_cast<float>(S)), 6.f);
			Sim.Burst(Open(Cfg.Bursts.Debris, 30.f), Emit(2.f, 0.5f, 0.7f, 0.7f, Zone.HalfWidthCm * 0.2f), P, UpAxis, FLinearColor(0.055f, 0.04f, 0.03f));
			Sim.Burst(Open(Cfg.Bursts.Smoke, 50.f), Emit(1.f, 0.35f, 0.7f, 0.7f, Zone.HalfWidthCm * 0.2f, 0.5f), P + UpAxis * 6.0, UpAxis, FLinearColor(0.07f, 0.06f, 0.052f));
		}
	}

	void FissureErupt(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSFissure& Zone, const FBSFloorPatch& Floor, const FFissureLook& Look)
	{
		const FBSVfxFoeStones Foe(Sim);
		const int32 Vents = FMath::Clamp(FMath::RoundToInt(Zone.LengthCm / 65.f), 4, 10);
		const FVector Side(-Zone.Dir.Y, Zone.Dir.X, 0.0);
		for (int32 I = 0; I < Vents; ++I)
		{
			const float T = (static_cast<float>(I) + 0.5f) / static_cast<float>(Vents);
			const float Delay = Zone.Rush * T;
			const float Sway = BSVfxMath::Hash(I, 21) - 0.5f;
			const FVector P = Floor.On(Zone.Origin + Zone.Dir * (Zone.LengthCm * T) + Side * (Zone.HalfWidthCm * 0.6f * Sway), 5.f);
			FBSVfxTongue Jet;
			Jet.Base = P;
			Jet.HeightCm = 120.f + 80.f * BSVfxMath::Hash(I, 22);
			Jet.RadiusCm = 17.f + 7.f * BSVfxMath::Hash(I, 23);
			Jet.Lean = Zone.Dir * 0.25 + Side * (0.3f * Sway);
			Jet.Life = 0.34f + 0.12f * BSVfxMath::Hash(I, 24);
			Jet.Energy = 2.6f;
			Jet.DelayS = Delay;
			Jet.Ramp.Core = BSVfxMath::Mix(Look.Hot, FLinearColor(1.f, 0.8f, 0.45f), 0.5f);
			Jet.Ramp.Body = Look.Hot;
			Jet.Ramp.Deep = Look.Molten;
			Sim.Add(Jet);
			const FVector Up = UpAxis + Zone.Dir * 0.35;
			Sim.Burst(Open(Cfg.Bursts.Debris, 34.f), Emit(3.f, 1.05f, 1.2f, 1.f, 25.f, 1.f, Delay), P, Up, Cfg.Stone);
			Sim.Burst(Open(Cfg.Bursts.Sparks, 32.f), Emit(5.f, 0.8f, 1.f, 1.f, 20.f, 1.f, Delay), P, Up, Look.Hot);
			Sim.Burst(Cfg.Bursts.Embers, Emit(3.f, 0.9f, 1.f, 1.2f, 30.f, 1.f, Delay), P, UpAxis, Look.Hot);
			Sim.Burst(Open(Cfg.Bursts.Smoke, 40.f), Emit(1.f, 0.9f, 1.f, 1.3f, 20.f, 0.6f, Delay), P + UpAxis * 30.0, UpAxis, FLinearColor(0.045f, 0.036f, 0.032f));
		}
		Lamp(Sim, Floor.On(Zone.Origin + Zone.Dir * (Zone.LengthCm * 0.3f), 60.f), Look.Hot, 3.2f, 620.f, 0.4f);
		Lamp(Sim, Floor.On(Zone.Origin + Zone.Dir * (Zone.LengthCm * 0.8f), 60.f), Look.Hot, 3.2f, 620.f, 0.45f, Zone.Rush * 0.7f);
		// Lueurs tenues : elles baissent avec la brûlure
		const float Range = Zone.HalfWidthCm * 2.f * Look.LightRange;
		Lamp(Sim, Floor.On(Zone.Origin + Zone.Dir * (Zone.LengthCm * 0.3f), 35.f), Look.Hot, Look.LightEnergy, Range, Zone.Rush * 0.7f + Zone.BurnTime, Zone.Rush * 0.3f);
		Lamp(Sim, Floor.On(Zone.Origin + Zone.Dir * (Zone.LengthCm * 0.75f), 35.f), Look.Hot, Look.LightEnergy, Range, Zone.Rush * 0.25f + Zone.BurnTime, Zone.Rush * 0.75f);
	}

	void FissureEmber(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSFissure& Zone, const FBSFloorPatch& Floor, int32 Seed, int32 Beat, const FFissureLook& Look)
	{
		const FBSVfxFoeStones Foe(Sim);
		const float Heat = HeatOf(Zone);
		const float Reach = FBSFissure::Reach(Zone.Age - Zone.Telegraph, Zone.Rush, Zone.LengthCm);
		if (Heat <= 0.04f || Reach <= 0.f)
		{
			return;
		}
		// Le nombre d'or promène la bouffée sans jamais la répéter au même endroit
		const float Turn = static_cast<float>(Beat) * 0.618034f;
		const float T = (Turn - static_cast<float>(FMath::FloorToInt(Turn))) * Reach / Zone.LengthCm;
		const FVector Side(-Zone.Dir.Y, Zone.Dir.X, 0.0);
		const FVector P = Floor.On(Zone.Origin + Zone.Dir * (Zone.LengthCm * T) + Side * AxisAt(Zone, Seed, T, Look.AxisAmp), 10.f);
		Sim.Burst(Cfg.Bursts.Embers, Emit(1.f + 2.f * Heat, 0.8f, 1.f, 1.f, 22.f), P, UpAxis, Look.Hot);
		if (Beat % 4 == 0)
		{
			Sim.Burst(Open(Cfg.Bursts.Smoke, 40.f), Emit(1.f, 0.7f, 0.8f, 1.f, 18.f, 0.45f), P + UpAxis * 35.0, UpAxis, FLinearColor(0.045f, 0.036f, 0.032f));
		}
	}

	// --- Soigneur ----------------------------------------------------------------------------------------------------

	void HealColumn(FBSVfxMesh& Glow, const FVector& Top, float K, float Scale, const FView& View, const FLinearColor& Color)
	{
		// Un phare : on le voit au-dessus de la mêlée, il dit « soin en cours » avant que le soin parte
		const float High = 260.f * Scale;
		const FVector Tip = Top + UpAxis * High;
		Ribbon(Glow, Top, Tip, 7.f * Scale, 24.f * Scale, View.Camera, Lit(Color, 0.15f + 0.85f * K, View.Ref), Lit(Color, 0.02f, View.Ref), 2);
		Ribbon(Glow, Top, Top + UpAxis * (High * 0.8f), 2.f * Scale, 5.f * Scale, View.Camera, Lit(Color, 0.35f + 1.8f * K, View.Ref), Lit(Color, 0.f, View.Ref), -1);
		// Halo de la lanterne : croix d'éclats fine, pas une boule
		for (int32 I = 0; I < 6; ++I)
		{
			const float A = Pi2 * static_cast<float>(I) / 6.f + View.TimeS * 0.6f;
			const FVector To = (Top - View.Camera).GetSafeNormal();
			FVector U, V;
			BSVfxMath::Basis(To, U, V);
			const FVector D = U * FMath::Cos(A) + V * FMath::Sin(A);
			const float Long = (22.f + 38.f * K) * Scale * (I % 2 == 0 ? 1.f : 0.6f);
			Ribbon(Glow, Top + D * (6.f * Scale), Top + D * Long, 2.4f * Scale, 0.3f, View.Camera, Lit(Color, 0.5f + 1.4f * K, View.Ref), Lit(Color, 0.f, View.Ref), -1);
		}
	}

	void HealFilament(FBSVfxMesh& Glow, const FVector& From, const FVector& To, float K, const FView& View, const FLinearColor& Color)
	{
		const FVector Run = To - From;
		if (Run.Size() < 5.0)
		{
			return;
		}
		constexpr int32 Steps = 16;
		FVector U, V;
		BSVfxMath::Basis(Run.GetSafeNormal(), U, V);
		auto Point = [&](float T, float Phase)
		{
			const float Belly = FMath::Sin(T * Pi2 * 0.5f);
			const float A = T * Pi2 * 1.5f - View.TimeS * 5.f + Phase;
			return From + Run * T + UpAxis * (55.f * Belly) + (U * FMath::Cos(A) + V * FMath::Sin(A)) * (11.f * Belly);
		};
		for (int32 Strand = 0; Strand < 2; ++Strand)
		{
			for (int32 I = 0; I < Steps; ++I)
			{
				const float T0 = static_cast<float>(I) / Steps, T1 = static_cast<float>(I + 1) / Steps;
				// Le filament pousse de la lanterne vers l'allié pendant la préparation
				const float Grown = FMath::Clamp(K * 2.2f - T0 * 1.2f, 0.f, 1.f);
				// Perles de vie : elles filent vers celui qui sera soigné
				const float Bead = FMath::Pow(FMath::Max(0.f, FMath::Sin((T0 * 3.f - View.TimeS * 1.8f) * Pi2)), 6.f);
				const float E = (0.25f + 0.7f * K + 1.6f * Bead * K) * Grown * (Strand == 0 ? 1.f : 0.6f);
				const float R = (Strand == 0 ? 4.5f : 3.f) * (0.7f + 0.5f * K) + 4.f * Bead;
				const FLinearColor C = Lit(Color, E, View.Ref);
				Ribbon(Glow, Point(T0, Strand * 3.14f), Point(T1, Strand * 3.14f), R, R, View.Camera, C, C, -1);
			}
		}
	}

	void HealBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, bool bLantern, const FLinearColor& Color)
	{
		const FBSVfxFoeStones Foe(Sim);
		Sim.Burst(Cfg.Bursts.Embers, Emit(bLantern ? 12.f : 18.f, 1.1f, 1.2f, 1.2f, bLantern ? 10.f : 40.f), At, UpAxis, Color);
		Sim.Burst(Cfg.Bursts.Flare, Emit(1.f, 1.f, bLantern ? 1.5f : 1.1f), At, UpAxis, Color);
		Lamp(Sim, At, Color, bLantern ? 3.f : 1.6f, bLantern ? 650.f : 320.f, 0.45f);
		if (bLantern)
		{
			return;
		}
		// Le corps soigné : trois filets nacrés qui montent autour de lui
		for (int32 I = 0; I < 3; ++I)
		{
			const float A = Pi2 * static_cast<float>(I) / 3.f + 0.4f;
			FBSVfxTongue Rise;
			Rise.Base = At + FVector(FMath::Cos(A), FMath::Sin(A), 0.0) * 34.0 - UpAxis * 80.0;
			Rise.HeightCm = 150.f;
			Rise.RadiusCm = 7.f;
			Rise.Life = 0.55f;
			Rise.Energy = 1.6f;
			Rise.DelayS = 0.05f * static_cast<float>(I);
			Rise.Ramp.Core = Rise.Ramp.Body = Color;
			Rise.Ramp.Deep = BSVfxMath::Mix(Color, FLinearColor(0.1f, 0.35f, 0.3f), 0.6f);
			Sim.Add(Rise);
		}
	}

	// --- Volant ------------------------------------------------------------------------------------------------------

	void DiveLine(FBSVfxMesh& Glow, const FVector& From, const FVector& Tip, float K, const FView& View, const FLinearColor& Color, const FDiveLook& Look)
	{
		const FVector Run = Tip - From;
		const double Far = Run.Size();
		if (Far < 20.0)
		{
			return;
		}
		const FVector Dir = Run / Far;
		const float Pulse = 0.85f + 0.15f * FMath::Sin(View.TimeS * 22.f);
		const float E = (0.12f + Look.LineAlpha * K) * Pulse;
		const float Wide = 0.6f + 0.8f * K;
		Ribbon(Glow, From, Tip, Look.LineRadius * Wide, Look.TipRadius * Wide, View.Camera, Lit(Color, E * 0.5f, View.Ref), Lit(Color, E * 1.6f, View.Ref), 4);
		Ribbon(Glow, From, Tip, 1.5f, 1.5f + 1.5f * K, View.Camera, Lit(Color, E, View.Ref), Lit(Color, E * 3.f, View.Ref), -1);
		// Chevrons : la direction et l'urgence se lisent sans regarder le Volant
		constexpr int32 Marks = 5;
		for (int32 I = 0; I < Marks; ++I)
		{
			const float T = BSVfxMath::Wrap(static_cast<float>(I) / Marks + View.TimeS * (0.5f + 1.3f * K), 1.f);
			const FVector P = From + Run * T;
			const FVector Side = FVector::CrossProduct(Dir, View.Camera - P).GetSafeNormal();
			const float Size = (10.f + 9.f * K) * (1.f - 0.35f * T);
			const FLinearColor C = Lit(Color, (0.5f + 2.2f * K) * FMath::Sin(T * Pi2 * 0.5f), View.Ref);
			for (int32 S = -1; S <= 1; S += 2)
			{
				Ribbon(Glow, P + Dir * Size, P + Side * (Size * static_cast<float>(S)) - Dir * (Size * 0.4f), 2.6f, 0.8f, View.Camera, C, BSVfxMath::WithAlpha(C, C.A * 0.4f), -1);
			}
		}
	}

	void DiveStreak(FBSVfxMesh& Glow, const FVector& From, const FVector& Body, float Fade, const FView& View, const FLinearColor& Color, const FDiveLook& Look)
	{
		if (Fade <= 0.f || (Body - From).Size() < 5.0)
		{
			return;
		}
		const FLinearColor Tail = Lit(Color, 0.f, View.Ref), Head = Lit(Color, 1.5f * Fade, View.Ref);
		Ribbon(Glow, From, Body, Look.StreakRadius * 0.2f, Look.StreakRadius, View.Camera, Tail, Head, 1);
		Ribbon(Glow, From, Body, 1.f, Look.StreakRadius * 0.28f, View.Camera, Tail, Lit(BSVfxMath::Mix(Color, FLinearColor(1.f, 0.7f, 0.5f), 0.5f), 2.4f * Fade, View.Ref), -1);
		// Bouts d'ailes : deux filets qui donnent l'envergure et la vitesse
		const FVector Dir = (Body - From).GetSafeNormal();
		const FVector Side(-BSVfxMath::Flat(Dir).Y, BSVfxMath::Flat(Dir).X, 0.0);
		const double Long = FMath::Min((Body - From).Size(), 320.0);
		for (int32 S = -1; S <= 1; S += 2)
		{
			const FVector Tip = Body + Side * (95.0 * S);
			Ribbon(Glow, Tip - Dir * Long, Tip, 0.5f, 3.f, View.Camera, Tail, Lit(Color, 0.9f * Fade, View.Ref), -1);
		}
	}

	void DiveStart(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir)
	{
		const FBSVfxFoeStones Foe(Sim);
		Sim.Burst(Open(Cfg.Bursts.Smoke, 55.f), Emit(5.f, 1.1f, 0.9f, 0.6f, 60.f, 0.45f), At, Dir * -1.0, FLinearColor(0.09f, 0.08f, 0.08f));
	}

	void DiveLand(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, const FLinearColor& Color, float Strength)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FVector P = At + UpAxis * 12.0;
		const FVector Out = BSVfxMath::Flat(Dir) + UpAxis * 0.8;
		Sim.Burst(Open(Cfg.Bursts.Smoke, 80.f), Emit(9.f * Strength, 1.5f, 1.1f, 1.f, 50.f, 0.75f), P, UpAxis * 0.5 + BSVfxMath::Flat(Dir) * 0.5, FLinearColor(0.07f, 0.062f, 0.055f));
		Sim.Burst(Open(Cfg.Bursts.Debris, 48.f), Emit(14.f * Strength, 1.f, 1.1f, 1.f, 40.f), P, Out, Cfg.Stone);
		Sim.Burst(Open(Cfg.Bursts.Rock, 40.f), Emit(4.f * Strength, 0.7f, 0.9f, 1.f, 30.f), P, Out, Cfg.Stone);
		if (Strength < 1.f)
		{
			return; // un corps qui tombe : poussière et gravats, ni éclat ni cratère
		}
		Sim.Burst(Open(Cfg.Bursts.Sparks, 45.f), Emit(12.f, 0.9f, 1.f, 1.f, 20.f), P, Out, Color);
		Lamp(Sim, P + UpAxis * 30.0, Color, 1.8f, 420.f, 0.25f);
		FBSVfxCrater Mark;
		Mark.At = At;
		Mark.RadiusCm = 85.f;
		Mark.YawDeg = FMath::RadiansToDegrees(static_cast<float>(FMath::Atan2(Dir.Y, Dir.X)));
		Mark.Life = 4.f;
		Mark.Alpha = 0.5f;
		Sim.Add(Mark);
	}

	// --- Deuxièmes attaques ------------------------------------------------------------------------------------------

	/** Point d'une zone : U d'un bord à l'autre, V du départ au bout. */
	static FVector ZonePoint(const FBSAttackZone& Zone, float U, float V)
	{
		const float R = FMath::Lerp(Zone.NearCm, Zone.FarCm, V), W = 2.f * U - 1.f;
		if (Zone.Shape == FBSAttackZone::EShape::Arc)
		{
			return Zone.Origin + BSVfxMath::Yaw(Zone.Dir, Zone.HalfAngleDeg * W) * R;
		}
		return Zone.Origin + Zone.Dir * R + FVector(-Zone.Dir.Y, Zone.Dir.X, 0.0) * (Zone.HalfWidthCm * W);
	}

	/**
	 * Fil du Soigneur : une suture. Au sol, un laçage serré coud les deux bords exacts de la bande, des deux bouts vers le milieu ;
	 * à la dernière maille, elle brûle. Au-dessus, le fil lâche des plombs jusqu'au sol : une clôture, pas un lien.
	 */
	static void WireOmen(FBSVfxMesh& Glow, const FBSAttackZone& Zone, const FBSFloorPatch& Floor, float K, const FView& View, const FLinearColor& Color)
	{
		const bool bLive = K >= 1.f;
		const float Long = Zone.FarCm - Zone.NearCm;
		const FLinearColor Hot = BSVfxMath::Mix(Color, FLinearColor(1.f, 0.55f, 0.32f), 0.35f);
		const auto On = [&](float U, float V, float Lift) { return Floor.On(ZonePoint(Zone, U, V), Lift); };
		/** 1 quand la couture a atteint V ; Fresh : la maille qui se pose, plus vive. */
		const auto Sewn = [&](float V) { return bLive ? 1.f : FMath::Clamp((K * 1.04f - 2.f * FMath::Min(V, 1.f - V)) * 9.f, 0.f, 1.f); };
		const auto Fresh = [&](float V) { return bLive ? 0.f : FMath::Clamp(1.f - FMath::Abs(K * 1.04f - 2.f * FMath::Min(V, 1.f - V)) * 6.f, 0.f, 1.f); };
		const auto Wave = [&](float V) { return bLive ? FMath::Pow(0.5f + 0.5f * FMath::Sin((V * Long / 210.f - View.TimeS * 1.7f) * Pi2), 3.f) : 0.f; };

		// Bords : posés d'emblée, francs
		const int32 Bits = FMath::Clamp(FMath::RoundToInt(Long / 60.f), 3, 24);
		const FLinearColor Edge = Lit(Color, bLive ? 1.15f : 0.5f + 0.3f * K, View.Ref), Ember = Lit(Color, bLive ? 0.6f : 0.12f + 0.22f * K, View.Ref);
		const float High = bLive ? 20.f : 6.f + 8.f * K;
		for (int32 I = 0; I < Bits; ++I)
		{
			for (const float U : {0.f, 1.f})
			{
				Trace([&](float T) { return On(U, T, 3.f); }, static_cast<float>(I) / Bits, static_cast<float>(I + 1) / Bits, [&](const FVector& A, const FVector& B, float Ta, float Tb)
				{
					GroundLine(Glow, A, B, 4.4f, 4.4f, Edge, Edge);
					Curtain(Glow, A, B, High, High, Ember, Ember, 2 + static_cast<int32>(U), Ta, Tb);
				});
			}
		}
		// Laçage : une croix par maille, le brin du dessus plus vif
		const int32 Loops = FMath::Clamp(FMath::RoundToInt(Long / 62.f), 4, 22);
		for (int32 I = 0; I < Loops; ++I)
		{
			const float V0 = static_cast<float>(I) / Loops, V1 = static_cast<float>(I + 1) / Loops, Mid = 0.5f * (V0 + V1), Shown = Sewn(Mid);
			if (Shown <= 0.f)
			{
				continue;
			}
			const float Energy = Shown * (bLive ? 0.75f + 0.9f * Wave(Mid) : 0.42f + 0.25f * K + 0.9f * Fresh(Mid));
			for (const bool bOver : {false, true})
			{
				const float Ua = bOver ? 0.f : 1.f, Ub = 1.f - Ua;
				const FLinearColor C = Lit(bOver ? Hot : Color, Energy * (bOver ? 1.f : 0.55f), View.Ref);
				Trace([&](float T) { return On(FMath::Lerp(Ua, Ub, T), FMath::Lerp(V0, V1, T), bOver ? 4.5f : 3.5f); }, 0.f, 1.f,
					[&](const FVector& A, const FVector& B, float, float) { GroundLine(Glow, A, B, 3.2f, 3.2f, C, C); });
			}
		}
		// Le fil : lâche tant qu'il se prépare, raide quand il brûle
		const auto Hang = [&](float V) { return On(0.5f, V, 104.f - FMath::Sin(V * PI) * (bLive ? 2.f : 30.f * (1.f - K))); };
		constexpr int32 Steps = 16;
		for (int32 I = 0; I < Steps; ++I)
		{
			const float V0 = static_cast<float>(I) / Steps, V1 = static_cast<float>(I + 1) / Steps, Shown = Sewn(0.5f * (V0 + V1));
			const FLinearColor Halo = Lit(Color, (bLive ? 0.8f : 0.3f + 0.3f * K) * FMath::Max(Shown, 0.25f), View.Ref), Core = Lit(Hot, (bLive ? 2.2f : 0.9f) * Shown, View.Ref);
			Ribbon(Glow, Hang(V0), Hang(V1), bLive ? 9.f : 4.f, bLive ? 9.f : 4.f, View.Camera, Halo, Halo, -1);
			Ribbon(Glow, Hang(V0), Hang(V1), 2.2f, 2.2f, View.Camera, Core, Core, -1);
		}
		// Les perles tombent en plombs : elles rattachent le fil à sa bande
		const int32 Drops = FMath::Clamp(FMath::RoundToInt(Long / 95.f), 3, 13);
		for (int32 I = 0; I < Drops; ++I)
		{
			const float V = (static_cast<float>(I) + 0.5f) / static_cast<float>(Drops), Shown = Sewn(V);
			if (Shown <= 0.f)
			{
				continue;
			}
			const FVector Top = Hang(V), Foot = On(0.5f, V, 4.f), End = Between(Top, Foot, bLive ? 1.f : FMath::Clamp(Shown * (0.35f + 0.65f * K), 0.f, 1.f));
			const FLinearColor Line = Lit(Color, (bLive ? 0.75f + 0.5f * Wave(V) : 0.5f) * Shown, View.Ref), Bead = Lit(Hot, (bLive ? 1.9f : 1.2f) * Shown, View.Ref);
			Ribbon(Glow, Top, End, 1.6f, 2.6f, View.Camera, Line, Line, -1);
			Ribbon(Glow, End + UpAxis * 9.0, End - UpAxis * 1.0, 1.f, 6.5f, View.Camera, Bead, Bead, -1);
		}
	}

	void AttackZone(FBSVfxMesh& Glow, const FBSAttackZone& Zone, const FBSFloorPatch& Floor, float Progress, EBSLateKind Kind, const FView& View, const FLinearColor& Color)
	{
		const float K = FMath::Clamp(Progress, 0.f, 1.f);
		if (Kind == EBSLateKind::PearlWire)
		{
			WireOmen(Glow, Zone, Floor, K, View, Color);
			return;
		}
		const bool bArc = Zone.Shape == FBSAttackZone::EShape::Arc;
		const bool bSweep = Kind == EBSLateKind::LongReap;
		const bool bInward = Kind == EBSLateKind::FourFuses || Kind == EBSLateKind::Recall;
		const bool bSlit = Kind == EBSLateKind::None;
		const float Long = Zone.FarCm - Zone.NearCm;
		const float Wide = bArc ? FMath::DegreesToRadians(Zone.HalfAngleDeg * 2.f) * Zone.FarCm : Zone.HalfWidthCm * 2.f;
		const int32 Nu = FMath::Clamp(FMath::RoundToInt(Wide / 45.f), 2, 16), Nv = FMath::Clamp(FMath::RoundToInt(Long / 60.f), 3, 14);
		const float Beat = 0.85f + 0.15f * FMath::Sin(View.TimeS * (10.f + 16.f * K));
		const auto On = [&](float U, float V, float Lift = 3.f) { return Floor.On(ZonePoint(Zone, U, V), Lift); };
		// Chaleur du geste en ce point : une traîne courte derrière le front, puis presque rien (jamais un aplat)
		const float Tail = FMath::Clamp(150.f / FMath::Max(bSweep || bSlit ? Wide : Long, 1.f), 0.16f, 0.6f);
		const auto Taken = [&](float U, float V)
		{
			const float Way = bSweep ? U : bInward ? 1.f - V : bSlit ? FMath::Abs(2.f * U - 1.f) : V;
			const float Behind = K * 1.08f - Way;
			return FMath::Clamp(Behind * 9.f, 0.f, 1.f) * (0.05f + 0.95f * FMath::Square(FMath::Clamp(1.f - Behind / Tail, 0.f, 1.f)));
		};
		const auto Veil = [&](float U, float V) { return Lit(Color, 0.012f + (0.15f + 0.13f * K) * Beat * Taken(U, V), View.Ref); };
		for (int32 I = 0; I < Nu; ++I)
		{
			for (int32 J = 0; J < Nv; ++J)
			{
				const float U0 = static_cast<float>(I) / Nu, U1 = static_cast<float>(I + 1) / Nu, V0 = static_cast<float>(J) / Nv, V1 = static_cast<float>(J + 1) / Nv;
				Pave([&](float U, float V) { return On(FMath::Lerp(U0, U1, U), FMath::Lerp(V0, V1, V)); }, 0.f, 0.f, 1.f, 1.f,
					[&](const FVector& A, const FVector& B, const FVector& C, const FVector& D, float Ua, float Va, float Ub, float Vb)
					{
						const float Pu = FMath::Lerp(U0, U1, Ua), Qu = FMath::Lerp(U0, U1, Ub), Pv = FMath::Lerp(V0, V1, Va), Qv = FMath::Lerp(V0, V1, Vb);
						// Une seule nappe de bruit pour toute la zone : aucun raccord visible d'un carreau à l'autre
						const auto Tex = [&](float U, float V) { return Uv(0.55f * (2.f * U - 1.f), V, 3); };
						Glow.Quad(A, B, C, D, Veil(Pu, Pv), Veil(Qu, Pv), Veil(Qu, Qv), Veil(Pu, Qv), Tex(Pu, Pv), Tex(Qu, Pv), Tex(Qu, Qv), Tex(Pu, Qv));
					});
			}
		}
		// Bords exacts : un trait franc et des braises basses, du premier instant au coup
		const FLinearColor Edge = Lit(Color, 0.5f + 0.35f * K, View.Ref), Ember = Lit(Color, (0.2f + 0.3f * K) * Beat, View.Ref);
		const auto Border = [&](const auto& Point, int32 Bits, int32 Seed)
		{
			for (int32 I = 0; I < Bits; ++I)
			{
				Trace(Point, static_cast<float>(I) / Bits, static_cast<float>(I + 1) / Bits, [&](const FVector& A, const FVector& B, float Ta, float Tb)
				{
					GroundLine(Glow, A, B, 3.4f, 3.4f, Edge, Edge);
					Curtain(Glow, A, B, 8.f + 10.f * K, 8.f + 10.f * K, Ember, Ember, Seed, Ta, Tb);
				});
			}
		};
		Border([&](float T) { return On(T, 1.f); }, Nu, 1);
		if (Zone.NearCm > 1.f || !bArc)
		{
			Border([&](float T) { return On(T, 0.f); }, Nu, 2);
		}
		Border([&](float T) { return On(0.f, T); }, Nv, 4);
		Border([&](float T) { return On(1.f, T); }, Nv, 5);

		// Le front du geste : ce qui avance dit quand, et d'où, ça tombe
		if (K > 0.02f && K < 1.f)
		{
			const FLinearColor Hot = Lit(BSVfxMath::Mix(Color, FLinearColor(1.f, 0.6f, 0.3f), 0.12f), (0.55f + 0.4f * K) * Beat, View.Ref);
			const float High = 16.f + 26.f * K;
			const auto Front = [&](const auto& Point, int32 Bits)
			{
				for (int32 I = 0; I < Bits; ++I)
				{
					Trace(Point, static_cast<float>(I) / Bits, static_cast<float>(I + 1) / Bits, [&](const FVector& A, const FVector& B, float Ta, float Tb)
					{
						Curtain(Glow, A, B, High, High, Hot, Hot, 6, Ta, Tb);
						GroundLine(Glow, A, B, 4.5f, 4.5f, Hot, Hot);
					});
				}
			};
			if (bSweep)
			{
				Front([&](float T) { return On(K, T); }, Nv);
			}
			else if (bSlit)
			{
				Front([&](float T) { return On(0.5f - 0.5f * K, T); }, Nv);
				Front([&](float T) { return On(0.5f + 0.5f * K, T); }, Nv);
			}
			else
			{
				Front([&](float T) { return On(T, bInward ? 1.f - K : K); }, Nu);
			}
		}
		// Rappel et coup d'aile : des chevrons couchés disent dans quel sens on sera emporté
		if (Kind == EBSLateKind::Recall || Kind == EBSLateKind::Gust)
		{
			const float Sense = bInward ? -1.f : 1.f;
			const int32 Lanes = bArc ? 3 : 1;
			for (int32 L = 0; L < Lanes; ++L)
			{
				const float Mid = (static_cast<float>(L) + 0.5f) / static_cast<float>(Lanes);
				for (int32 I = 0; I < 5; ++I)
				{
					const float V = BSVfxMath::Wrap(static_cast<float>(I) / 5.f + Sense * View.TimeS * (0.35f + 0.6f * K), 1.f);
					const float Half = bArc ? 0.1f : 0.3f, Deep = 26.f / FMath::Max(Long, 1.f) * Sense;
					const FLinearColor C = Lit(Color, (0.35f + 0.85f * K) * FMath::Sin(V * PI), View.Ref);
					const FVector Tip = On(Mid, FMath::Clamp(V + Deep, 0.f, 1.f), 6.f);
					for (const float S : {-1.f, 1.f})
					{
						GroundLine(Glow, On(Mid + S * Half, FMath::Clamp(V - Deep, 0.f, 1.f), 6.f), Tip, 2.f, 6.f, BSVfxMath::WithAlpha(C, C.A * 0.3f), C);
					}
				}
			}
		}
	}

	void ZoneBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const TArray<FBSAttackZone>& Zones, const FBSFloorPatch& Floor, EBSLateKind Kind, const FLinearColor& Color)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FLinearColor Dark(0.05f, 0.044f, 0.04f);
		FBSVfxRamp Ramp;
		Ramp.Core = BSVfxMath::Mix(Color, FLinearColor(1.f, 0.85f, 0.7f), 0.45f);
		Ramp.Body = Color;
		Ramp.Deep = BSVfxMath::Mix(Color, FLinearColor(0.05f, 0.01f, 0.01f), 0.6f);
		for (int32 Z = 0; Z < Zones.Num(); ++Z)
		{
			const FBSAttackZone& Zone = Zones[Z];
			const auto At = [&](float U, float V, float Lift) { return Floor.On(ZonePoint(Zone, U, V), Lift); };
			switch (Kind)
			{
			case EBSLateKind::LongReap:
			{
				// La lame passe là où l'annonce a balayé, dans le même sens
				FBSVfxBlade Cut;
				Cut.Center = Floor.On(Zone.Origin, 62.f);
				Cut.Dir = Zone.Dir;
				Cut.R0 = Zone.FarCm - 45.f;
				Cut.R1 = Zone.FarCm - 25.f;
				Cut.HalfDeg = Zone.HalfAngleDeg;
				Cut.WidthCm = 90.f;
				Cut.ThickCm = 12.f;
				Cut.Life = 0.3f;
				Cut.Sweep = 0.4f;
				Cut.Energy = 1.9f;
				Cut.Ramp = Ramp;
				Sim.Add(Cut);
				for (int32 I = 0; I < 6; ++I)
				{
					const float U = (static_cast<float>(I) + 0.5f) / 6.f;
					const FVector Along = BSVfxMath::Yaw(Zone.Dir, Zone.HalfAngleDeg * (2.f * U - 1.f) + 90.f);
					Sim.Burst(Open(Cfg.Bursts.Sparks, 24.f), Emit(4.f, 0.9f, 1.f, 0.8f, 12.f, 1.f, 0.12f * U), At(U, 0.85f, 14.f), Along + UpAxis * 0.35, Color);
					Sim.Burst(Open(Cfg.Bursts.Smoke, 40.f), Emit(1.f, 0.8f, 0.7f, 0.7f, 15.f, 0.4f, 0.12f * U), At(U, 0.75f, 18.f), Along, Dark);
				}
				Lamp(Sim, At(0.5f, 0.7f, 70.f), Color, 1.8f, 520.f, 0.2f);
				break;
			}
			case EBSLateKind::FourFuses:
			{
				// Chaque bras part du corps en même temps : quatre murs de feu, rien entre eux
				const int32 Vents = FMath::Clamp(FMath::RoundToInt((Zone.FarCm - Zone.NearCm) / 75.f), 4, 9);
				for (int32 I = 0; I < Vents; ++I)
				{
					const float V = (static_cast<float>(I) + 0.5f) / static_cast<float>(Vents), Delay = 0.11f * V;
					const float Sway = BSVfxMath::Hash(I + Z * 13, 21) - 0.5f;
					FBSVfxTongue Jet;
					Jet.Base = At(0.5f + 0.35f * Sway, V, 5.f);
					Jet.HeightCm = 165.f - 70.f * V + 40.f * BSVfxMath::Hash(I + Z * 13, 22);
					Jet.RadiusCm = 23.f - 6.f * V;
					Jet.Lean = Zone.Dir * 0.55;
					Jet.Life = 0.36f + 0.12f * BSVfxMath::Hash(I, 24);
					Jet.Energy = 2.5f;
					Jet.DelayS = Delay;
					Jet.Ramp = Ramp;
					Sim.Add(Jet);
					Sim.Burst(Open(Cfg.Bursts.Sparks, 26.f), Emit(4.f, 1.1f, 1.f, 1.f, 16.f, 1.f, Delay), Jet.Base, UpAxis * 0.6 + Zone.Dir, Color);
					Sim.Burst(Cfg.Bursts.Embers, Emit(2.f, 1.f, 1.f, 1.1f, 24.f, 1.f, Delay), Jet.Base, UpAxis, Color);
					Sim.Burst(Open(Cfg.Bursts.Smoke, 38.f), Emit(1.f, 0.9f, 1.f, 1.2f, 18.f, 0.55f, Delay), Jet.Base + UpAxis * 35.0, UpAxis, Dark);
				}
				Sim.Burst(Open(Cfg.Bursts.Debris, 30.f), Emit(5.f, 1.2f, 1.1f, 1.f, 25.f), At(0.5f, 0.05f, 12.f), Zone.Dir + UpAxis * 0.7, Cfg.Stone);
				Lamp(Sim, At(0.5f, 0.55f, 70.f), Color, 2.4f, 480.f, 0.35f);
				if (Z == 0)
				{
					FBSVfxCrater Mark;
					Mark.At = Floor.On(Zone.Origin, 0.f);
					Mark.RadiusCm = 110.f;
					Mark.Life = 5.f;
					Mark.Alpha = 0.55f;
					Sim.Add(Mark);
					Sim.Burst(Cfg.Bursts.Flare, Emit(1.f, 1.f, 1.7f), Mark.At + UpAxis * 70.0, UpAxis, Color);
				}
				break;
			}
			case EBSLateKind::Recall:
				// Tout le sol du couloir glisse vers lui : gravats et poussière à contresens de l'attente
				for (int32 I = 0; I < 7; ++I)
				{
					const float V = (static_cast<float>(I) + 0.5f) / 7.f, U = 0.5f + 0.6f * (BSVfxMath::Hash(I, 31) - 0.5f);
					const float Delay = 0.1f * (1.f - V);
					const FVector Home = Zone.Dir * -1.0;
					Sim.Burst(Open(Cfg.Bursts.Debris, 16.f), Emit(4.f, 1.5f, 1.1f, 0.8f, 30.f, 1.f, Delay), At(U, V, 10.f), Home + UpAxis * 0.28, Cfg.Stone);
					Sim.Burst(Open(Cfg.Bursts.Smoke, 20.f), Emit(1.f, 1.8f, 1.f, 0.8f, 25.f, 0.6f, Delay), At(U, V, 22.f), Home, Dark);
				}
				for (const float U : {0.12f, 0.88f})
				{
					FBSVfxSpear Drag;
					Drag.From = At(U, 1.f, 16.f);
					Drag.Dir = Zone.Dir * -1.0;
					Drag.LengthCm = Zone.FarCm - Zone.NearCm;
					Drag.WidthCm = 11.f;
					Drag.Life = 0.3f;
					Drag.Sweep = 0.5f;
					Drag.Energy = 1.7f;
					Drag.Ramp = Ramp;
					Sim.Add(Drag);
				}
				Lamp(Sim, At(0.5f, 0.1f, 60.f), Color, 2.f, 420.f, 0.25f);
				break;
			case EBSLateKind::Gust:
				for (int32 I = 0; I < 9; ++I)
				{
					const float U = 0.1f + 0.8f * static_cast<float>(I % 3) / 2.f, V = (static_cast<float>(I / 3) + 0.4f) / 3.f;
					const FVector Away = BSVfxMath::Yaw(Zone.Dir, Zone.HalfAngleDeg * (2.f * U - 1.f));
					Sim.Burst(Open(Cfg.Bursts.Smoke, 18.f), Emit(2.f, 2.4f, 1.f, 0.8f, 40.f, 0.6f, 0.12f * V), At(U, V, 40.f), Away + UpAxis * 0.12, FLinearColor(0.09f, 0.08f, 0.075f));
					Sim.Burst(Open(Cfg.Bursts.Debris, 18.f), Emit(2.f, 1.4f, 0.7f, 0.8f, 40.f, 1.f, 0.12f * V), At(U, V, 10.f), Away + UpAxis * 0.25, Cfg.Stone);
				}
				for (const float S : {-1.f, 1.f})
				{
					// Deux coups d'aile, l'un après l'autre
					FBSVfxBlade Wing;
					Wing.Center = Floor.On(Zone.Origin, 75.f + 35.f * S);
					Wing.Dir = Zone.Dir;
					Wing.R0 = 120.f;
					Wing.R1 = Zone.FarCm - 60.f;
					Wing.HalfDeg = Zone.HalfAngleDeg * 0.9f;
					Wing.WidthCm = 42.f;
					Wing.ThickCm = 8.f;
					Wing.Side = 0.f;
					Wing.Life = 0.34f;
					Wing.Energy = 1.1f;
					Wing.DelayS = S > 0.f ? 0.07f : 0.f;
					Wing.Ramp = Ramp;
					Sim.Add(Wing);
				}
				break;
			default:
				// Rémanent : l'entaille se referme d'un coup, de la braise violette au ras du sol
				for (int32 I = 0; I < 7; ++I)
				{
					const float V = (static_cast<float>(I) + 0.5f) / 7.f;
					FBSVfxTongue Rift;
					Rift.Base = At(0.5f, V, 4.f);
					Rift.HeightCm = 95.f + 45.f * BSVfxMath::Hash(I, 41);
					Rift.RadiusCm = FMath::Min(Zone.HalfWidthCm * 0.45f, 26.f);
					Rift.Lean = Zone.Dir * (I % 2 == 0 ? 0.35 : -0.35);
					Rift.Life = 0.3f;
					Rift.Energy = 2.2f;
					Rift.Ramp = Ramp;
					Sim.Add(Rift);
					Sim.Burst(Open(Cfg.Bursts.Sparks, 50.f), Emit(4.f, 0.8f, 1.f, 1.f, 18.f), Rift.Base + UpAxis * 12.0, UpAxis, Color);
				}
				Lamp(Sim, At(0.5f, 0.5f, 60.f), Color, 2.2f, 460.f, 0.3f);
				break;
			}
		}
	}

	// --- Bestiaire ---------------------------------------------------------------------------------------------------

	void CompassThread(FBSVfxMesh& Glow, const FVector& Hand, const FBSAttackZone& Zone, float K, const FView& View, const FLinearColor& Color)
	{
		const FVector Lift = UpAxis * 6.0;
		const FVector Ends[] = {ZonePoint(Zone, 0.5f, 0.f) + Lift, ZonePoint(Zone, 0.5f, 1.f) + Lift};
		const FLinearColor Line = Lit(Color, 0.3f + 0.35f * K, View.Ref), Faint = BSVfxMath::WithAlpha(Line, Line.A * 0.25f);
		for (const FVector& End : Ends)
		{
			Ribbon(Glow, Hand, End, 0.8f, 1.8f, View.Camera, Faint, Line, -1);
		}
		// Une graduation court sur le tracé, d'un bout à l'autre : il mesure, puis il coupe
		const FVector Across(-Zone.Dir.Y, Zone.Dir.X, 0.0);
		const int32 Ticks = FMath::Clamp(FMath::RoundToInt((Zone.FarCm - Zone.NearCm) / 50.f), 3, 26);
		for (int32 I = 0; I <= Ticks; ++I)
		{
			const float V = static_cast<float>(I) / static_cast<float>(Ticks), On = FMath::Clamp((K * 1.6f - V) * 8.f, 0.f, 1.f);
			if (On > 0.f)
			{
				const FVector P = ZonePoint(Zone, 0.5f, V) + Lift;
				const double Half = static_cast<double>(Zone.HalfWidthCm) * (I % 4 == 0 ? 0.55 : 0.28);
				const FLinearColor C = Lit(Color, (0.45f + 0.4f * K) * On, View.Ref);
				GroundLine(Glow, P - Across * Half, P + Across * Half, 1.6f, 1.6f, C, C);
			}
		}
	}

	void ScrapFlight(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FVector& From, const FVector& To, float T, const FView& View)
	{
		const float K = FMath::Clamp(T, 0.f, 1.f), Ease = K * K * (3.f - 2.f * K);
		const auto At = [&](float S) { return Between(From, To, S) + UpAxis * (150.0 * FMath::Sin(S * PI)); };
		const FVector P = At(Ease), Behind = At(FMath::Max(Ease - 0.12f, 0.f));
		// La plaque tourne sur elle-même : du fer sombre, sa tranche encore chaude
		const float Spin = 9.f * K + 1.3f;
		const FVector A(FMath::Cos(Spin), FMath::Sin(Spin), 0.5 * FMath::Sin(Spin * 1.7f)), B(-FMath::Sin(Spin) * 0.6, FMath::Cos(Spin) * 0.6, 0.7 * FMath::Cos(Spin * 1.3f));
		const FVector Ga = A.GetSafeNormal() * 20.0, Gb = B.GetSafeNormal() * 13.0;
		const FLinearColor Iron(0.02f, 0.018f, 0.017f, 0.95f), Ember = Lit(FLinearColor(0.9f, 0.16f, 0.05f), 0.8f, View.Ref);
		const FVector2D Mid(0.0, Crisp);
		Dust.Quad(P - Ga - Gb, P + Ga - Gb * 0.6, P + Ga * 0.8 + Gb, P - Ga * 0.7 + Gb, Iron, Iron, Iron, Iron, Mid, Mid, Mid, Mid);
		Ribbon(Glow, P + Ga - Gb * 0.6, P + Ga * 0.8 + Gb, 1.6f, 1.6f, View.Camera, Ember, Ember, -1);
		Ribbon(Glow, Behind, P, 0.5f, 3.5f, View.Camera, BSVfxMath::WithAlpha(Ember, 0.f), BSVfxMath::WithAlpha(Ember, Ember.A * 0.5f), -1);
	}

	/** Tôles arrachées : elles volent, rebondissent, puis restent couchées au sol à peu près une seconde. */
	static void LoosePlates(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& Way, int32 Count, float Speed, float RadiusCm, float DelayS)
	{
		const FLinearColor Steel(0.27f, 0.25f, 0.23f), Rust(0.24f, 0.13f, 0.075f);
		Sim.Burst(Open(Cfg.Bursts.Rock, 34.f), Emit(static_cast<float>(Count), Speed, 2.9f, 2.2f, RadiusCm, 1.f, DelayS), From, Way, Steel);
		Sim.Burst(Open(Cfg.Bursts.Debris, 42.f), Emit(static_cast<float>(Count) * 1.5f, Speed * 1.1f, 2.6f, 2.5f, RadiusCm, 1.f, DelayS), From, Way, Rust);
	}

	/** Tôle plantée de biais : elle jaillit, tient StayS, puis s'enfonce. */
	static void StuckPlate(FBSVfxSim& Sim, const FVector& Base, const FVector& Lean, float HeightCm, float StayS, float DelayS)
	{
		FBSVfxSpike Sheet;
		Sheet.Base = Base - UpAxis * 6.0;
		Sheet.Dir = (UpAxis * 0.75 + Lean).GetSafeNormal();
		Sheet.HeightCm = HeightCm;
		Sheet.WidthCm = HeightCm * 0.6f;
		Sheet.Rise = 0.07f;
		Sheet.Hold = StayS;
		Sheet.Fall = 0.3f;
		Sheet.DelayS = DelayS;
		Sheet.bSolid = true;
		Sheet.Color = FLinearColor(0.27f, 0.235f, 0.205f);
		Sim.Add(Sheet);
	}

	void BellBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSAttackZone& Zone, const FBSFloorPatch& Floor, const FLinearColor& Color)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FLinearColor Raised(0.23f, 0.2f, 0.175f), Low(0.12f, 0.105f, 0.095f);
		const float Long = Zone.FarCm - Zone.NearCm;
		// Le mur d'air part de la cloche et roule jusqu'au bord : chaque rang se lève quand le front y passe
		constexpr int32 Ranks = 5;
		for (int32 R = 0; R < Ranks; ++R)
		{
			const float V = (static_cast<float>(R) + 0.35f) / static_cast<float>(Ranks), Delay = 0.17f * V;
			const int32 Lanes = 3 + R / 2;
			for (int32 L = 0; L < Lanes; ++L)
			{
				const float U = (static_cast<float>(L) + 0.5f + 0.35f * (BSVfxMath::Hash(R * 7 + L, 71) - 0.5f)) / static_cast<float>(Lanes);
				const FVector Away = BSVfxMath::Yaw(Zone.Dir, Zone.HalfAngleDeg * (2.f * U - 1.f));
				const FVector P = Floor.On(ZonePoint(Zone, U, V), 14.f);
				Sim.Burst(Open(Cfg.Bursts.Smoke, 22.f), Emit(2.f, 1.9f, 1.2f, 1.05f, 34.f, 1.4f, Delay), P + UpAxis * 34.0, Away + UpAxis * 0.22, Raised);
				Sim.Burst(Open(Cfg.Bursts.Smoke, 30.f), Emit(1.f, 0.9f, 1.3f, 1.35f, 40.f, 0.8f, Delay + 0.05f), P, Away + UpAxis * 0.1, Low);
				Sim.Burst(Open(Cfg.Bursts.Debris, 26.f), Emit(2.f, 1.5f, 1.25f, 1.3f, 40.f, 1.f, Delay), P, Away + UpAxis * 0.4, Cfg.Stone);
				if ((R + L) % 2 == 0)
				{
					Sim.Burst(Open(Cfg.Bursts.Rock, 24.f), Emit(1.f, 1.2f, 1.7f, 1.7f, 30.f, 1.f, Delay), P, Away + UpAxis * 0.45, Cfg.Stone);
				}
			}
		}
		// Le front lui-même : un mur d'air déchiré qui se couche vers l'avant et avance rang par rang ; jamais une lame continue
		FBSVfxRamp Ramp;
		Ramp.Core = BSVfxMath::Mix(Color, FLinearColor(0.8f, 0.5f, 0.45f), 0.18f);
		Ramp.Body = BSVfxMath::Mix(Color, Raised, 0.4f);
		Ramp.Deep = BSVfxMath::Mix(Color, FLinearColor(0.05f, 0.02f, 0.02f), 0.6f);
		constexpr int32 Rows = 4;
		for (int32 R = 0; R < Rows; ++R)
		{
			const int32 Rags = 3 + R;
			const float V = 0.14f + 0.2f * static_cast<float>(R), Delay = 0.17f * V;
			for (int32 L = 0; L < Rags; ++L)
			{
				const int32 N = R * 11 + L;
				const float A = BSVfxMath::Hash(N, 83), B = BSVfxMath::Hash(N, 97);
				const float U = (static_cast<float>(L) + 0.5f + 0.5f * (A - 0.5f)) / static_cast<float>(Rags);
				const FVector Away = BSVfxMath::Yaw(Zone.Dir, Zone.HalfAngleDeg * (2.f * U - 1.f));
				FBSVfxTongue Rag;
				Rag.Base = Floor.On(ZonePoint(Zone, U, V + 0.1f * (B - 0.5f)), 4.f);
				Rag.HeightCm = 70.f + 60.f * B;
				Rag.RadiusCm = 34.f + 18.f * A;
				Rag.Lean = Away * (0.75 + 0.35 * static_cast<double>(A));
				Rag.Life = 0.24f + 0.08f * B;
				Rag.Energy = 0.45f + 0.2f * A;
				Rag.DelayS = Delay + 0.03f * B;
				Rag.Ramp = Ramp;
				Rag.Seed = 31 + N;
				Sim.Add(Rag);
			}
		}
		// La poussière chassée devant : elle part avant le front et court plus vite que lui
		for (int32 I = 0; I < 7; ++I)
		{
			const FVector Away = BSVfxMath::Yaw(Zone.Dir, Zone.HalfAngleDeg * (static_cast<float>(I) - 3.f) / 3.4f);
			const FVector Ahead = Floor.On(Zone.Origin + Away * (Zone.NearCm + 0.3f * Long), 20.f);
			Sim.Burst(Open(Cfg.Bursts.Smoke, 16.f), Emit(3.f, 3.4f, 1.15f, 0.8f, 40.f, 1.1f, 0.02f), Ahead, Away + UpAxis * 0.06, Raised);
			Sim.Burst(Open(Cfg.Bursts.Smoke, 20.f), Emit(2.f, 2.2f, 1.35f, 1.f, 46.f, 1.2f, 0.09f), Ahead + Away * (0.3 * static_cast<double>(Long)), Away + UpAxis * 0.16, Raised);
		}
		Lamp(Sim, Floor.On(Zone.Origin + Zone.Dir * (Zone.NearCm + 0.25f * Long), 90.f), Color, 2.6f, 620.f, 0.3f);
	}

	void ClearChime(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Out)
	{
		// « Dans le silence » : un éclat d'acier clair sort du corps, jamais la couleur d'un danger
		const FLinearColor Steel(0.75f, 0.88f, 1.f);
		Sim.Burst(Cfg.Bursts.Flare, Emit(1.f, 1.f, 1.15f, 1.3f), At + Out * 20.0, Out, Steel);
		Sim.Burst(Open(Cfg.Bursts.Sparks, 26.f), Emit(12.f, 1.1f, 1.5f, 1.1f, 8.f), At, Out + UpAxis * 0.25, Steel);
		Sim.Burst(Open(Cfg.Bursts.Debris, 40.f), Emit(4.f, 0.8f, 1.2f, 1.2f, 12.f), At, Out + UpAxis * 0.5, FLinearColor(0.3f, 0.29f, 0.27f));
		Lamp(Sim, At + Out * 40.0, Steel, 1.7f, 360.f, 0.18f);
	}

	void DumpBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSAttackZone& Zone, const FBSFloorPatch& Floor, const FLinearColor& Color)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FLinearColor Raised(0.21f, 0.175f, 0.14f), Low(0.1f, 0.088f, 0.078f);
		const FVector Across(-Zone.Dir.Y, Zone.Dir.X, 0.0);
		const int32 Heaps = FMath::Clamp(FMath::RoundToInt((Zone.FarCm - Zone.NearCm) / 80.f), 4, 10);
		for (int32 I = 0; I < Heaps; ++I)
		{
			const float V = (static_cast<float>(I) + 0.5f) / static_cast<float>(Heaps), Delay = 0.16f * V, U = 0.5f + 0.7f * (BSVfxMath::Hash(I, 61) - 0.5f);
			const FVector P = Floor.On(ZonePoint(Zone, U, V), 12.f);
			const FVector Way = Zone.Dir + UpAxis * 0.6;
			LoosePlates(Sim, Cfg, P, Way, 2, 0.75f, 26.f, Delay);
			Sim.Burst(Open(Cfg.Bursts.Sparks, 40.f), Emit(5.f, 1.f, 1.3f, 1.f, 20.f, 1.f, Delay), P, Way, Color);
			Sim.Burst(Open(Cfg.Bursts.Smoke, 34.f), Emit(2.f, 1.3f, 0.95f, 1.1f, 26.f, 1.05f, Delay), P + UpAxis * 26.0, Way, Raised);
			Sim.Burst(Open(Cfg.Bursts.Smoke, 40.f), Emit(1.f, 0.7f, 1.15f, 1.4f, 30.f, 0.8f, Delay + 0.06f), P, Zone.Dir, Low);
			// Une tôle sur deux reste plantée dans le couloir : on voit où la ferraille est tombée
			const double Turn = I % 2 == 0 ? 0.5 : -0.5;
			StuckPlate(Sim, Floor.On(ZonePoint(Zone, 0.5f + 0.24f * (I % 2 == 0 ? 1.f : -1.f), V), 0.f), Zone.Dir * 0.55 + Across * Turn, 72.f + 34.f * BSVfxMath::Hash(I, 63), 0.85f + 0.3f * BSVfxMath::Hash(I, 64), Delay);
		}
		Lamp(Sim, Floor.On(Zone.Middle(), 70.f), Color, 2.4f, 540.f, 0.3f);
	}

	void ScrapSpill(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, int32 Pieces)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FVector P = At + UpAxis * 130.0;
		const int32 N = FMath::Clamp(Pieces, 1, 5);
		const float Load = static_cast<float>(N);
		const FVector Across(-Dir.Y, Dir.X, 0.0);
		// Des plaques qui dégringolent de haut, pas un souffle : aucun anneau
		LoosePlates(Sim, Cfg, P, Dir + UpAxis * 0.45, 3 * N, 0.8f, 42.f, 0.f);
		for (int32 I = 0; I < 2 * N; ++I)
		{
			const double Far = 70.0 + 120.0 * BSVfxMath::Hash(I, 66), Turn = 2.0 * BSVfxMath::Hash(I, 67) - 1.0;
			const FVector Lean = Dir * 0.4 + Across * Turn;
			StuckPlate(Sim, At + Dir * (Far * 0.8) + Across * (Turn * 120.0), Lean, 64.f + 38.f * BSVfxMath::Hash(I, 68), 0.9f + 0.3f * BSVfxMath::Hash(I, 69), 0.12f + 0.12f * BSVfxMath::Hash(I, 70));
		}
		Sim.Burst(Open(Cfg.Bursts.Sparks, 70.f), Emit(6.f * Load, 1.f, 1.3f, 1.1f, 60.f, 1.f, 0.14f), At + UpAxis * 14.0, UpAxis, FLinearColor(1.f, 0.34f, 0.12f));
		Sim.Burst(Open(Cfg.Bursts.Smoke, 80.f), Emit(2.f + 1.5f * Load, 1.3f, 1.2f, 1.2f, 80.f, 1.f, 0.12f), At + Dir * 60.0 + UpAxis * 24.0, UpAxis + Dir * 0.5, FLinearColor(0.21f, 0.175f, 0.14f));
	}

	// --- Jauge de rupture --------------------------------------------------------------------------------------------

	void PoisePlates(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const TArray<FBSArmorPlate>& Plates, int32 Lost, float Age, double HalfCm, const FView& View)
	{
		const FLinearColor Steel(0.62f, 0.7f, 0.78f);
		const FVector2D T(0.0, Crisp);
		const float Kick = FMath::Clamp(1.f - Age / 0.25f, 0.f, 1.f);
		const bool bOpen = Lost >= FBSArmorPlates::PerSide;
		const double S = HalfCm / 7.5;
		for (int32 N = 0; N < Plates.Num(); ++N)
		{
			const FVector C = Plates[N].At, Out = Plates[N].Out;
			// Posée sur le corps : vue de profil elle s'amincit et s'éteint, de dos elle est cachée
			const float Seen = FMath::Clamp(static_cast<float>(FVector::DotProduct((View.Camera - C).GetSafeNormal(), Out)) * 4.f, 0.f, 1.f);
			if (Seen <= 0.f)
			{
				continue;
			}
			// Écailles penchées qui se recouvrent, comme une épaulière ; elles sautent de gauche à droite
			const FVector Side = FVector::CrossProduct(Out, UpAxis).GetSafeNormal();
			const FVector Up = FVector::CrossProduct(Side, Out);
			const int32 I = N % FBSArmorPlates::PerSide;
			const bool bGone = I < Lost;
			const FVector A0 = C + Side * (-7.5 * S) - Up * (6.0 * S), A1 = C + Side * (3.0 * S) - Up * (7.5 * S);
			const FVector B1 = C + Side * (7.5 * S) + Up * (5.0 * S), B0 = C + Side * (-3.0 * S) + Up * (7.0 * S);
			const FLinearColor Back(0.012f, 0.014f, 0.017f, (bGone ? 0.55f : 0.9f) * Seen);
			Dust.Quad(A0, A1, B1, B0, Back, Back, Back, Back, T, T, T, T);
			const bool bLast = I == Lost - 1;
			if (bGone && !(bLast && Kick > 0.f) && !bOpen)
			{
				continue;
			}
			const float Beat = bOpen ? 0.35f + 0.35f * FMath::Sin(View.TimeS * 18.f) : 0.f;
			const float Energy = Seen * (bGone ? FMath::Max(1.6f * Kick, Beat) : 0.3f + 0.25f * Kick);
			const FLinearColor Low = Lit(Steel, Energy * 0.35f, View.Ref), High = Lit(Steel, Energy, View.Ref);
			const FVector In0 = Between(A0, C, 0.22f), In1 = Between(A1, C, 0.22f), Out1 = Between(B1, C, 0.22f), Out0 = Between(B0, C, 0.22f);
			if (!bGone)
			{
				Glow.Quad(In0, In1, Out1, Out0, Low, Low, High, High, T, T, T, T);
			}
			Ribbon(Glow, B0, B1, static_cast<float>(1.3 * S), static_cast<float>(1.3 * S), View.Camera, High, High, -1);
			Ribbon(Glow, A1, B1, static_cast<float>(1.0 * S), static_cast<float>(1.0 * S), View.Camera, Low, High, -1);
		}
	}

	void PlateBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, bool bBroke)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FLinearColor Steel(0.62f, 0.7f, 0.78f);
		Sim.Burst(Open(Cfg.Bursts.Debris, 60.f), Emit(bBroke ? 16.f : 4.f, bBroke ? 1.2f : 0.8f, bBroke ? 1.1f : 0.8f, 1.f, 25.f), At, UpAxis, FLinearColor(0.16f, 0.17f, 0.19f));
		Sim.Burst(Open(Cfg.Bursts.Sparks, 70.f), Emit(bBroke ? 22.f : 6.f, bBroke ? 1.2f : 0.8f, 1.f, 1.f, 20.f), At, UpAxis, Steel);
		if (!bBroke)
		{
			return;
		}
		// Rupture : huit éclats plats partent du torse, jamais un anneau
		for (int32 I = 0; I < 8; ++I)
		{
			const float A = Pi2 * (static_cast<float>(I) + 0.6f * BSVfxMath::Hash(I, 51)) / 8.f;
			FBSVfxSpear Shard;
			Shard.Dir = FVector(FMath::Cos(A), FMath::Sin(A), 0.55 * (BSVfxMath::Hash(I, 52) - 0.3)).GetSafeNormal();
			Shard.From = At + Shard.Dir * 30.0;
			Shard.LengthCm = 90.f + 70.f * BSVfxMath::Hash(I, 53);
			Shard.WidthCm = 9.f;
			Shard.Life = 0.22f;
			Shard.Energy = 1.6f;
			Shard.Ramp.Core = FLinearColor(0.9f, 0.95f, 1.f);
			Shard.Ramp.Body = Steel;
			Shard.Ramp.Deep = FLinearColor(0.1f, 0.13f, 0.17f);
			Sim.Add(Shard);
		}
		Lamp(Sim, At, Steel, 2.f, 420.f, 0.2f);
	}

	// --- Liens des Élites --------------------------------------------------------------------------------------------

	void Bond(FBSVfxMesh& Glow, const FVector& From, const FVector& To, EBond Kind, const FView& View, const FLinearColor& Color)
	{
		const FVector Run = To - From;
		const float Long = static_cast<float>(Run.Size());
		if (Long < 40.f)
		{
			return;
		}
		if (Kind == EBond::Brace)
		{
			// Des étais, pas un fil : deux jambes de force appuyées au sol derrière le voisin, tournées vers l'Élite, et un moignon de
			// barre de chaque côté. Entre les deux corps, rien : on ne le confond pas avec un fil qui blesse.
			const FVector Dir = BSVfxMath::Flat(Run), Side(-Dir.Y, Dir.X, 0.0);
			const FLinearColor Bar = Lit(Color, 0.75f, View.Ref), Off = BSVfxMath::WithAlpha(Bar, 0.f);
			const FVector Foot = To + Dir * 52.0 - UpAxis * (BondLiftCm - 3.0);
			for (const double S : {-1.0, 1.0})
			{
				const FVector Base = Foot + Side * (S * 30.0), Back = To + Dir * 16.0 + Side * (S * 12.0) - UpAxis * 18.0;
				Ribbon(Glow, Base, Back, 7.f, 4.f, View.Camera, Bar, Bar, -1);
				GroundLine(Glow, Base - Side * 16.0, Base + Side * 16.0, 6.f, 6.f, Bar, Bar);
			}
			const FVector High = UpAxis * 38.0;
			const double Stub = FMath::Min(70.0, static_cast<double>(Long) * 0.3);
			Ribbon(Glow, To - Dir * 30.0 + High, To - Dir * (30.0 + Stub) + High, 7.f, 2.f, View.Camera, Bar, Off, -1);
			Ribbon(Glow, From + Dir * 30.0 + High, From + Dir * (30.0 + Stub) + High, 6.f, 2.f, View.Camera, Bar, Off, -1);
			return;
		}
		const auto At = [&](float T) { return From + Run * T - UpAxis * (22.f * FMath::Sin(T * PI)); };
		constexpr int32 Steps = 10;
		const FLinearColor Thin = Lit(Color, 0.38f, View.Ref);
		for (int32 I = 0; I < Steps; ++I)
		{
			Ribbon(Glow, At(static_cast<float>(I) / Steps), At(static_cast<float>(I + 1) / Steps), 2.2f, 2.2f, View.Camera, Thin, Thin, -1);
		}
		const int32 Marks = FMath::Clamp(FMath::RoundToInt(Long / 90.f), 2, 10);
		for (int32 I = 0; I < Marks; ++I)
		{
			const float Base = static_cast<float>(I) / static_cast<float>(Marks);
			const bool bBack = Kind == EBond::Swap && I % 2 == 1;
			const float T = BSVfxMath::Wrap(Base + (bBack ? -1.f : 1.f) * View.TimeS * (Kind == EBond::Swap ? 0.45f : 0.8f), 1.f);
			const float D = (Kind == EBond::Swap ? 16.f : 7.f) / Long;
			const FLinearColor Head = Lit(Color, 1.3f * FMath::Sin(T * PI), View.Ref), TailTint = BSVfxMath::WithAlpha(Head, Kind == EBond::Swap ? Head.A * 0.8f : 0.f);
			const float Ra = Kind == EBond::Swap ? 5.f : 1.5f, Rb = Kind == EBond::Swap ? 5.f : 9.f;
			Ribbon(Glow, At(FMath::Max(T - D, 0.f)), At(FMath::Min(T + D, 1.f)), Ra, Rb, View.Camera, TailTint, Head, -1);
		}
	}

	void SwapBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To, const FLinearColor& Color)
	{
		const FBSVfxFoeStones Foe(Sim);
		const FVector Run = To - From;
		for (int32 Way = 0; Way < 2; ++Way)
		{
			const FVector A = Way == 0 ? From : To, Dir = (Way == 0 ? Run : Run * -1.0).GetSafeNormal();
			FBSVfxSpear Dart;
			Dart.From = A + FVector(-Dir.Y, Dir.X, 0.0) * 18.0;
			Dart.Dir = Dir;
			Dart.LengthCm = static_cast<float>(Run.Size());
			Dart.WidthCm = 16.f;
			Dart.Life = 0.3f;
			Dart.Sweep = 0.55f;
			Dart.Energy = 1.6f;
			Dart.Ramp.Core = BSVfxMath::Mix(Color, FLinearColor(1.f, 1.f, 1.f), 0.4f);
			Dart.Ramp.Body = Color;
			Dart.Ramp.Deep = BSVfxMath::Mix(Color, FLinearColor(0.01f, 0.03f, 0.03f), 0.7f);
			Sim.Add(Dart);
			Sim.Burst(Open(Cfg.Bursts.Sparks, 60.f), Emit(10.f, 1.f, 1.f, 1.f, 30.f), A, UpAxis, Color);
			Sim.Burst(Open(Cfg.Bursts.Smoke, 70.f), Emit(3.f, 0.8f, 1.f, 0.8f, 35.f, 0.5f), A, UpAxis, FLinearColor(0.05f, 0.05f, 0.05f));
			Lamp(Sim, A, Color, 1.5f, 320.f, 0.22f);
		}
	}
}
