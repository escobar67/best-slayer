#include "Vfx/BSBrokenGround.h"

namespace BSBrokenGroundDetail
{
	using BSBrokenGround::FPiece;
	using BSVfxMath::Hash;

	FBSGroundStone Current;
	FBSGroundCrowd* Crowd = nullptr;
	bool bAllCalm = false;
	/** Au-delà, une dalle ciselée ne se distingue plus. */
	constexpr float CarvedCm = 1600.f;

	double Dot2(const FVector2D& A, const FVector2D& B) { return A.X * B.X + A.Y * B.Y; }
	double Long2(const FVector2D& A) { return FMath::Sqrt(Dot2(A, A)); }
	FVector2D Unit(const FVector2D& A, const FVector2D& Fallback)
	{
		const double L = Long2(A);
		return L > 1.0e-6 ? FVector2D(A.X / L, A.Y / L) : Fallback;
	}
	FVector2D Flat2(const FVector& P) { return FVector2D(P.X, P.Y); }
	FVector Up3(const FVector2D& P, double Z) { return FVector(P.X, P.Y, Z); }

	int32 CellId(int32 I, int32 J, int32 Salt)
	{
		const uint32 H = static_cast<uint32>(I) * 73856093u ^ static_cast<uint32>(J) * 19349663u ^ static_cast<uint32>(Salt) * 83492791u;
		return static_cast<int32>(H & 0xFFFFFu);
	}

	/** Coin commun à quatre dalles, décalé une fois pour toutes. */
	FVector2D Corner(int32 I, int32 J, double Cell)
	{
		const int32 Id = CellId(I, J, 1);
		return FVector2D((I + 0.42 * (Hash(Id, 3) - 0.5)) * Cell, (J + 0.42 * (Hash(Id, 4) - 0.5)) * Cell);
	}

	double Area2(const FPiece& P)
	{
		double A = 0.0;
		for (int32 I = 0; I < P.Num; ++I)
		{
			const FVector2D& U = P.P[I];
			const FVector2D& V = P.P[(I + 1) % P.Num];
			A += U.X * V.Y - U.Y * V.X;
		}
		return 0.5 * A;
	}

	/** Garde le côté Dot(p, N) ≤ D. bRim : la coupe est la limite de la zone. Vrai si elle a retiré quelque chose. */
	bool Clip(FPiece& Piece, const FVector2D& N, double D, bool bRim)
	{
		bool bOut = false;
		for (int32 I = 0; I < Piece.Num; ++I) { bOut |= Dot2(Piece.P[I], N) > D + 1.0e-6; }
		if (!bOut) { return false; }
		FPiece New;
		New.Id = Piece.Id;
		const auto Add = [&New](const FVector2D& P, bool bSide)
		{
			if (New.Num < FPiece::Max) { New.P[New.Num] = P; New.Rim[New.Num++] = bSide; }
		};
		for (int32 I = 0; I < Piece.Num; ++I)
		{
			const FVector2D &A = Piece.P[I], &B = Piece.P[(I + 1) % Piece.Num];
			const double Da = Dot2(A, N) - D, Db = Dot2(B, N) - D;
			const auto Cut = [&]() { const double T = Da / (Da - Db); return FVector2D(A.X + (B.X - A.X) * T, A.Y + (B.Y - A.Y) * T); };
			if (Da <= 0.0)
			{
				Add(A, Piece.Rim[I]);
				if (Db > 0.0) { Add(Cut(), bRim); } // le côté qui suit ce point est la coupe
			}
			else if (Db <= 0.0) { Add(Cut(), Piece.Rim[I]); }
		}
		Piece = New;
		return true;
	}

	void Split(const FPiece& Whole, const FVector2D& Through, const FVector2D& N, FPiece& A, FPiece& B)
	{
		A = Whole;
		B = Whole;
		B.Id = CellId(Whole.Id, 7, 2);
		const double D = Dot2(Through, N);
		Clip(A, N, D, false);
		Clip(B, FVector2D(-N.X, -N.Y), -D, false);
	}

	/** Écart du joint du bord, vers le dehors : une cassure, pas un trait. */
	constexpr double JagCm = 7.0;

	/** Débord d'un côté du bord : la plupart au ras, quelques dalles entières dépassent. */
	double Over(int32 Id, int32 Side, double Cap)
	{
		const double H = Hash(Id, 40 + Side);
		return FMath::Min(1.0 + 21.0 * H * H, Cap);
	}

	struct FCutter
	{
		const FBSGroundShape& S;
		TArray<FPiece>& Out;
		FVector2D C, F, N;
		double Wide; // demi-ouverture, radians
		/** Arêtes du contour rond : leurs directions, en tours croissants (radians). */
		static constexpr int32 MaxSides = 48;
		double Sides[MaxSides];
		int32 SideNum = 0;
		double Cap; // débord permis, joint compris

		FCutter(const FBSGroundShape& InShape, TArray<FPiece>& InOut, float SlackCm) : S(InShape), Out(InOut), C(Flat2(InShape.Center)), Cap(SlackCm > 0.f ? SlackCm : BSBrokenGround::OverOf(InShape))
		{
			const FVector D = BSVfxMath::Flat(InShape.Dir);
			F = FVector2D(D.X, D.Y);
			N = FVector2D(-D.Y, D.X);
			Wide = FMath::DegreesToRadians(static_cast<double>(FMath::Clamp(InShape.HalfDeg, 1.f, 180.f)));
			// Deux arêtes voisines ne s'écartent jamais assez pour que leur coin sorte de la marge
			const double Far = FMath::Max(static_cast<double>(InShape.Along), 1.0);
			const double Most = 2.0 * FMath::Acos(Far / (Far + FMath::Max(0.86 * (Cap - JagCm), 2.0)));
			const double Least = FMath::Clamp(2.0 * PI / ((MaxSides - 2) * Most), 0.45, 1.0);
			double Turned = 2.0 * PI * Hash(InShape.Seed, 31);
			const double End = Turned + 2.0 * PI;
			while (Turned < End - 0.2 * Most && SideNum < MaxSides - 1)
			{
				Sides[SideNum] = Turned;
				Turned += Most * FMath::Lerp(Least, 1.0, static_cast<double>(Hash(InShape.Seed, 32 + SideNum)));
				++SideNum;
			}
			if (End - Sides[SideNum - 1] > Most) { Sides[SideNum] = 0.5 * (End + Sides[SideNum - 1]); ++SideNum; }
		}

		void Keep(const FPiece& P) const
		{
			if (P.Num >= 3 && FMath::Abs(Area2(P)) > 4.0) { Out.Add(P); }
		}

		double WorstGap(const FPiece& P) const
		{
			double G = 0.0;
			for (int32 I = 0; I < P.Num; ++I) { G = FMath::Max(G, static_cast<double>(S.Gap(Up3(P.P[I], 0.0)))); }
			return G;
		}

		void Rect(FPiece P) const
		{
			const FVector2D Axis[2] = {F, N};
			const double Half[2] = {S.Along, S.Across};
			for (int32 K = 0; K < 4 && P.Num >= 3; ++K)
			{
				const double Sign = K % 2 == 0 ? 1.0 : -1.0;
				const FVector2D A(Axis[K / 2].X * Sign, Axis[K / 2].Y * Sign);
				Clip(P, A, Dot2(C, A) + Half[K / 2] + Over(P.Id, K, 0.6 * Cap), true);
			}
			Keep(P);
		}

		/** Couloir aux bouts ronds : une cassure droite tangente au bord le plus proche. */
		void Lane(FPiece P, int32 Turn) const
		{
			if (P.Num < 3) { return; }
			const FPiece Before = P;
			const FVector2D H = P.Heart();
			const double On = S.AxisAt(Up3(H, 0.0));
			const FVector2D Q(C.X + F.X * On, C.Y + F.Y * On);
			const FVector2D Away = Unit(FVector2D(H.X - Q.X, H.Y - Q.Y), N);
			Clip(P, Away, Dot2(Q, Away) + S.Across + (Turn >= 3 ? 0.0 : Over(P.Id, 0, 0.6 * Cap)), true);
			if (Turn < 3 && WorstGap(P) > Cap - JagCm)
			{
				FPiece A, B;
				Split(Before, H, Turn % 2 == 0 ? FVector2D(-Away.Y, Away.X) : Away, A, B);
				Lane(A, Turn + 1);
				Lane(B, Turn + 1);
				return;
			}
			Keep(P);
		}

		void Sector(FPiece P, int32 Turn) const
		{
			if (P.Num < 3) { return; }
			const FPiece Whole = P;
			const FVector2D H = P.Heart();
			const FVector2D Away = Unit(FVector2D(H.X - C.X, H.Y - C.Y), F);
			const FVector2D Side(-Away.Y, Away.X);
			double Lat = 0.0;
			for (int32 I = 0; I < P.Num; ++I) { Lat = FMath::Max(Lat, FMath::Abs(Dot2(FVector2D(P.P[I].X - C.X, P.P[I].Y - C.Y), Side))); }
			const double Rn = S.InnerCm;
			// La coupe droite du trou rogne la corde : on recule d'autant pour ne jamais cacher un point qui blesse
			const double Sag = Rn > 1.0 ? Rn - FMath::Sqrt(FMath::Max(Rn * Rn - Lat * Lat, 0.0)) : 0.0;
			// Le dehors suit les longues arêtes du contour, tangentes au cercle : la forme tient toujours en deçà
			for (int32 I = 0; I < SideNum && P.Num >= 3; ++I)
			{
				const FVector2D Cut(FMath::Cos(Sides[I]), FMath::Sin(Sides[I]));
				if (Dot2(Cut, Away) > 0.0) { Clip(P, Cut, Dot2(C, Cut) + S.Along + 1.0, true); }
			}
			if (P.Num < 3) { return; }
			if (Rn > 1.0) { Clip(P, FVector2D(-Away.X, -Away.Y), -(Dot2(C, Away) + Rn - Sag - Over(P.Id, 1, 6.0)), true); }
			if (Wide < PI - 0.01)
			{
				const double Turnside = Dot2(FVector2D(H.X - C.X, H.Y - C.Y), N) >= 0.0 ? 1.0 : -1.0;
				for (int32 K = 0; K < 2 && P.Num >= 3; ++K)
				{
					const double Sign = K == 0 ? Turnside : -Turnside;
					if (K == 1 && Wide > 0.5 * PI) { break; } // plus d'un demi-tour : seul le bord voisin taille cet éclat
					const FVector2D E(-F.X * FMath::Sin(Wide) + N.X * Sign * FMath::Cos(Wide), -F.Y * FMath::Sin(Wide) + N.Y * Sign * FMath::Cos(Wide));
					Clip(P, E, Dot2(C, E) + Over(P.Id, 2 + K, 0.25 * Cap), true);
				}
				if (Wide <= 0.5 * PI && P.Num >= 3) { Clip(P, FVector2D(-F.X, -F.Y), -Dot2(C, F) + 0.3 * Cap, true); }
			}
			if (P.Num < 3) { return; }
			if (Turn < 3 && WorstGap(P) > Cap - JagCm)
			{
				// Dalle trop large pour cette courbe : on la casse en deux
				FPiece A, B;
				Split(Whole, H, Turn % 2 == 0 ? Side : Away, A, B);
				Sector(A, Turn + 1);
				Sector(B, Turn + 1);
				return;
			}
			Keep(P);
		}

		/** Marque les côtés qui donnent dehors ; vrai si l'éclat dépasse assez peu pour rester entier. */
		bool Whole(FPiece& P) const
		{
			if (WorstGap(P) > Cap - JagCm) { return false; }
			// Hors d'une arête du contour rond : une dalle sur trois dépasse, les autres se taillent
			if (S.Kind == FBSGroundShape::EKind::Sector && Hash(P.Id, 46) > 0.34f)
			{
				for (int32 K = 0; K < SideNum; ++K)
				{
					for (int32 I = 0; I < P.Num; ++I)
					{
						if ((P.P[I].X - C.X) * FMath::Cos(Sides[K]) + (P.P[I].Y - C.Y) * FMath::Sin(Sides[K]) > S.Along + 3.0) { return false; }
					}
				}
			}
			float Most = 0.5f;
			int32 Best = -1;
			for (int32 I = 0; I < P.Num; ++I)
			{
				const FVector2D &A = P.P[I], &B = P.P[(I + 1) % P.Num];
				const float Off = S.Gap(FVector(0.5 * (A.X + B.X), 0.5 * (A.Y + B.Y), 0.0));
				if (Off > Most) { Most = Off; Best = I; }
				// Un côté qui rentre loin dans la zone n'est pas son bord : il ferait un trait vers le cœur
				P.Rim[I] = Off > 0.5f && S.Depth(Up3(A, 0.0)) < 12.f && S.Depth(Up3(B, 0.0)) < 12.f;
			}
			if (Best >= 0) { P.Rim[Best] = true; }
			return true;
		}

		bool Touches(const FPiece& P) const
		{
			return S.Gap(Up3(P.Heart(), 0.0)) <= 0.f || WorstIn(P);
		}

		bool WorstIn(const FPiece& P) const
		{
			for (int32 I = 0; I < P.Num; ++I)
			{
				const FVector2D &A = P.P[I], &B = P.P[(I + 1) % P.Num];
				for (int32 K = 0; K < 6; ++K)
				{
					const double T = K / 6.0;
					if (S.Gap(FVector(A.X + (B.X - A.X) * T, A.Y + (B.Y - A.Y) * T, 0.0)) <= 1.5f) { return true; }
				}
			}
			return false;
		}

		void Take(FPiece P) const
		{
			// Le bord suit les dalles : un éclat qui dépasse peu reste entier, on ne taille que les autres
			if (!Touches(P)) { return; }
			if (Whole(P)) { Keep(P); return; }
			if (S.Kind == FBSGroundShape::EKind::Rect) { Rect(P); return; }
			if (S.Kind == FBSGroundShape::EKind::Lane) { Lane(P, 0); return; }
			if (Wide > 0.5 * PI && Wide < PI - 0.01)
			{
				// Un éclat à cheval sur l'arrière du cône appartient à deux bords : un morceau chacun
				FPiece A, B;
				Split(P, C, N, A, B);
				Sector(A, 0);
				Sector(B, 0);
				return;
			}
			Sector(P, 0);
		}
	};

	/** Quadrilatère de pierre : UV propres à la dalle, en mètres. */
	struct FRock
	{
		FBSVfxMesh& M;
		FVector2D Shift;
		FVector2D Uv(double U, double V) const { return FVector2D(Shift.X + U * 0.01, Shift.Y + V * 0.01); }
		void Fan(const FVector2D* P, const double* Z, int32 Num, const FLinearColor& C) const
		{
			for (int32 I = 1; I + 1 < Num; ++I)
			{
				const FVector2D O = P[0];
				const auto T = [&](int32 K) { return Uv(P[K].X - O.X, P[K].Y - O.Y); };
				M.Tri(Up3(P[0], Z[0]), Up3(P[I], Z[I]), Up3(P[I + 1], Z[I + 1]), C, C, C, T(0), T(I), T(I + 1));
			}
		}
		void Wall(const FVector& A, const FVector& B, const FVector& B2, const FVector& A2, const FLinearColor& High, const FLinearColor& Low) const
		{
			const double L = (B - A).Size();
			M.Quad(A, B, B2, A2, High, High, Low, Low, Uv(0, A.Z), Uv(L, B.Z), Uv(L, B2.Z), Uv(0, A2.Z));
		}
	};

	/** Polygone resserré de In cm (approché vers le cœur : les éclats sont convexes). */
	int32 Shrink(const FPiece& P, double In, FVector2D* To)
	{
		const FVector2D H = P.Heart();
		for (int32 I = 0; I < P.Num; ++I)
		{
			const FVector2D D(H.X - P.P[I].X, H.Y - P.P[I].Y);
			const double L = FMath::Max(Long2(D), 1.0), K = FMath::Min(In / L, 0.45);
			To[I] = FVector2D(P.P[I].X + D.X * K, P.P[I].Y + D.Y * K);
		}
		return P.Num;
	}

	FLinearColor Heated(const FLinearColor& C, float Heat) { return BSVfxMath::WithAlpha(C, FMath::Clamp(Heat, 0.f, 1.f)); }

	/** Au soleil, un bleu clair ou un violet se perd sur la pierre claire : on les creuse. */
	FLinearColor Pigment(const FLinearColor& C)
	{
		const float Cold = BSVfxMath::SmoothStep(0.35f, 0.75f, C.B - C.R) * BSVfxMath::SmoothStep(0.f, 0.2f, C.G - C.R);
		const float Rift = BSVfxMath::SmoothStep(0.f, 0.2f, C.R - C.G) * BSVfxMath::SmoothStep(0.35f, 0.75f, C.B - C.G);
		FLinearColor O = C;
		O.R *= FMath::Lerp(1.f, 0.1f, Cold);
		O.G *= FMath::Lerp(1.f, 0.3f, Cold) * FMath::Lerp(1.f, 0.3f, Rift);
		O.B *= FMath::Lerp(1.f, 0.8f, Rift);
		return O;
	}
}

FVector2D BSBrokenGround::FPiece::Heart() const
{
	FVector2D H(0.0, 0.0);
	for (int32 I = 0; I < Num; ++I) { H = FVector2D(H.X + P[I].X / Num, H.Y + P[I].Y / Num); }
	return H;
}

bool BSBrokenGround::FPiece::HasRim() const
{
	for (int32 I = 0; I < Num; ++I) { if (Rim[I]) { return true; } }
	return false;
}

double FBSGroundShape::AxisAt(const FVector& P) const
{
	const FVector F = BSVfxMath::Flat(Dir);
	const double Half = FMath::Max(static_cast<double>(Along - Across), 0.0);
	return FMath::Clamp((P.X - Center.X) * F.X + (P.Y - Center.Y) * F.Y, -Half, Half);
}

float FBSGroundShape::Depth(const FVector& P) const
{
	if (Kind == EKind::Lane)
	{
		const FVector Off = P - Center - BSVfxMath::Flat(Dir) * AxisAt(P);
		return Across - static_cast<float>(FMath::Sqrt(Off.X * Off.X + Off.Y * Off.Y));
	}
	const FVector F = BSVfxMath::Flat(Dir);
	const double X = (P.X - Center.X) * F.X + (P.Y - Center.Y) * F.Y, Y = (P.Y - Center.Y) * F.X - (P.X - Center.X) * F.Y;
	if (Kind == EKind::Rect) { return static_cast<float>(FMath::Min(Along - FMath::Abs(X), Across - FMath::Abs(Y))); }
	const double R = FMath::Sqrt(X * X + Y * Y);
	double D = Along - R;
	if (InnerCm > 1.f) { D = FMath::Min(D, R - InnerCm); }
	if (HalfDeg < 179.5f)
	{
		const double Off = FMath::DegreesToRadians(static_cast<double>(HalfDeg)) - FMath::Abs(FMath::Atan2(Y, X));
		D = FMath::Min(D, Off >= 0.5 * PI ? R : R * FMath::Sin(FMath::Max(Off, -0.5 * PI)));
	}
	return static_cast<float>(D);
}

float FBSGroundShape::Gap(const FVector& P) const
{
	if (Kind == EKind::Lane) { return FMath::Max(-Depth(P), 0.f); }
	const FVector F = BSVfxMath::Flat(Dir);
	const double X = (P.X - Center.X) * F.X + (P.Y - Center.Y) * F.Y, Y = FMath::Abs((P.Y - Center.Y) * F.X - (P.X - Center.X) * F.Y);
	if (Kind == EKind::Rect)
	{
		const double Gx = FMath::Max(FMath::Abs(X) - Along, 0.0), Gy = FMath::Max(Y - Across, 0.0);
		return static_cast<float>(FMath::Sqrt(Gx * Gx + Gy * Gy));
	}
	const double R = FMath::Sqrt(X * X + Y * Y), A = FMath::DegreesToRadians(static_cast<double>(FMath::Min(HalfDeg, 180.f)));
	if (HalfDeg >= 179.5f || FMath::Atan2(Y, X) <= A) { return static_cast<float>(FMath::Max(FMath::Max(R - Along, InnerCm - R), 0.0)); }
	// Hors de l'ouverture : distance au segment du bord
	const double Ex = FMath::Cos(A), Ey = FMath::Sin(A), T = FMath::Clamp(X * Ex + Y * Ey, static_cast<double>(InnerCm), static_cast<double>(Along));
	return static_cast<float>(FMath::Sqrt(FMath::Square(X - Ex * T) + FMath::Square(Y - Ey * T)));
}

float FBSGroundShape::Deepest() const
{
	if (Kind != EKind::Sector) { return FMath::Min(Along, Across); }
	float D = InnerCm > 1.f ? 0.5f * (Along - InnerCm) : Along;
	if (HalfDeg < 90.f)
	{
		const float S = FMath::Sin(FMath::DegreesToRadians(HalfDeg));
		D = FMath::Min(D, Along * S / (1.f + S));
	}
	else if (HalfDeg < 179.5f) { D = FMath::Min(D, 0.5f * Along); }
	return FMath::Max(D, 1.f);
}

float FBSGroundShape::AreaM2() const
{
	return (Kind != EKind::Sector ? 4.f * Along * Across : FMath::DegreesToRadians(FMath::Min(HalfDeg, 180.f)) * (Along * Along - InnerCm * InnerCm)) * 1.0e-4f;
}

float BSBrokenGround::OverOf(const FBSGroundShape& Shape) { return FMath::Clamp(0.28f * Shape.Deepest(), 9.f, OverCm); }

float BSBrokenGround::CellCm(float AreaM2)
{
	return AreaM2 < 6.f ? 54.f : AreaM2 < 16.f ? 66.f : AreaM2 < 60.f ? 80.f : AreaM2 < 140.f ? 105.f : 145.f;
}

void BSBrokenGround::Pieces(const FBSGroundShape& Shape, TArray<FPiece>& Out, float SideCm, float SlackCm)
{
	using namespace BSBrokenGroundDetail;
	const double Cell = SideCm > 0.f ? SideCm : CellCm(Shape.AreaM2());
	const FVector F = BSVfxMath::Flat(Shape.Dir);
	double Hx = Shape.Along, Hy = Shape.Along;
	if (Shape.Kind != FBSGroundShape::EKind::Sector)
	{
		Hx = FMath::Abs(F.X) * Shape.Along + FMath::Abs(F.Y) * Shape.Across;
		Hy = FMath::Abs(F.Y) * Shape.Along + FMath::Abs(F.X) * Shape.Across;
	}
	const FCutter Cutter(Shape, Out, SlackCm);
	const double Reach = 0.75 * Cell + OverCm;
	const int32 I0 = FMath::FloorToInt(static_cast<float>((Shape.Center.X - Hx) / Cell - 0.3)), I1 = FMath::FloorToInt(static_cast<float>((Shape.Center.X + Hx) / Cell + 0.3));
	const int32 J0 = FMath::FloorToInt(static_cast<float>((Shape.Center.Y - Hy) / Cell - 0.3)), J1 = FMath::FloorToInt(static_cast<float>((Shape.Center.Y + Hy) / Cell + 0.3));
	for (int32 I = I0; I <= I1; ++I)
	{
		for (int32 J = J0; J <= J1; ++J)
		{
			if (Shape.Gap(FVector((I + 0.5) * Cell, (J + 0.5) * Cell, 0.0)) > Reach) { continue; }
			FPiece Whole;
			Whole.Id = CellId(I, J, 5);
			Whole.Num = 4;
			Whole.P[0] = Corner(I, J, Cell);
			Whole.P[1] = Corner(I + 1, J, Cell);
			Whole.P[2] = Corner(I + 1, J + 1, Cell);
			Whole.P[3] = Corner(I, J + 1, Cell);
			if (Hash(Whole.Id, 6) > 0.72f) { Cutter.Take(Whole); continue; }
			// Cassure : une corde de travers, près du milieu
			const double A = PI * Hash(Whole.Id, 7);
			const FVector2D H = Whole.Heart();
			const FVector2D Through(H.X + 0.3 * Cell * (Hash(Whole.Id, 8) - 0.5), H.Y + 0.3 * Cell * (Hash(Whole.Id, 9) - 0.5));
			FPiece Left, Right;
			Split(Whole, Through, FVector2D(FMath::Cos(A), FMath::Sin(A)), Left, Right);
			Cutter.Take(Left);
			Cutter.Take(Right);
		}
	}
}

float BSBrokenGround::RiseAt(const FBSGroundShape& Shape, EBSGroundOrder Order, const FVector& P)
{
	const FVector F = BSVfxMath::Flat(Shape.Dir);
	const float X = static_cast<float>((P.X - Shape.Center.X) * F.X + (P.Y - Shape.Center.Y) * F.Y), Y = static_cast<float>((P.Y - Shape.Center.Y) * F.X - (P.X - Shape.Center.X) * F.Y);
	const bool bRect = Shape.Kind != FBSGroundShape::EKind::Sector;
	float K = 0.f;
	switch (Order)
	{
	case EBSGroundOrder::Along:
	case EBSGroundOrder::Against:
		K = bRect ? 0.5f + 0.5f * X / FMath::Max(Shape.Along, 1.f) : (FMath::Sqrt(X * X + Y * Y) - Shape.InnerCm) / FMath::Max(Shape.Along - Shape.InnerCm, 1.f);
		K = Order == EBSGroundOrder::Against ? 1.f - K : K;
		break;
	case EBSGroundOrder::Sweep:
		K = bRect ? 0.5f + 0.5f * Y / FMath::Max(Shape.Across, 1.f) : 0.5f + 0.5f * FMath::RadiansToDegrees(FMath::Atan2(Y, X)) / FMath::Max(Shape.HalfDeg, 1.f);
		break;
	case EBSGroundOrder::Closing:
		K = 1.f - FMath::Abs(Y) / FMath::Max(bRect ? Shape.Across : Shape.Along, 1.f);
		break;
	default:
		// Part de surface déjà franchie depuis le bord : autant de dalles se lèvent à chaque instant, la zone est une jauge
		K = FMath::Clamp(Shape.Depth(P) / Shape.Deepest(), 0.f, 1.f);
		K = 1.f - (1.f - K) * (1.f - K * (bRect ? FMath::Min(Shape.Along, Shape.Across) / FMath::Max(Shape.Along, FMath::Max(Shape.Across, 1.f)) : Shape.InnerCm > 0.f ? 0.f : 1.f));
	}
	return FMath::Clamp(K, 0.f, 1.f);
}

void BSBrokenGround::UseStone(const FBSGroundStone& InStone) { BSBrokenGroundDetail::Current = InStone; }
const FBSGroundStone& BSBrokenGround::Stone() { return BSBrokenGroundDetail::Current; }

float BSBrokenGround::PaintOf(int32 Id, float BareShare)
{
	const float Luck = BSVfxMath::Hash(Id, 68);
	return Luck < BareShare ? 0.05f + 0.15f * Luck / FMath::Max(BareShare, 0.01f) : FMath::Lerp(0.45f, 1.2f, (Luck - BareShare) / FMath::Max(1.f - BareShare, 0.01f));
}
void BSBrokenGround::UseCalm(bool bOn) { BSBrokenGroundDetail::bAllCalm = bOn; }
bool BSBrokenGround::IsCalm() { return BSBrokenGroundDetail::bAllCalm; }
void BSBrokenGround::UseCrowd(FBSGroundCrowd* InCrowd) { BSBrokenGroundDetail::Crowd = InCrowd; }

int32 FBSGroundCrowd::FSeen::Cost(int32 Detail) const
{
	// Sommets d'une dalle levée, mesurés (BestSlayer.Sol.Foule.LePrixDUneDalle)
	constexpr int32 PerSlab[LastDetail + 1] = {77, 53, 19, 19};
	return (Rim + (Detail < LastDetail ? Heart : 0)) * PerSlab[Detail] + Rim * (Detail < LastDetail ? 14 : 3); // dents et débris du bord
}

float FBSGroundCrowd::Away(const FBSGroundShape& Shape, const FVector& Camera) const
{
	const auto Off = [&Shape](const FVector& P) { const float Gap = Shape.Gap(P); return Gap > 0.f ? Gap : -FMath::Max(Shape.Depth(P), 0.f); };
	return bHero ? FMath::Min(Off(Hero), Off(Camera)) : Off(Camera);
}

void FBSGroundCrowd::Note(float AwayCm, int32 Rim, int32 Heart)
{
	const int32 Floor = FloorOf(AwayCm);
	FSeen& One = Seen.AddDefaulted_GetRef();
	One.Away = AwayCm;
	One.Rim = Rim;
	One.Heart = Heart;
	Given[AwayCm < NearCm ? 0 : 1] += One.Cost(FMath::Max(DetailOf(AwayCm, 0), Floor));
}

int32 FBSGroundCrowd::DetailOf(float AwayCm, int32 Id) const
{
	const float At = AwayCm + 300.f * (BSVfxMath::Hash(Id, 90) - 0.5f);
	if (At <= FMath::Min(Limits[0], BSBrokenGroundDetail::CarvedCm)) { return 0; }
	return At <= Limits[1] ? 1 : At <= Limits[2] ? 2 : LastDetail;
}

int32 FBSGroundCrowd::FloorOf(float AwayCm) const
{
	if (Seen.Num() < Known) { return 0; }
	const int32 Eighths = Given[AwayCm < NearCm ? 0 : 1] * 8 / BSBrokenGround::FullVertices;
	return Eighths < 2 ? 0 : Eighths < 3 ? 1 : Eighths < 4 ? 2 : LastDetail;
}

float FBSGroundCrowd::FOmen::LeftS() const
{
	// Jauge pas encore mesurée, ou arrêtée : une seconde, l'ordre de grandeur d'une annonce
	return FMath::Min((1.f - K) / (Rate > 0.02f ? Rate : 1.f), 5.f);
}

float FBSGroundCrowd::FTurn::CoverAt(const FVector& P) const
{
	float C = 0.f;
	for (const FOver& One : Over) { C = FMath::Max(C, One.Weight * FMath::Clamp(One.Shape.Depth(P) / 20.f + 0.5f, 0.f, 1.f)); }
	return C;
}

float FBSGroundCrowd::FTurn::CoverOf(const BSBrokenGround::FPiece& Piece, double Z) const
{
	float C = 0.f;
	for (const FOver& One : Over)
	{
		// Coins et milieux des côtés, tous dans la même voisine : à cheval sur deux, il resterait un trou entre elles
		float Least = 1.f;
		for (int32 I = 0; I < Piece.Num && Least > 0.f; ++I)
		{
			const FVector2D& A = Piece.P[I];
			const FVector2D& B = Piece.P[(I + 1) % Piece.Num];
			const float Depth = FMath::Min(One.Shape.Depth(FVector(A.X, A.Y, Z)), One.Shape.Depth(FVector(0.5 * (A.X + B.X), 0.5 * (A.Y + B.Y), Z)));
			Least = FMath::Min(Least, FMath::Clamp(Depth / 10.f, 0.f, 1.f));
		}
		C = FMath::Max(C, One.Weight * Least);
	}
	return C;
}

FBSGroundCrowd::FTurn FBSGroundCrowd::TurnOf(const FBSGroundShape& Shape, const TArray<FVector>& Places, float Progress, float TimeS, float Out)
{
	// La même zone à l'image d'avant : même forme, au même endroit ou presque, une jauge qui n'a pas reculé, sauf un petit recalage du réseau
	int32 Self = -1;
	double Best = 90.0;
	for (int32 I = 0; I < Before.Num(); ++I)
	{
		const FOmen& Old = Before[I];
		const double Off = (Old.Shape.Center - Shape.Center).Size() + FMath::Abs(Old.Shape.Along - Shape.Along) + 200.0 * FMath::Abs(Progress - Old.K);
		if (Old.Shape.Kind == Shape.Kind && Progress > Old.K - SlipK && Off < Best) { Best = Off; Self = I; }
	}
	FOmen Now;
	Now.Shape = Shape;
	Now.K = Progress;
	Now.TimeS = TimeS;
	Now.Out = Out;
	if (Self >= 0)
	{
		const FOmen& Old = Before[Self];
		const float Dt = TimeS - Old.TimeS;
		// Aucune annonce ne dure moins d'un quart de seconde : au-delà, c'est un recalage de la jauge, pas sa vitesse
		float Rate = Dt > 0.001f ? FMath::Clamp((Progress - Old.K) / Dt, 0.f, FastestRate) : Old.Rate;
		const bool bKnown = Old.Rate > 0.f && Old.Age > 0.12f;
		if (bKnown) { Rate = FMath::Clamp(Rate, Old.Rate / 1.5f, Old.Rate * 1.5f); }
		Now.Rate = Old.Rate > 0.f ? FMath::Lerp(Old.Rate, Rate, bKnown ? 0.15f : 0.4f) : Rate;
		Now.Age = Old.Age + FMath::Clamp(Dt, 0.f, 0.1f);
	}
	FTurn Turn;
	const float Left = Now.LeftS();
	for (int32 I = 0; I < Before.Num(); ++I)
	{
		const FOmen& Other = Before[I];
		if (I == Self || (Other.Shape.Center - Shape.Center).Size() > static_cast<double>(Other.Shape.Along + Other.Shape.Across + Shape.Along + Shape.Across)) { continue; }
		int32 In = 0;
		for (const FVector& P : Places) { In += Other.Shape.Depth(P) > 0.f ? 1 : 0; }
		// Un vingtième de sa surface suffit à compter ; en dessous, l'effet s'éteint sans saut
		const float Part = static_cast<float>(In) / static_cast<float>(FMath::Max(Places.Num(), 1));
		const float Met = FMath::Min(20.f * Part, 1.f);
		if (Met <= 0.f) { continue; }
		const float Gap = Left - Other.LeftS();
		// Une zone qui vient de naître ou qui retombe prend et rend sa place en douceur
		const float First = Met * Other.Out * FMath::Clamp(Other.Age / 0.15f, 0.f, 1.f) * BSVfxMath::SmoothStep(SameBeatS, 0.28f, Gap);
		if (First > 0.f)
		{
			FTurn::FOver& One = Turn.Over.AddDefaulted_GetRef();
			One.Shape = Other.Shape;
			One.Weight = First;
			// Elle cède le terrain commun ; ailleurs elle ne baisse qu'à la mesure de ce qu'on lui prend
			Turn.Share = FMath::Min(Turn.Share, FMath::Lerp(1.f, LeastShare, First * FMath::Min(Part / 0.35f, 1.f)));
		}
		Turn.Lead = FMath::Max(Turn.Lead, Met * Other.Out * BSVfxMath::SmoothStep(SameBeatS, 0.28f, -Gap));
	}
	Turn.Lead *= Turn.Share;
	Omens.Add(Now);
	return Turn;
}

void FBSGroundCrowd::Share(int32 Budget, float* Out) const
{
	for (int32 D = 0; D < LastDetail; ++D) { Out[D] = NoLimit; }
	int32 Left = Budget;
	for (const FSeen& One : Seen) { Left -= One.Cost(LastDetail); } // chaque zone a d'abord son contour
	// Part du reste que les dalles de chaque détail peuvent prendre : les zones moyennes en gardent aussi
	const float Part[LastDetail] = {0.6f, 0.85f, 1.f};
	const int32 Free = FMath::Max(Left, 0);
	int32 Spent = 0, Detail = 0;
	for (int32 I = 0; I < Seen.Num() && Detail < LastDetail; ++I)
	{
		const FSeen& One = Seen[I];
		const auto Extra = [&One](int32 D) { return One.Cost(One.Away > BSBrokenGroundDetail::CarvedCm ? FMath::Max(D, 1) : D) - One.Cost(LastDetail); };
		const auto Fits = [&](int32 D) { return Spent + Extra(D) <= (I == 0 ? Free : static_cast<int32>(Part[D] * Free)); };
		while (Detail < LastDetail && !Fits(Detail)) { Out[Detail++] = I > 0 ? 0.5f * (Seen[I - 1].Away + One.Away) : One.Away - 150.f; }
		if (Detail < LastDetail) { Spent += Extra(Detail); }
	}
}

void FBSGroundCrowd::Open(const FVector& InHero)
{
	Hero = InHero;
	bHero = true;
	Seen.Sort([](const FSeen& A, const FSeen& B) { return A.Away < B.Away; });
	float Tight[LastDetail], Loose[LastDetail];
	Share(BSBrokenGround::FullVertices, Tight);
	Share(BSBrokenGround::FullVertices * 4 / 5, Loose);
	const float Last = Seen.Num() > 0 ? Seen.Last().Away + 300.f : 0.f;
	int32 Now = 0;
	for (const FSeen& One : Seen) { Now += One.Cost(DetailOf(One.Away, 0)); }
	const bool bFlood = Now > BSBrokenGround::FullVertices * 3 / 2;
	for (int32 D = 0; D < LastDetail; ++D)
	{
		// Entre les deux partages, la limite ne bouge pas : le rang d'une zone peut changer sans que ses dalles clignotent
		const float Want = FMath::Clamp(Limits[D], FMath::Min(Loose[D], Tight[D]), Tight[D]);
		if (Want >= Limits[D]) { Limits[D] = Limits[D] >= Last ? NoLimit : FMath::Min(Want, Limits[D] + 25.f); }
		else { Limits[D] = bFlood ? Want : FMath::Max(Want, FMath::Min(Limits[D], Last) - 60.f); }
	}
	Known = Seen.Num();
	Given[0] = Given[1] = 0;
	Seen.Reset();
	Before = Omens;
	Omens.Reset();
}

void BSBrokenGround::Slab(const FPiece& Piece, const double* FloorZ, const FVector2D& Uphill, float RiseCm, float Heat, const FLinearColor& Hot, float Tint, int32 Lod, FBSVfxMesh& Rock, const FVector* Eye, float BackCm)
{
	using namespace BSBrokenGroundDetail;
	const FBSGroundStone& Place = Stone();
	const int32 Id = Piece.Id;
	const FRock R{Rock, FVector2D(4.0 * Hash(Id, 50), 4.0 * Hash(Id, 51))};
	// Le trou d'abord : la terre rouge sous la dalle, là où elle s'est décollée
	double Z[FPiece::Max], High[FPiece::Max], Low[FPiece::Max];
	for (int32 I = 0; I < Piece.Num; ++I) { Z[I] = FloorZ[I] + 0.8 + 0.5 * Hash(Id, 52); }
	const FLinearColor Pit = BSVfxMath::Mix(Hot, FLinearColor(0.f, 0.f, 0.f), 0.35f);
	if (Lod < 2) { R.Fan(Piece.P, Z, Piece.Num, Heated(Pit, 0.55f * Heat)); }

	FVector2D Rim[FPiece::Max], Top[FPiece::Max];
	Shrink(Piece, 2.2 + BackCm, Rim);
	double Near = 1.0e9, Far = -1.0e9;
	for (int32 I = 0; I < Piece.Num; ++I) { const double D = Dot2(Rim[I], Uphill); Near = FMath::Min(Near, D); Far = FMath::Max(Far, D); }
	const double Thick = FMath::Lerp(7.0, 12.0, static_cast<double>(Hash(Id, 53)));
	// Couchée d'un côté, levée de l'autre : elle bascule, elle ne monte pas comme un ascenseur
	for (int32 I = 0; I < Piece.Num; ++I)
	{
		const double K = (Dot2(Rim[I], Uphill) - Near) / FMath::Max(Far - Near, 1.0);
		High[I] = FloorZ[I] + 1.5 + RiseCm * (0.16 + 0.84 * K);
		Low[I] = FMath::Max(High[I] - Thick, FloorZ[I] + 1.0);
	}
	const float Shade = 0.82f + 0.36f * Hash(Id, 54);
	FLinearColor Face = BSVfxMath::Mix(Place.Stone, FLinearColor(0.f, 0.f, 0.f), 1.f - Shade / 1.18f);
	Face = BSVfxMath::Mix(Face, Pigment(Hot) * 0.42f, Tint);
	const FLinearColor Worn = BSVfxMath::Mix(Face, FLinearColor(0.5f, 0.48f, 0.46f), 0.22f);
	const FLinearColor Crust = BSVfxMath::Mix(Face, FLinearColor(0.f, 0.f, 0.f), 0.35f);
	const float Skin = (0.06f + 0.3f * Place.Early) * Heat * Tint; // un rien de lueur dans la teinte du soleil
	int32 Num = Piece.Num;
	if (Lod == 0)
	{
		// Arête usée : un chanfrein clair qui prend la lumière
		Shrink(Piece, 5.6 + BackCm, Top);
		double Crown[FPiece::Max];
		for (int32 I = 0; I < Num; ++I) { Crown[I] = High[I] + 1.3; }
		for (int32 I = 0; I < Num; ++I)
		{
			const int32 J = (I + 1) % Num;
			R.Wall(Up3(Top[I], Crown[I]), Up3(Top[J], Crown[J]), Up3(Rim[J], High[J]), Up3(Rim[I], High[I]), Heated(Worn, Skin), Heated(Worn, Skin));
		}
		R.Fan(Top, Crown, Num, Heated(Face, Skin));
	}
	else { R.Fan(Rim, High, Num, Heated(Face, Skin)); }
	for (int32 I = 0; I < Num; ++I)
	{
		const int32 J = (I + 1) % Num;
		const double Open = FMath::Max(High[I] - FloorZ[I], High[J] - FloorZ[J]);
		if (Open < 3.0) { continue; }
		const float Burn = Heat * FMath::Lerp(0.3f, 1.f, Hash(Id, 90 + I)); // chaque tranche brûle à sa façon : jamais un mur de lumière uni
		if (Lod >= 2)
		{
			// Dalle simple : une seule tranche jusqu'au sol, la même silhouette vue de loin
			const FVector2D Heart = Piece.Heart(), Mid(0.5 * (Rim[I].X + Rim[J].X), 0.5 * (Rim[I].Y + Rim[J].Y));
			if (Eye && Dot2(FVector2D(Mid.X - Heart.X, Mid.Y - Heart.Y), FVector2D(Eye->X - Mid.X, Eye->Y - Mid.Y)) < 0.0) { continue; }
			R.Wall(Up3(Rim[I], High[I]), Up3(Rim[J], High[J]), Up3(Rim[J], FloorZ[J]), Up3(Rim[I], FloorZ[I]), Heated(Crust, 0.f), Heated(Hot, 0.9f * Burn));
			continue;
		}
		// Tranche : croûte froide en haut, incandescente en bas ; dessous, la lumière sort du sol
		R.Wall(Up3(Rim[I], High[I]), Up3(Rim[J], High[J]), Up3(Rim[J], Low[J]), Up3(Rim[I], Low[I]), Heated(Crust, 0.f), Heated(Hot, 0.8f * Burn));
		if (Low[I] > FloorZ[I] + 1.5 || Low[J] > FloorZ[J] + 1.5)
		{
			const FVector2D H = Piece.Heart();
			const float Deep = FMath::Clamp(30.f / static_cast<float>(Open), 0.45f, 1.f); // haut levée, elle laisse voir de l'ombre, pas un panneau de lumière
			const auto In = [&H](const FVector2D& P) { return FVector2D(P.X + 0.12 * (H.X - P.X), P.Y + 0.12 * (H.Y - P.Y)); };
			R.Wall(Up3(Rim[I], Low[I]), Up3(Rim[J], Low[J]), Up3(In(Rim[J]), FloorZ[J]), Up3(In(Rim[I]), FloorZ[I]), Heated(Hot, Heat * Deep), Heated(Pit, 0.5f * Heat));
		}
	}
}

namespace BSBrokenGroundDetail
{
	/** Sol sous chaque sommet : la pente se suit ; à cheval sur une marche, l'éclat reste à la hauteur de son cœur. */
	void Ground(const FPiece& Piece, const BSBrokenGround::FFloor& Floor, const FVector& Heart, double* Z)
	{
		const double Mid = Floor ? static_cast<double>(Floor(Heart)) : Heart.Z;
		double Off = 0.0;
		for (int32 I = 0; I < Piece.Num; ++I)
		{
			Z[I] = Floor ? static_cast<double>(Floor(Up3(Piece.P[I], Heart.Z))) : Mid;
			Off = FMath::Max(Off, FMath::Abs(Z[I] - Mid) - 0.6 * Long2(FVector2D(Piece.P[I].X - Heart.X, Piece.P[I].Y - Heart.Y)));
		}
		for (int32 I = 0; I < Piece.Num && Off > 0.0; ++I) { Z[I] = Mid; }
	}
}

void BSBrokenGround::Splinter(FBSVfxMesh& Glow, const FVector& At, const FVector& Dir, float LengthCm, float Spin, float Heat, const FLinearColor& Hot, int32 Id)
{
	using namespace BSBrokenGroundDetail;
	FBSVfxMesh& Rock = Glow.Stone ? *Glow.Stone : Glow;
	FVector U, V;
	BSVfxMath::Basis(Dir, U, V);
	const FVector A = U * FMath::Cos(Spin) + V * FMath::Sin(Spin), B = V * FMath::Cos(Spin) - U * FMath::Sin(Spin);
	const double L = LengthCm, W = L * FMath::Lerp(0.16, 0.26, static_cast<double>(Hash(Id, 81)));
	const FVector Tip = At + Dir * (L * 0.62), Tail = At - Dir * (L * 0.38);
	const FVector Mid[4] = {At + A * W, At + B * (W * 0.55), At - A * (W * 0.8), At - B * (W * 0.7)};
	const FLinearColor Cold = Heated(BSVfxMath::Mix(Stone().Stone, Hot * 0.4f, 0.25f + 0.5f * Stone().Day), 0.12f * Heat), Lit = Heated(Hot, Heat);
	const FVector2D T(4.0 * Hash(Id, 82), 4.0 * Hash(Id, 83)), T1(T.X + L * 0.01, T.Y), T2(T.X, T.Y + 0.1);
	for (int32 I = 0; I < 4; ++I)
	{
		// La pointe chauffe, le talon reste de pierre
		Rock.Tri(Mid[I], Mid[(I + 1) % 4], Tip, Cold, Cold, Lit, T, T2, T1);
		Rock.Tri(Mid[(I + 1) % 4], Mid[I], Tail, Cold, Cold, Cold, T, T2, T1);
	}
}

namespace BSBrokenGroundDetail
{
	/** Relief du bord par paquets de 1,3 m, 0 à 1 : de hautes dents puis des creux, jamais une margelle égale. */
	float BlockOf(const FVector2D& P)
	{
		return Hash(CellId(FMath::FloorToInt(static_cast<float>(P.X / 130.0)), FMath::FloorToInt(static_cast<float>(P.Y / 130.0)), 9), 1);
	}

	/** Dent dressée au bord : une esquille à quatre pans, froide en haut sauf une veine qui monte jusqu'à la pointe. De loin, elle dépasse les jambes. */
	void Tooth(const FVector& Foot, const FVector2D& Lean, float HeightCm, float WidthCm, float Heat, const FLinearColor& Face, const FLinearColor& Hot, int32 Id, FBSVfxMesh& Rock)
	{
		const FVector Tip = Foot + FVector(Lean.X, Lean.Y, HeightCm);
		const double Turned = 2.0 * PI * Hash(Id, 84);
		FVector P[4], Q[4];
		for (int32 I = 0; I < 4; ++I)
		{
			const double A = Turned + 0.5 * PI * I, R = WidthCm * (I % 2 == 0 ? 0.62 : 0.34) * FMath::Lerp(0.8, 1.1, static_cast<double>(Hash(Id, 85 + I)));
			const FVector Out(FMath::Cos(A) * R, FMath::Sin(A) * R, 0.0);
			P[I] = Foot + Out - FVector(0.0, 0.0, 2.0);
			// Le corps reste large jusqu'aux deux tiers, puis casse net : une dalle debout, pas un cône
			const double Up = FMath::Lerp(0.5, 0.82, static_cast<double>(Hash(Id, 90 + I)));
			Q[I] = Foot + Out * 0.72 + FVector(Lean.X, Lean.Y, HeightCm) * Up;
		}
		const FVector2D T(4.0 * Hash(Id, 95), 4.0 * Hash(Id, 96));
		const FVector2D T1(T.X + WidthCm * 0.01, T.Y), T2(T1.X, T.Y + HeightCm * 0.007), T3(T.X, T2.Y);
		const int32 Vein = FMath::FloorToInt(3.99f * Hash(Id, 97));
		const FLinearColor Cold = Heated(Face, 0.f), Dim = Heated(BSVfxMath::Mix(Face, FLinearColor(0.f, 0.f, 0.f), 0.3f), 0.f);
		for (int32 I = 0; I < 4; ++I)
		{
			const int32 J = (I + 1) % 4;
			const bool bVein = I == Vein || I == (Vein + 2) % 4;
			const FLinearColor Low = Heated(bVein ? Hot : BSVfxMath::Mix(Face, Hot, 0.6f), (bVein ? 0.8f : 0.3f) * Heat), High = bVein ? Heated(BSVfxMath::Mix(Face, Hot, 0.55f), 0.26f * Heat) : I % 2 == 0 ? Cold : Dim;
			Rock.Quad(P[I], P[J], Q[J], Q[I], Low, Low, High, High, T, T1, T2, T3);
			Rock.Tri(Q[I], Q[J], Tip, High, High, Cold, T3, T2, T);
		}
	}

	/** Éclat soulevé au-dessus du bord : trois faces de pierre, le dessous chauffé par la fente. Il se voit entre les jambes d'une foule. */
	void Chip(const FVector& At, float SizeCm, float Spin, float Heat, const FLinearColor& Face, const FLinearColor& Hot, int32 Id, FBSVfxMesh& Rock)
	{
		const FVector Tip = At + FVector((Hash(Id, 84) - 0.5) * SizeCm, (Hash(Id, 85) - 0.5) * SizeCm, SizeCm * 0.75);
		FVector Foot[3];
		for (int32 I = 0; I < 3; ++I)
		{
			const double A = Spin + 2.0 * PI * (I + 0.5 * Hash(Id, 86 + I)) / 3.0, R = SizeCm * FMath::Lerp(0.35, 0.62, static_cast<double>(Hash(Id, 89 + I)));
			Foot[I] = At + FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, -SizeCm * 0.35 * Hash(Id, 92 + I));
		}
		const FVector2D T(4.0 * Hash(Id, 95), 4.0 * Hash(Id, 96)), T1(T.X + SizeCm * 0.01, T.Y), T2(T.X, T.Y + SizeCm * 0.01);
		const FLinearColor Cold = Heated(Face, 0.f), Low = Heated(BSVfxMath::Mix(Face, Hot, 0.5f), 0.45f * Heat), Under = Heated(Hot, Heat);
		for (int32 I = 0; I < 3; ++I) { Rock.Tri(Foot[I], Foot[(I + 1) % 3], Tip, Low, Low, Cold, T, T1, T2); }
		Rock.Tri(Foot[2], Foot[1], Foot[0], Under, Under, Under, T, T1, T2);
	}

	/** Un pan de la nappe qui déborde. Les couleurs suivent le lieu, pas le pan : des veines vives entre des creux presque noirs. */
	void Boil(const FPiece& Piece, const double* FloorZ, const FBSGroundShape& Shape, const FBSGroundLook& Look, float Out, FBSVfxMesh& Rock)
	{
		const FLinearColor Dark = BSVfxMath::Mix(Look.Color * 0.1f, FLinearColor(0.f, 0.f, 0.f), 0.35f);
		const float Slow = Look.bCalm ? 0.f : Look.TimeS;
		const FVector2D H = Piece.Heart();
		// 0 dans un creux, 1 sur une veine : deux ondes croisées qui glissent lentement
		const auto Vein = [&](const FVector2D& P)
		{
			const double X = P.X - Shape.Center.X, Y = P.Y - Shape.Center.Y;
			const float A = FMath::Sin(static_cast<float>(X * 0.043 + Y * 0.019) + Slow * 0.9f), B = FMath::Sin(static_cast<float>(Y * 0.051 - X * 0.027) - Slow * 0.6f);
			return BSVfxMath::SmoothStep(0.3f, 1.f, 1.f - FMath::Abs(A + B) * 1.05f);
		};
		const auto Tone = [&](float K) { return Heated(BSVfxMath::Mix(Dark, Look.Color * 0.8f, K), Out * Look.Share * FMath::Lerp(0.02f, 0.42f, K)); };
		// La nappe gonfle vers le milieu et passe par-dessus la margelle
		const auto Swell = [&](const FVector2D& P)
		{
			const float In = BSVfxMath::SmoothStep(0.f, 90.f, FMath::Max(Shape.Depth(Up3(P, Shape.Center.Z)), 0.f));
			return 1.6 + static_cast<double>(In * Out) * (17.0 + 4.0 * FMath::Sin(static_cast<float>((P.X - P.Y) * 0.05) + Slow * 2.1f));
		};
		FVector2D Edge[FPiece::Max];
		double High[FPiece::Max];
		for (int32 I = 0; I < Piece.Num; ++I)
		{
			// Le bord est mangé d'un côté, pas de l'autre : jamais un cercle
			const bool bOuter = Piece.Rim[I] || Piece.Rim[(I + Piece.Num - 1) % Piece.Num];
			const double Bite = bOuter ? 0.42 * Hash(Piece.Id, 90 + I) : 0.0;
			Edge[I] = FVector2D(FMath::Lerp(Piece.P[I].X, H.X, Bite), FMath::Lerp(Piece.P[I].Y, H.Y, Bite));
			High[I] = FloorZ[I] + Swell(Edge[I]);
		}
		double Floor = 0.0;
		for (int32 I = 0; I < Piece.Num; ++I) { Floor += FloorZ[I] / Piece.Num; }
		const FVector Mid = Up3(H, Floor + Swell(H));
		const FRock R{Rock, FVector2D(4.0 * Hash(Piece.Id, 60), 4.0 * Hash(Piece.Id, 51))};
		const FLinearColor Heart = Tone(Vein(H));
		for (int32 I = 0; I < Piece.Num; ++I)
		{
			const int32 J = (I + 1) % Piece.Num;
			Rock.Tri(Mid, Up3(Edge[I], High[I]), Up3(Edge[J], High[J]), Heart, Tone(Vein(Edge[I])), Tone(Vein(Edge[J])), R.Uv(0, 0), R.Uv(Edge[I].X - H.X, Edge[I].Y - H.Y), R.Uv(Edge[J].X - H.X, Edge[J].Y - H.Y));
		}
		// Une bulle sur deux pans : elle enfle, s'amincit, crève, et une autre monte plus tard
		if (Hash(Piece.Id, 91) > 0.55f) { return; }
		const float Beat = Look.bCalm ? 0.35f + 0.4f * Hash(Piece.Id, 92) : FMath::Fmod(Look.TimeS * FMath::Lerp(0.8f, 1.5f, Hash(Piece.Id, 93)) + Hash(Piece.Id, 92), 1.f);
		if (Beat > 0.86f) { return; }
		const float Grow = FMath::Sin(0.5f * PI * FMath::Min(Beat / 0.7f, 1.f));
		const double Wide = FMath::Lerp(9.0, 30.0, static_cast<double>(FMath::Square(Hash(Piece.Id, 94)))) * Grow * Out;
		if (Wide < 1.5) { return; }
		constexpr int32 Sides = 7;
		const FLinearColor Foot = Tone(0.1f), Side = Tone(0.55f), Cap = Heated(Look.Color, Out * Look.Share * FMath::Lerp(0.35f, 0.75f, Beat));
		const auto Ring = [&](int32 I, double Share, double Rise)
		{
			const double A = 2.0 * PI * I / Sides + Piece.Id;
			return Mid + FVector(FMath::Cos(A) * Wide * Share, FMath::Sin(A) * Wide * Share, Wide * Rise);
		};
		const FVector Top = Mid + FVector(0.0, 0.0, Wide * 0.95);
		for (int32 I = 0; I < Sides; ++I)
		{
			Rock.Quad(Ring(I, 1.0, -0.05), Ring(I + 1, 1.0, -0.05), Ring(I + 1, 0.72, 0.66), Ring(I, 0.72, 0.66), Foot, Foot, Side, Side, R.Uv(I * 8, 0), R.Uv(I * 8 + 8, 0), R.Uv(I * 8 + 8, 10), R.Uv(I * 8, 10));
			Rock.Tri(Ring(I, 0.72, 0.66), Ring(I + 1, 0.72, 0.66), Top, Side, Side, Cap, R.Uv(I * 8, 10), R.Uv(I * 8 + 8, 10), R.Uv(I * 8 + 4, 18));
		}
	}
}

void BSBrokenGround::Build(const FBSGroundShape& Shape, const FBSGroundLook& InLook, const FFloor& Floor, const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow)
{
	using namespace BSBrokenGroundDetail;
	FBSGroundLook Look = InLook;
	Look.bCalm |= IsCalm();
	const float Out = Look.Release > 0.f ? 1.f - BSVfxMath::SmoothStep(0.12f, 0.95f, Look.Release) : 1.f;
	if (Out <= 0.01f || Look.Share <= 0.01f) { return; }
	TArray<FPiece> All;
	const float Size = Look.SideCm > 0.f ? Look.SideCm : CellCm(Shape.AreaM2());
	Pieces(Shape, All, Size);
	FBSVfxMesh& Rock = Glow.Stone ? *Glow.Stone : Glow;
	const FBSGroundStone& Place = Stone();
	const float Far = FMath::Max(static_cast<float>(Long2(FVector2D(Shape.Center.X - Camera.X, Shape.Center.Y - Camera.Y))) - FMath::Max(Shape.Along, Shape.Across), 0.f);
	const float Away = Crowd ? Crowd->Away(Shape, Camera) : Far;
	const int32 Coarse = Crowd ? Crowd->FloorOf(Away) : 0;
	int32 RimUp = 0, HeartUp = 0;
	const float K = FMath::Clamp(Look.Progress, 0.f, 1.f);
	const float Now = Look.bPersistent ? 0.f : BSVfxMath::SmoothStep(0.8f, 1.f, K);
	const float Blast = Look.Release > 0.f && !Look.bCalm ? Look.Flash * FMath::Exp(-Look.Release * 7.f) : 0.f;
	const float Tint = FMath::Lerp(0.05f, 0.62f, Place.Day);
	// Vue rasante : de loin, les dalles se dressent davantage, sinon la zone n'est plus qu'un trait
	const float Remote = FMath::Clamp((Far - 350.f) / 900.f, 0.f, 1.f);
	float Stand = Look.Height * (1.f + 0.55f * Remote);
	const float StandBare = Stand;
	// Zones qui se croisent : la première à tomber garde le terrain commun, plus haute et plus vive ; les autres couvent
	FBSGroundCrowd::FTurn Turn;
	if (Crowd && !Look.bPersistent && !Look.bEdgeOnly)
	{
		TArray<FVector> Places;
		for (const FPiece& Piece : All) { Places.Add(Up3(Piece.Heart(), Shape.Center.Z)); }
		Turn = Crowd->TurnOf(Shape, Places, K, Look.TimeS, Out);
		Look.Share = FMath::Min(Look.Share, Turn.Share);
		Stand *= Turn.Share * (1.f + 0.35f * Turn.Lead);
	}
	for (const FPiece& Piece : All)
	{
		const FVector2D H = Piece.Heart();
		const FVector At = Up3(H, Shape.Center.Z);
		double Z[FPiece::Max];
		Ground(Piece, Floor, At, Z);
		const bool bRim = Piece.HasRim();
		if (Look.bEdgeOnly && !bRim) { continue; }
		const FLinearColor& Hot = bRim && Look.RimColor.A > 0.f ? Look.RimColor : Look.Color;
		const float Ember = Look.RimColor.A > 0.f && !bRim ? 1.f : Look.Glow;
		const float Luck = Hash(Piece.Id, 60);
		const float Way = RiseAt(Shape, Look.Order, At);
		const float Block = bRim ? BlockOf(H) : 0.f;
		const bool bUp = Luck < (bRim ? FMath::Lerp(0.5f, 0.86f, Block) : Look.bLiquid ? 0.12f : 0.56f) && FMath::Abs(Area2(Piece)) > 260.0;
		RimUp += bUp && bRim ? 1 : 0;
		HeartUp += bUp && !bRim ? 1 : 0;
		// À cheval sur la limite de la voisine, elle reste : sombre, mais tout ce qui blesse garde sa dalle
		const float Taken = Turn.CoverOf(Piece, Shape.Center.Z);
		if (Taken > 0.94f) { continue; }
		const float Bare = 1.f - FMath::Lerp(Taken, Turn.CoverAt(At), 0.6f);
		const int32 Lod = Crowd ? FMath::Max(Crowd->DetailOf(Away, Piece.Id), Coarse) : Away > CarvedCm ? 1 : 0;
		// Le bord se lit dès la première image ; le cœur se lève dalle après dalle jusqu'au coup
		const float Climb = FMath::Clamp((K - 0.86f * Way + 0.05f) / 0.14f, 0.f, 1.f);
		const float Pop = Climb * (1.f + 0.35f * FMath::Sin(PI * Climb));
		// Quelques dalles du cœur sont déjà décollées au départ : la zone n'est jamais une couronne vide
		const float Early = bRim ? 0.42f : Luck < 0.36f ? FMath::Lerp(0.55f, 0.25f, Way) : 0.f;
		// Le bord grandit jusqu'au coup, le cœur se lève d'un geste
		const float Lift = Look.bPersistent ? 0.8f : bRim ? FMath::Lerp(Early, 1.f, 0.3f * Pop + 0.7f * K) : FMath::Lerp(Early, 1.f, Pop);
		if (bRim && !Look.bPersistent && !Look.bEdgeOnly && Lod < FBSGroundCrowd::LastDetail && Hash(Piece.Id, 97) < 0.42f)
		{
			// Débris décollés du bord : ils montent avec la jauge, sautent au coup, et restent dans la marge montrée
			const float Rise = FMath::Lerp(14.f, 78.f, FMath::Pow(Hash(Piece.Id, 98), 1.7f)) * (1.f + 0.7f * Remote) * Look.Height * (0.4f + 0.6f * K) * Out * Bare * Look.Share;
			const float Bob = Look.bCalm ? 0.f : 3.5f * FMath::Sin(Look.TimeS * 2.6f + 9.f * Luck), Small = FMath::Lerp(12.f, 30.f, FMath::Square(Hash(Piece.Id, 99))) * FMath::Clamp(Size / 66.f, 0.8f, 1.3f);
			const float Glare = Bare * Ember * Look.Share * Out * (0.35f + 0.3f * K + 0.35f * Now);
			Chip(FVector(H.X, H.Y, Z[0] + Rise + Bob + 40.f * Blast), Small * (0.4f + 0.6f * Out) * FMath::Clamp(Shape.Deepest() / 90.f, 0.35f, 1.f), Look.bCalm ? 6.f * Luck : 6.f * Luck + 0.7f * Look.TimeS, Glare, BSVfxMath::Mix(Place.Stone, Hot * 0.42f, Tint), Hot, Piece.Id, Rock);
		}
		if (bRim && !Look.bPersistent && Hash(Piece.Id, 100) < (Lod < FBSGroundCrowd::LastDetail ? 0.2f : 0.1f) && FMath::Abs(Area2(Piece)) > 500.0)
		{
			// Un piège au repos garde les siennes, basses : on voit sa place sans le croire armé. De loin elles se dressent bien plus : le bord doit se lire au-dessus des jambes d'une foule
			const float High = FMath::Lerp(34.f, 80.f, Hash(Piece.Id, 101)) * Look.Height * (1.f + 1.3f * Remote) * Stand / FMath::Max(StandBare, 0.01f);
			const float Grown = FMath::Lerp(0.4f, 1.f, K) * Out * Bare;
			const FVector2D In = Unit(FVector2D(Shape.Center.X - H.X, Shape.Center.Y - H.Y), FVector2D(1, 0));
			const double Side = 0.5 * (Hash(Piece.Id, 102) - 0.5), Bend = High * Grown * FMath::Lerp(0.05, 0.3, static_cast<double>(Hash(Piece.Id, 103)));
			const float Slim = FMath::Clamp(Shape.Deepest() / 90.f, 0.35f, 1.f); // une bande étroite n'a que de fines esquilles
			const float Glare = Bare * Ember * Look.Share * Out * (0.4f + 0.25f * K + 0.35f * Now + 0.4f * Blast + 0.14f * Turn.Lead);
			const float Shake = Look.bCalm ? 0.f : Now * 1.6f * FMath::Sin(Look.TimeS * 47.f + 6.f * Luck);
			Tooth(FVector(H.X, H.Y, Z[0]), FVector2D((In.X - In.Y * Side) * Bend, (In.Y + In.X * Side) * Bend), High * Grown + Shake + 26.f * Blast, FMath::Lerp(22.f, 40.f, Hash(Piece.Id, 104)) * (0.5f + 0.5f * Grown) * Slim, Glare,
				BSVfxMath::Mix(Place.Stone, Pigment(Hot) * 0.42f, Tint), Hot, Piece.Id, Rock);
			continue;
		}
		if (bUp && (bRim || Lod < FBSGroundCrowd::LastDetail) && Lift > 0.03f)
		{
			// Levée côté dehors sur le bord, au hasard dedans
			const float A = 2.f * PI * Hash(Piece.Id, 61);
			FVector2D Uphill(FMath::Cos(A), FMath::Sin(A));
			if (bRim)
			{
				const FVector P = At;
				const FVector2D Slope(Shape.Depth(P - FVector(6, 0, 0)) - Shape.Depth(P + FVector(6, 0, 0)), Shape.Depth(P - FVector(0, 6, 0)) - Shape.Depth(P + FVector(0, 6, 0)));
				const FVector2D O = Unit(Slope, Uphill);
				// Une sur trois bascule de travers et montre son dos de pierre : la tranche ardente ne fait pas le tour
				const double Askew = Hash(Piece.Id, 64) < 0.36f ? 2.6 : 0.55;
				Uphill = Unit(FVector2D(O.X + Askew * Uphill.X, O.Y + Askew * Uphill.Y), O);
			}
			const float Tall = Stand * (bRim ? FMath::Lerp(10.f, 66.f, FMath::Pow(Hash(Piece.Id, 62), 2.6f)) * FMath::Lerp(FMath::Lerp(0.45f, 1.1f, Remote), FMath::Lerp(1.2f, 1.5f, Remote), Block) : FMath::Lerp(9.f, 32.f, Hash(Piece.Id, 62))) * FMath::Clamp(Size / 80.f, 0.7f, 1.25f);
			const float Shake = Look.bCalm ? 0.f : Now * 1.6f * FMath::Sin(Look.TimeS * 47.f + 6.f * Luck);
			const float Jump = Blast * FMath::Lerp(8.f, 34.f, Hash(Piece.Id, 63)) * FMath::Sin(PI * FMath::Min(Look.Release * 2.2f + 0.15f, 1.f));
			// Une dalle à peine tiède à côté d'une dalle ardente : le bord ne fait jamais une ligne de lumière continue
			const float Warm = FMath::Lerp(bRim ? FMath::Lerp(0.14f, 0.55f, Remote) : 0.4f, 1.f, Hash(Piece.Id, 67));
			const float Paint = PaintOf(Piece.Id, bRim ? 0.45f : 0.42f);
			const float Heat = Bare * Ember * Warm * Look.Share * Out * (0.34f + Place.Early * (1.f - K) * (bRim ? 1.f : 0.6f) + 0.3f * K * Climb + 0.36f * Now + 0.14f * Turn.Lead + 0.4f * Blast) * (Paint < 0.3f ? 0.55f : 1.f) * (Look.bCalm || !Look.bPersistent ? 1.f : 0.85f + 0.15f * FMath::Sin(Look.TimeS * 2.3f + 9.f * Luck));
			Slab(Piece, Z, Uphill, FMath::Max((Tall * Lift * Out + Shake) * Bare + Jump, 2.f), Heat, Hot, Tint * FMath::Min(1.f, 0.55f + 0.45f * Look.Share) * Paint, Lod, Rock, &Camera, bRim ? 20.f * FMath::Square(Hash(Piece.Id, 105)) : 0.f);
			if (bRim && Lod == 0 && EnergyRef > 0.f)
			{
				// Lueur qui sort de la fente, côté dehors
				const float E = Bare * Ember * Warm * Warm * Look.Share * Out * (0.10f + 0.16f * K + 0.22f * Now + 0.5f * Blast) / EnergyRef;
				for (int32 I = 0; I < Piece.Num; ++I)
				{
					if (!Piece.Rim[I]) { continue; }
					const FVector A0 = Up3(Piece.P[I], Z[I] + 2.0), B0 = Up3(Piece.P[(I + 1) % Piece.Num], Z[(I + 1) % Piece.Num] + 2.0), Rise(0, 0, Tall * Lift * Out + 9.f);
					const FLinearColor C = BSVfxMath::WithAlpha(Hot, E), Zero = BSVfxMath::WithAlpha(Hot, 0.f);
					const FVector2D Crisp(0.0, -1.0);
					Glow.Quad(A0, B0, B0 + Rise, A0 + Rise, C, C, Zero, Zero, Crisp, Crisp, Crisp, Crisp);
				}
			}
			continue;
		}
		if (Look.bBoil) { Boil(Piece, Z, Shape, Look, Out, Rock); }
		else if (Look.bLiquid)
		{
			double Zs[FPiece::Max];
			for (int32 I = 0; I < Piece.Num; ++I) { Zs[I] = Z[I] + 1.6 + 0.02 * Hash(Piece.Id, 65); }
			const float Wave = Look.bCalm ? 0.5f : 0.5f + 0.5f * FMath::Sin(Look.TimeS * 1.6f + 6.28f * Luck);
			const FRock R{Rock, FVector2D(4.0 * Luck, 4.0 * Hash(Piece.Id, 51))};
			R.Fan(Piece.P, Zs, Piece.Num, Heated(Look.Color * 0.55f, Out * Look.Share * (0.16f + 0.10f * Wave)));
		}
		// Dalle restée couchée : le sol du lieu, et le joint rouge du côté de la limite
		if (!bRim) { continue; }
		for (int32 I = 0; I < Piece.Num; ++I)
		{
			if (!Piece.Rim[I]) { continue; }
			const FVector2D A = Piece.P[I], B = Piece.P[(I + 1) % Piece.Num];
			const double L = Long2(FVector2D(B.X - A.X, B.Y - A.Y));
			if (L < 3.0) { continue; }
			// Le joint se coude vers le dehors et change de largeur : une cassure, pas un trait
			const FVector2D Off = Unit(FVector2D(B.Y - A.Y, A.X - B.X), FVector2D(1, 0));
			const double Way2 = Dot2(Off, FVector2D(H.X - A.X, H.Y - A.Y)) > 0.0 ? -1.0 : 1.0;
			const double T = FMath::Lerp(0.3, 0.7, static_cast<double>(Hash(Piece.Id, 66 + I))), Jag = Way2 * (JagCm - 0.5) * Hash(Piece.Id, 70 + I);
			const auto Bend = [&](double J) { return FVector2D(A.X + (B.X - A.X) * T + Off.X * J, A.Y + (B.Y - A.Y) * T + Off.Y * J); };
			const FVector2D M = Bend(Shape.Gap(Up3(Bend(Jag), 0.0)) <= OverOf(Shape) ? Jag : 0.0);
			const double Wm = -Way2 * FMath::Lerp(5.0, 13.0, static_cast<double>(Hash(Piece.Id, 74 + I))), Za = Z[I] + 1.8, Zb = Z[(I + 1) % Piece.Num] + 1.8, Zm = 0.5 * (Za + Zb);
			const FVector2D Mi(M.X + Off.X * Wm, M.Y + Off.Y * Wm);
			const FLinearColor C = Heated(Hot, FMath::Lerp(0.6f, 1.f, Hash(Piece.Id, 67)) * Bare * Ember * Look.Share * Out * (0.4f + 0.25f * K + 0.35f * Now + 0.4f * Blast));
			const FVector2D T0(4.0 * Luck, 4.0 * Hash(Piece.Id, 51)), T1(T0.X + L * T * 0.01, T0.Y), T2(T0.X + L * 0.01, T0.Y), T3(T1.X, T1.Y + 0.1);
			Rock.Tri(Up3(A, Za), Up3(M, Zm), Up3(Mi, Zm), C, C, C, T0, T1, T3);
			Rock.Tri(Up3(M, Zm), Up3(B, Zb), Up3(Mi, Zm), C, C, C, T1, T2, T3);
		}
	}
	if (Crowd) { Crowd->Note(Away, RimUp, HeartUp); }
}
