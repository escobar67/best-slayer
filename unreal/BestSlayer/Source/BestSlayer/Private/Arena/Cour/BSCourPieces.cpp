#include "BSCourPieces.h"

#include <algorithm>
#include <cmath>

namespace BSCourPieces
{
	using namespace BSCourMesh;
	using EMat = EBSCourMat;

	void Column(FCourBuilder& M, const FCourFrame& F, const FVector& Foot, double Height, double Width, EMat Mat, bool bBroken, bool bFar)
	{
		const FCourFrame C = F.Moved(Foot.X, Foot.Y, Foot.Z);
		const double W = Width;
		const EMat Round = Mat == EMat::Basalte ? Mat : EMat::Fut;   // fûts sans joints verticaux : les assises sont modelées
		const double Tone = 0.4 + 0.25 * CourHash(C.O.X * 1.3 + C.O.Z * 0.7);
		M.Stone(Mat, C, FVector(0, 0.2, 0), FVector(W * 1.38, 0.4, W * 1.38), 0.05, Tone * 0.85);
		M.Stone(Mat, C, FVector(0, 0.5, 0), FVector(W * 1.2, 0.2, W * 1.2), 0.03, Tone);
		// tore, gorge, tore : la base attique prend la lumière rasante des braseros
		M.Lathe(Round, C, {{W * 0.62, 0.6}, {W * 0.67, 0.66}, {W * 0.62, 0.73}, {W * 0.53, 0.78}, {W * 0.56, 0.85}, {W * 0.46, 0.92}}, bFar ? 10 : 16, true, Tone);
		const double Neck = bBroken ? Height : Height - 0.95;
		// noyau à huit pans, assises de hauteurs inégales
		double Y = 0.9;
		int32 Course = 0;
		while (Y < Neck - 0.01)
		{
			const double H = std::min(Neck - Y, 0.75 + 0.5 * CourHash(Course * 2.3 + C.O.X + C.O.Z * 0.3));
			const double R = W * (0.43 + 0.012 * CourHash(Course * 5.1 + C.O.Z));
			const double Sh = Tone + 0.18 * (CourHash(Course * 1.9 + C.O.X) - 0.5);
			M.Lathe(Round, C, {{R - 0.018, Y}, {R, Y + 0.02}, {R, Y + H - 0.02}, {R - 0.018, Y + H}}, 8, false, Sh, 0.0, 0.5);
			Y += H;
			++Course;
		}
		for (int32 k = 0; k < 8; ++k)
		{
			const double A = CourTau * k / 8.0;
			const bool bMain = k % 2 == 0;
			if (bFar && !bMain)
			{
				continue;   // à dix mètres, seules les quatre grosses colonnettes se lisent
			}
			const double R = W * (bMain ? 0.45 : 0.42), S = W * (bMain ? 0.105 : 0.06);
			const double Top = bBroken ? Neck - 0.5 * CourHash(k * 1.3 + C.O.X) : Neck;
			const FCourFrame Shaft = C.Moved(std::cos(A) * R, 0, std::sin(A) * R);
			M.Lathe(Round, Shaft, {{S * 1.5, 0.9}, {S * 1.5, 0.98}, {S, 1.05}, {S, Height * 0.52}, {S * 1.35, Height * 0.52 + 0.04},
				{S * 1.35, Height * 0.52 + 0.12}, {S, Height * 0.52 + 0.16}, {S * 0.94, Top}}, bMain && !bFar ? 8 : 5, true, Tone + 0.08);
		}
		if (bBroken)
		{
			// cassure : couronne d'éclats, pas une coupe nette
			M.Lathe(Mat, C, {{W * 0.44, Neck - 0.02}, {W * 0.3, Neck + 0.22}, {W * 0.12, Neck + 0.1}, {0.0, Neck + 0.3}}, 9, false, Tone * 0.8, 0.35);
			return;
		}
		// chapiteau : corbeille évasée, rang de feuilles, tailloir
		M.Lathe(Round, C, {{W * 0.5, Neck - 0.06}, {W * 0.55, Neck}, {W * 0.5, Neck + 0.05}, {W * 0.52, Neck + 0.22}, {W * 0.72, Neck + 0.5}}, bFar ? 10 : 16, true, Tone);
		for (int32 k = 0; k < (bFar ? 0 : 8); ++k)
		{
			const double A = CourTau * (k + 0.5) / 8.0;
			FCourFrame L = C.Turned(-A).Moved(W * 0.6, Neck + 0.33, 0).Rolled(-0.55);
			M.Lathe(Mat, L, {{0.015, -0.2}, {W * 0.085, -0.08}, {W * 0.1, 0.06}, {W * 0.05, 0.16}, {0.0, 0.2}}, 6, true, Tone + 0.12);
		}
		M.Stone(Mat, C, FVector(0, Height - 0.36, 0), FVector(W * 1.26, 0.18, W * 1.26), 0.03, Tone);
		M.Stone(Mat, C, FVector(0, Height - 0.13, 0), FVector(W * 1.44, 0.26, W * 1.44), 0.05, Tone * 0.95);
	}

	void Balustrade(FCourBuilder& M, const FCourFrame& F, const FVector& A, const FVector& B, double Height, EMat Mat)
	{
		const FVector D = B - A;
		const double Flat = std::hypot(D.X, D.Z), Rise = D.Y;
		if (Flat < 0.2)
		{
			return;
		}
		// X le long de la rampe, montée répartie sur les pièces
		FCourFrame H = F.Turned(std::atan2(-D.Z, D.X));
		H.O = F.At(A.X, A.Y, A.Z);
		const int32 Bays = std::max(1, static_cast<int32>(std::lround(Flat / 3.0)));
		const double Bay = Flat / Bays;
		for (int32 b = 0; b <= Bays; ++b)
		{
			const double X = b * Bay, Y = Rise * b / Bays;
			const double Tone = 0.42 + 0.25 * CourHash(b * 3.3 + H.O.X + H.O.Z);
			M.Stone(Mat, H, FVector(X, Y + Height * 0.5, 0), FVector(0.42, Height, 0.46), 0.035, Tone);
			M.Stone(Mat, H, FVector(X, Y + Height + 0.05, 0), FVector(0.54, 0.12, 0.58), 0.03, Tone + 0.08);
			if (b % 2 == 0)
			{
				M.Ball(Mat, H, FVector(X, Y + Height + 0.25, 0), 0.15, 10, Tone);
			}
			if (b == Bays)
			{
				break;
			}
			const FCourFrame R = H.Moved(X + Bay * 0.5, Y + Rise / Bays * 0.5, 0).Rolled(std::atan2(Rise, Flat));
			const double Len = Bay / std::cos(std::atan2(Rise, Flat)) - 0.4;
			M.Stone(Mat, R, FVector(0, 0.09, 0), FVector(Len, 0.18, 0.42), 0.03, Tone);
			M.Stone(Mat, R, FVector(0, Height - 0.08, 0), FVector(Len, 0.16, 0.4), 0.04, Tone + 0.1);
			const int32 Count = std::max(1, static_cast<int32>(Len / 0.36));
			for (int32 i = 0; i < Count; ++i)
			{
				if (CourHash(i * 1.37 + b * 9.1 + H.O.X * 0.3 + H.O.Z) < 0.05)
				{
					continue;   // balustre tombé
				}
				const double T = (i + 0.5) / Count;
				const FCourFrame P = H.Moved(X + 0.2 + (Bay - 0.4) * T, Y + Rise / Bays * T + 0.14, 0);
				const double Hb = Height - 0.26;
				M.Lathe(Mat, P, {{0.1, 0.0}, {0.1, 0.07}, {0.06, 0.1}, {0.125, 0.27}, {0.055, 0.5}, {0.085, 0.53}, {0.055, 0.56}, {0.1, Hb - 0.04}, {0.1, Hb}},
					8, true, 0.45 + 0.2 * CourHash(i * 2.1 + b));
			}
		}
	}

	void Banner(FCourBuilder& M, const FCourFrame& F, const FVector& Top, double Width, double Drop)
	{
		const FCourFrame B = F.Moved(Top.X, Top.Y, Top.Z);
		const double Seed = CourHash(B.O.X + B.O.Z * 0.31) * 6.0;
		M.Cloth(EMat::Drap, B, [=](double U, double V)
		{
			const double Tear = 0.18 * CourHash(std::floor(U * 9.0) + Seed) * V * V;   // bas effiloché
			return FVector((U - 0.5) * Width * (1.0 - 0.05 * V), -V * Drop - (1.0 - std::fabs(U - 0.5) * 2.0) * 0.6 * V * V + Tear,
				std::sin(U * CourTau * 1.5 + V * 2.0 + Seed) * (0.05 + 0.07 * V) - 0.15);
		}, 14, 14, 0.5, [](double, double V) { return V; }, 1.0);
		M.Sweep(EMat::Fer, {B.At(-Width * 0.5 - 0.25, 0.05, -0.15), B.At(Width * 0.5 + 0.25, 0.05, -0.15)}, 0.04, 8);
		for (const double S : {-1.0, 1.0})
		{
			M.Ball(EMat::Bronze, B, FVector(S * (Width * 0.5 + 0.3), 0.05, -0.15), 0.08, 8);
			M.Sweep(EMat::Fer, {B.At(S * Width * 0.42, 0.05, -0.15), B.At(S * Width * 0.42, 0.25, 0.3)}, 0.025, 6);
		}
	}

	void Swag(FCourBuilder& M, const FCourFrame& F, const FVector& Center, double Span, double Sag)
	{
		const FCourFrame S = F.Moved(Center.X, Center.Y, Center.Z);
		M.Cloth(EMat::Drap, S, [=](double U, double V)
		{
			const double A = std::sin(U * CourPi);
			return FVector((U - 0.5) * Span, -A * Sag * (1.0 + 0.12 * V) - V * 0.9 * (0.35 + 0.65 * A),
				-0.12 * A - 0.1 * V + 0.07 * std::sin(V * 11.0) * (0.3 + A) + 0.03 * std::sin(U * 23.0));
		}, 28, 10, 0.5, [](double U, double V) { return 0.5 * std::sin(U * CourPi) * (0.4 + 0.6 * V); });
		for (const double Side : {-1.0, 1.0})
		{
			const FCourFrame T = S.Moved(Side * Span * 0.5, -0.05, -0.1);
			const double Len = 2.4 + 0.9 * CourHash(T.O.X * 0.7 + T.O.Z);
			M.Cloth(EMat::Drap, T, [=](double U, double V)
			{
				const double Wide = 0.3 + 0.5 * V;
				return FVector((U - 0.5) * Wide + 0.08 * std::sin(V * 6.0), -V * Len - 0.12 * std::sin(U * 14.0) * V, 0.06 * std::sin(U * 13.0) * (0.5 + V));
			}, 8, 10, 0.5, [](double, double V) { return 0.9 * V; });
			M.Ball(EMat::Bronze, T, FVector(0, 0.02, -0.02), 0.11, 8);
		}
	}

	void Candelabra(FCourBuilder& M, FCourBuilder& Fire, const FCourFrame& F, const FVector& Foot, bool bLit, TArray<FBSCourLight>& Lights)
	{
		const FCourFrame C = F.Moved(Foot.X, Foot.Y, Foot.Z);
		M.Lathe(EMat::Fer, C, {{0.3, 0.0}, {0.3, 0.05}, {0.12, 0.12}, {0.05, 0.25}, {0.045, 0.95}, {0.085, 1.0}, {0.045, 1.05}, {0.04, 1.75}, {0.08, 1.8}, {0.03, 1.9}}, 8);
		for (int32 k = 0; k < 5; ++k)
		{
			const double X = (k - 2) * 0.27, Y = 2.0 - std::abs(k - 2) * 0.13;
			if (k != 2)
			{
				M.Sweep(EMat::Fer, {C.At(0, 1.62, 0), C.At(X * 0.45, 1.5, 0), C.At(X * 0.9, 1.6, 0), C.At(X, Y - 0.12, 0)}, 0.018, 5);
			}
			M.Lathe(EMat::Fer, C.Moved(X, Y - 0.14, 0), {{0.02, 0.0}, {0.075, 0.03}, {0.08, 0.05}, {0.0, 0.05}}, 8);
			const double H = 0.14 + 0.12 * CourHash(k * 3.7 + C.O.X + C.O.Z);
			M.Lathe(EMat::Cire, C.Moved(X, Y - 0.09, 0), {{0.045, 0.0}, {0.036, 0.03}, {0.034, H}, {0.012, H + 0.006}}, 7);
			Fire.Sprite(EMat::Bougie, C.At(X, Y + H + 0.0, 0), CourHash(k + C.O.X * 1.7 + C.O.Z), 0.1 / 4.0);
		}
		if (bLit)
		{
			M.Light(EBSCourLight::Candle, C.At(0, 2.3, -0.6), Lights);
		}
	}

	void Brazier(FCourBuilder& M, FCourBuilder& Fire, const FCourFrame& F, const FVector& Foot, TArray<FBSCourLight>& Lights)
	{
		const FCourFrame C = F.Moved(Foot.X, Foot.Y, Foot.Z);
		M.Stone(EMat::Fer, C, FVector(0, 0.05, 0), FVector(0.72, 0.1, 0.72), 0.02);
		for (int32 k = 0; k < 3; ++k)   // trépied torsadé autour du fût
		{
			const double A = CourTau * k / 3.0;
			M.Sweep(EMat::Fer, {C.At(std::cos(A) * 0.3, 0.08, std::sin(A) * 0.3), C.At(std::cos(A + 0.5) * 0.12, 0.7, std::sin(A + 0.5) * 0.12),
				C.At(std::cos(A + 1.0) * 0.12, 1.2, std::sin(A + 1.0) * 0.12), C.At(std::cos(A + 1.4) * 0.34, 1.62, std::sin(A + 1.4) * 0.34)}, 0.035, 6);
		}
		M.Lathe(EMat::Fer, C, {{0.14, 0.1}, {0.09, 0.2}, {0.08, 0.7}, {0.13, 0.76}, {0.08, 0.82}, {0.08, 1.45}, {0.2, 1.55}}, 10);
		M.Lathe(EMat::Fer, C, {{0.2, 1.55}, {0.42, 1.68}, {0.55, 1.88}, {0.6, 1.95}, {0.53, 1.96}, {0.44, 1.82}}, 16);
		for (int32 k = 0; k < 8; ++k)   // griffes de la vasque
		{
			const double A = CourTau * k / 8.0;
			M.Sweep(EMat::Fer, {C.At(std::cos(A) * 0.52, 1.8, std::sin(A) * 0.52), C.At(std::cos(A) * 0.68, 1.98, std::sin(A) * 0.68), C.At(std::cos(A) * 0.6, 2.16, std::sin(A) * 0.6)}, 0.022, 5);
		}
		// lit de braises bosselé, une seule grande flamme faite de quatre langues ; la matière part du PIED de la flamme
		Fire.Lathe(EMat::Braise, C, {{0.42, 1.86}, {0.34, 1.93}, {0.18, 1.98}, {0.0, 2.0}}, 16, false, 0.5, 0.03);
		const double Phase = CourHash(C.O.X * 0.7 + C.O.Z * 1.9);
		for (int32 k = 0; k < 4; ++k)
		{
			const double A = CourTau * k / 4.0 + Phase * 5.0, R = k == 0 ? 0.0 : 0.12;
			Fire.Sprite(EMat::Flamme, C.At(std::cos(A) * R, k == 0 ? 2.02 : 1.97, std::sin(A) * R), std::fmod(Phase + k * 0.27, 1.0), (k == 0 ? 1.0 : 0.66) / 4.0);
		}
		for (int32 k = 0; k < 9; ++k)
		{
			Fire.Sprite(EMat::Escarbille, C.At(0.3 * (CourHash(k * 1.7) - 0.5), 2.2, 0.3 * (CourHash(k * 2.9) - 0.5)), CourHash(k * 5.3 + Phase), 0.05 / 4.0);
		}
		M.Light(EBSCourLight::Brazier, C.At(0, 2.4, 0), Lights);
	}

	void Astronomer(FCourBuilder& M, const FCourFrame& F, const FVector& Foot)
	{
		const FCourFrame S = F.Moved(Foot.X, Foot.Y, Foot.Z);
		M.Stone(EMat::Sombre, S, FVector(0, 0.35, 0), FVector(1.3, 0.7, 1.1), 0.05, 0.5);
		M.Stone(EMat::Sombre, S, FVector(0, 0.74, 0), FVector(1.44, 0.1, 1.24), 0.03, 0.6);
		// robe à plis profonds
		const FCourFrame B = S.Moved(0, 0.79, 0);
		constexpr int32 Sides = 30, Rows = 10;
		const double Ry[Rows + 1] = {0.0, 0.25, 0.6, 1.0, 1.4, 1.7, 1.95, 2.12, 2.3, 2.5, 2.62};
		const double Rr[Rows + 1] = {0.56, 0.5, 0.43, 0.38, 0.4, 0.44, 0.36, 0.2, 0.215, 0.15, 0.0};
		auto P = [&](int32 r, int32 k)
		{
			const double A = CourTau * k / Sides;
			const double Fold = r < 7 ? 0.11 * std::cos(A * 9.0 + std::sin(r * 0.5) * 0.8) * (1.0 - r / 8.0) : 0.0;
			const double Face = r >= 8 && r <= 9 ? -0.05 * std::max(0.0, -std::sin(A)) : 0.0;   // creux de la capuche, tourné vers la cour (−Z)
			const double R = Rr[r] * (1.0 + Fold) + Face;
			return B.At(std::cos(A) * R * 1.08, Ry[r], std::sin(A) * R * 0.86);
		};
		for (int32 r = 0; r < Rows; ++r)
		{
			for (int32 k = 0; k < Sides; ++k)
			{
				const FVector A = P(r, k), C = P(r + 1, k + 1);
				M.Quad(EMat::Sombre, A, P(r, k + 1), C, P(r + 1, k), (A + C) * 0.5 - B.At(0, (Ry[r] + Ry[r + 1]) * 0.5 - (r > 6 ? 0.05 : 0.0), 0), 0.62);
			}
		}
		for (const double Side : {-1.0, 1.0})   // manches qui portent le disque
		{
			M.Sweep(EMat::Sombre, {B.At(Side * 0.36, 1.78, 0), B.At(Side * 0.46, 1.38, -0.14), B.At(Side * 0.2, 1.22, -0.44)}, 0.115, 9, false, 0.6);
		}
		std::vector<FVector> Rim;
		for (int32 k = 0; k < 24; ++k)
		{
			const double A = CourTau * k / 24.0;
			Rim.push_back(B.At(std::cos(A) * 0.34, 1.38 + std::sin(A) * 0.34, -0.52));
		}
		M.Sweep(EMat::Bronze, Rim, 0.03, 6, true);
		M.Sweep(EMat::Bronze, {B.At(-0.24, 1.14, -0.52), B.At(0.24, 1.62, -0.52)}, 0.018, 5);
		M.Ball(EMat::Bronze, B, FVector(0, 1.38, -0.52), 0.08, 8);
	}

	void Vault(FCourBuilder& M, const FCourFrame& F, double X0, double X1, double Z0, double Z1, double Spring, double Rise, bool bFirstRib)
	{
		static constexpr int32 N = 12;
		auto Height = [&](double U, double V)
		{
			const double A = 2.0 * U - 1.0, B = 2.0 * V - 1.0;
			return Spring + Rise * std::max(std::sqrt(std::max(0.0, 1.0 - A * A)), std::sqrt(std::max(0.0, 1.0 - B * B)));
		};
		auto P = [&](double U, double V, double Drop = 0.0) { return F.At(CourMix(X0, X1, U), Height(U, V) - Drop, CourMix(Z0, Z1, V)); };
		auto Knot = [](int32 i) { return 0.5 - 0.5 * std::cos(CourPi * i / N); };   // pas serré près des naissances
		for (int32 i = 0; i < N; ++i)
		{
			for (int32 j = 0; j < N; ++j)
			{
				const double U0 = Knot(i), U1 = Knot(i + 1), V0 = Knot(j), V1 = Knot(j + 1);
				// diagonale dans le sens de l'arête : pas de dents le long des ogives
				if ((i < N / 2) == (j < N / 2))
				{
					M.Tri(EMat::Sombre, P(U0, V0), P(U1, V0), P(U1, V1), -F.Y, 0.5);
					M.Tri(EMat::Sombre, P(U0, V0), P(U1, V1), P(U0, V1), -F.Y, 0.5);
				}
				else
				{
					M.Tri(EMat::Sombre, P(U0, V0), P(U1, V0), P(U0, V1), -F.Y, 0.5);
					M.Tri(EMat::Sombre, P(U1, V0), P(U1, V1), P(U0, V1), -F.Y, 0.5);
				}
			}
		}
		std::vector<FVector> RibA, RibB, WallA, WallB;
		for (int32 i = 0; i <= 2 * N; ++i)
		{
			const double T = 0.5 - 0.5 * std::cos(CourPi * i / (2.0 * N));
			RibA.push_back(P(T, T, 0.05));
			RibB.push_back(P(T, 1.0 - T, 0.05));
			WallA.push_back(P(0.0, T, 0.06));
			WallB.push_back(P(1.0, T, 0.06));
		}
		M.Sweep(EMat::Pale, RibA, 0.13, 6, false, 0.45);
		M.Sweep(EMat::Pale, RibB, 0.13, 6, false, 0.45);
		if (bFirstRib)   // sinon la travée d'avant l'a déjà posée
		{
			M.Sweep(EMat::Pale, WallA, 0.16, 6, false, 0.4);
		}
		M.Sweep(EMat::Pale, WallB, 0.16, 6, false, 0.4);
		const FCourFrame Key = F.Moved((X0 + X1) * 0.5, Spring + Rise - 0.42, (Z0 + Z1) * 0.5);
		M.Lathe(EMat::Pale, Key, {{0.0, 0.0}, {0.16, 0.03}, {0.34, 0.14}, {0.36, 0.26}, {0.26, 0.42}}, 12, true, 0.5);
	}

	void OrbitRing(FCourBuilder& M, const FCourFrame& F, double Radius, double Width, double Thick, double A0, double Sweep, int32 Joints, EMat Stone, EMat Metal)
	{
		// claveaux d'environ 2 m, épaisseur inégale, bouts rompus en dents
		const int32 Count = std::max(6, static_cast<int32>(Radius * Sweep / 2.1));
		const double Gap = 0.018 / Radius;
		for (int32 k = 0; k < Count; ++k)
		{
			const bool bEnd = k == 0 || k == Count - 1;
			const double T0 = A0 + Sweep * k / Count + Gap, T1 = A0 + Sweep * (k + 1) / Count - Gap;
			const double Tone = 0.3 + 0.45 * CourHash(k * 1.31 + Radius);
			const double W = Width * (bEnd ? 0.72 : 1.0 - 0.05 * CourHash(k * 2.7 + Radius)) * 0.5;
			const double H = Thick * (bEnd ? 0.7 : 1.0 - 0.08 * CourHash(k * 4.9 + Radius)) * 0.5;
			const double B = std::min(W, H) * 0.12;
			constexpr int32 Steps = 3;
			// section octogonale : (rayon, hauteur)
			const double Sr[8] = {-W + B, W - B, W, W, W - B, -W + B, -W, -W};
			const double Sy[8] = {-H, -H, -H + B, H - B, H, H, H - B, -H + B};
			auto P = [&](double T, int32 e) { return F.At(std::cos(T) * (Radius + Sr[e]), Sy[e], std::sin(T) * (Radius + Sr[e])); };
			for (int32 s = 0; s < Steps; ++s)
			{
				const double Ta = CourMix(T0, T1, static_cast<double>(s) / Steps), Tb = CourMix(T0, T1, static_cast<double>(s + 1) / Steps);
				const double Tm = (Ta + Tb) * 0.5;
				for (int32 e = 0; e < 8; ++e)
				{
					const int32 n = (e + 1) % 8;
					const double Nr = Sy[n] - Sy[e], Ny = -(Sr[n] - Sr[e]);
					const FVector Out = (F.X * std::cos(Tm) + F.Z * std::sin(Tm)) * Nr + F.Y * Ny;
					M.Quad(Stone, P(Ta, e), P(Ta, n), P(Tb, n), P(Tb, e), Out, Tone);
				}
			}
			for (const double T : {T0, T1})
			{
				const FVector Side = (F.Z * std::cos(T) - F.X * std::sin(T)) * (T == T0 ? -1.0 : 1.0);
				for (int32 e = 1; e + 1 < 8; ++e)
				{
					M.Tri(Stone, P(T, 0), P(T, e), P(T, e + 1), Side, Tone * 0.7);
				}
			}
		}
		// âme de pierre derrière les joints : le ciel ne perce plus entre deux claveaux
		const double CoreT0 = A0 + Sweep * 0.5 / Count, CoreT1 = A0 + Sweep * (Count - 0.5) / Count;
		const int32 CoreSteps = Count * 2;
		const double Cr[4] = {-Width * 0.42, Width * 0.42, Width * 0.42, -Width * 0.42}, Cy[4] = {-Thick * 0.42, -Thick * 0.42, Thick * 0.42, Thick * 0.42};
		for (int32 s = 0; s < CoreSteps; ++s)
		{
			const double Ta = CourMix(CoreT0, CoreT1, static_cast<double>(s) / CoreSteps), Tb = CourMix(CoreT0, CoreT1, static_cast<double>(s + 1) / CoreSteps);
			const double Tm = (Ta + Tb) * 0.5;
			for (int32 e = 0; e < 4; ++e)
			{
				const int32 n = (e + 1) % 4;
				const auto Q = [&](double T, int32 i) { return F.At(std::cos(T) * (Radius + Cr[i]), Cy[i], std::sin(T) * (Radius + Cr[i])); };
				const FVector Away = (F.X * std::cos(Tm) + F.Z * std::sin(Tm)) * (Cy[n] - Cy[e]) - F.Y * (Cr[n] - Cr[e]);
				M.Quad(Stone, Q(Ta, e), Q(Ta, n), Q(Tb, n), Q(Tb, e), Away, 0.0);
			}
		}
		// limbe gradué : filet de bronze sur la tranche intérieure et sur les deux faces, un trait tous les 3°
		const double Inner = Radius - Width * 0.5 - 0.05;
		for (const double Y : {-Thick * 0.2, Thick * 0.2})
		{
			std::vector<FVector> Path;
			const int32 N = std::max(24, static_cast<int32>(Radius * 5.0));
			for (int32 k = 0; k <= N; ++k)
			{
				const double T = A0 + Sweep * (0.02 + 0.96 * k / N);
				Path.push_back(F.At(std::cos(T) * Inner, Y, std::sin(T) * Inner));
			}
			M.Sweep(Metal, Path, 0.055, 6);
		}
		const int32 Ticks = static_cast<int32>(Sweep * 180.0 / CourPi / 3.0);
		for (int32 k = 1; k < Ticks; ++k)
		{
			const double T = A0 + Sweep * k / Ticks, L = Width * (k % 5 == 0 ? 0.42 : 0.2);
			const FCourFrame G = F.Turned(-T);
			for (const double S : {-1.0, 1.0})
			{
				M.Box(Metal, G, FVector(Radius - Width * 0.44 + L * 0.5, S * (Thick * 0.5 + 0.005), 0), FVector(L, 0.05, k % 5 == 0 ? 0.09 : 0.05));
			}
		}
		for (int32 k = 0; k < Joints; ++k)   // rotules
		{
			const double T = A0 + Sweep * (0.1 + 0.8 * k / std::max(1, Joints - 1));
			const FCourFrame G = F.Turned(-T).Moved(Radius, 0, 0);
			const double R = Width * 0.5;
			M.Ball(Metal, G, FVector(0, 0, 0), R, 18);
			M.Lathe(Metal, G.Pitched(CourPi * 0.5), {{R * 0.9, -R * 0.5}, {R * 1.22, -R * 0.42}, {R * 1.22, R * 0.42}, {R * 0.9, R * 0.5}}, 20, true, 0.4);
			for (const double S : {-1.0, 1.0})
			{
				M.Lathe(Metal, G, S > 0 ? std::vector<std::pair<double, double>>{{R * 0.5, R * 0.8}, {R * 0.3, R * 1.1}, {R * 0.36, R * 1.2}, {0.0, R * 1.75}}
					: std::vector<std::pair<double, double>>{{0.0, -R * 1.75}, {R * 0.36, -R * 1.2}, {R * 0.3, -R * 1.1}, {R * 0.5, -R * 0.8}}, 10);
			}
		}
	}

	void Crescent(FCourBuilder& M, const FCourFrame& F, double R, double Thick, EMat Mat)
	{
		// croissant de Godot : disque de rayon R moins disque de 0,885 R décalé de R / 2
		const double Rs = R * 4.6 / 5.2, Off = R * 0.5;
		const double Ix = (Off * Off + R * R - Rs * Rs) / (2.0 * Off), Iy = std::sqrt(R * R - Ix * Ix);
		const double At = std::atan2(Iy, Ix), Bt = std::atan2(Iy, Ix - Off);
		constexpr int32 Rows = 72, Around = 18;
		// section : bord extérieur bombé, bord intérieur rongé d'éclats
		auto P = [&](int32 i, int32 k)
		{
			const double T = static_cast<double>(i) / Rows;
			const double A = CourMix(At, CourTau - At, T), B = CourMix(Bt, CourTau - Bt, T);
			const FVector2D O(std::cos(A) * R, std::sin(A) * R), In(Off + std::cos(B) * Rs, std::sin(B) * Rs);
			const double W = std::hypot(O.X - In.X, O.Y - In.Y) / (R * 0.62);
			const double S = CourTau * (k % Around) / Around;
			const double Chip = 0.05 * (CourHash(i * 3.17 + (k % Around) * 7.7) - 0.5) * std::min(1.0, W * 2.0);
			const double Mix = 0.5 - 0.5 * std::cos(S) + Chip;
			const FVector2D Q = O + (In - O) * std::clamp(Mix, -0.05, 1.05);
			return F.At(Q.X, Q.Y, std::sin(S) * Thick * 0.5 * std::min(1.0, W * 1.3) * (1.0 + Chip * 2.0));
		};
		// normales lisses, tirées des voisins : une lune modelée, pas un éclat à facettes
		auto Normal = [&](int32 i, int32 k)
		{
			const int32 Lo = std::max(i - 1, 0), Hi = std::min(i + 1, Rows);
			const FVector Along = P(Hi, k) - P(Lo, k), Round = P(i, k + 1) - P(i, k + Around - 1);
			FVector Core(0, 0, 0);
			for (int32 q = 0; q < Around; ++q)
			{
				Core = Core + P(i, q) * (1.0 / Around);
			}
			FVector Nm = CourCross(Along, Round).GetSafeNormal();
			const FVector Out = P(i, k) - Core;
			if (Nm.X * Out.X + Nm.Y * Out.Y + Nm.Z * Out.Z < 0.0)
			{
				Nm = -Nm;
			}
			return Nm.IsNearlyZero() ? F.Z : Nm;
		};
		for (int32 i = 0; i < Rows; ++i)
		{
			for (int32 k = 0; k < Around; ++k)
			{
				const FVector E[4] = {P(i, k), P(i, k + 1), P(i + 1, k + 1), P(i + 1, k)};
				const FVector En[4] = {Normal(i, k), Normal(i, k + 1), Normal(i + 1, k + 1), Normal(i + 1, k)};
				M.QuadN(Mat, E, En, 0.5);
			}
		}
	}

	void GateSlab(FCourBuilder& M, const FVector2D& P, double Ground, const FVector& Size)
	{
		// +Z local vers le centre de la cour
		const FCourFrame F = FCourFrame().Moved(P.X, Ground, P.Y).Turned(std::atan2(-P.X, -P.Y));
		const double W = Size.X, H = Size.Y, D = Size.Z;
		auto World = [&F](double X, double Z) { const FVector Q = F.At(X, 0, Z); return FVector2D(Q.X, Q.Z); };
		// contour aux angles ébréchés, chacun à sa façon ; la pierre s'use, la dalle appartient au sol
		auto Outline = [&](double Grow, double Key)
		{
			TArray<FVector2D> Pts;
			const double Sx[4] = {-1, 1, 1, -1}, Sz[4] = {-1, -1, 1, 1};
			for (int32 k = 0; k < 4; ++k)
			{
				const double Cx = 0.04 + 0.14 * CourHash(k * 2.3 + P.X + Key), Cz = 0.03 + 0.11 * CourHash(k * 3.9 + P.Y + Key);
				const double X = Sx[k] * (W * 0.5 + Grow), Z = Sz[k] * (D * 0.5 + Grow);
				const FVector2D Along = World(X, Z - Sz[k] * Cz), Across = World(X - Sx[k] * Cx, Z);
				Pts.Add(k % 2 == 0 ? Along : Across);
				Pts.Add(k % 2 == 0 ? Across : Along);
			}
			return Pts;
		};
		// bordure scellée dans le dallage, joint creux, puis la dalle chanfreinée
		M.Prism(EMat::Milieu, Outline(0.14, 1.0), Ground - 0.05, Ground + H * 0.45, 0.02, 0.75);
		M.Prism(EMat::Sombre, Outline(0.025, 0.0), Ground - 0.02, Ground + H * 0.45 + 0.004, 0.0, 0.05);
		M.Prism(EMat::Dalle, Outline(0.0, 0.0), Ground - 0.02, Ground + H - 0.01, 0.04, 0.5);
		const double Top = H - 0.004;
		M.Box(EMat::Incrustation, F, FVector(0, Top, -D * 0.12), FVector(W * 0.72, 0.012, 0.07));
		for (const double S : {-1.0, 1.0})
		{
			M.Box(EMat::Incrustation, F.Moved(S * W * 0.41, Top, -D * 0.12).Turned(CourPi * 0.25), FVector(0, 0, 0), FVector(0.2, 0.012, 0.2));
			// deux grands chevrons gravés vers la cour : le sens d'entrée se lit de loin, sans texte
			for (const double K : {-1.0, 1.0})
			{
				M.Box(EMat::Incrustation, F.Moved(S * W * 0.2 + K * 0.2, Top, D * 0.2).Turned(K * 0.7), FVector(0, 0, 0), FVector(0.55, 0.012, 0.075));
			}
		}
		M.Box(EMat::Incrustation, F, FVector(0, Top, -D * 0.38), FVector(W * 0.84, 0.012, 0.04));
	}

	void Crown(FCourBuilder& M, const FCourFrame& F, double Radius, double Y, double Size, int32 Count)
	{
		for (int32 k = 0; k < Count; ++k)
		{
			M.Box(EMat::Lointain, F.Turned(CourTau * k / Count).Moved(Radius - Size * 0.35, Y + Size * 0.5, 0), FVector(0, 0, 0), FVector(Size * 0.7, Size, Size * 0.9), 0.5);
		}
	}

	void Island(FCourBuilder& M, const FVector& At, double R, int32 Index, bool bLitWindows)
	{
		FCourFrame F;
		F.O = At;
		const EMat Far = EMat::Lointain;
		// roche du vide : profil redivisé en ressauts irréguliers, la silhouette ne montre plus de grandes facettes
		const std::vector<std::pair<double, double>> Keys = {{0.02, -1.7}, {0.22, -1.25}, {0.42, -0.85}, {0.7, -0.45}, {0.95, -0.2}, {1.0, -0.03}, {0.86, 0.0}};
		std::vector<std::pair<double, double>> Rock;
		for (size_t k = 0; k + 1 < Keys.size(); ++k)
		{
			const int32 Cut = k + 2 < Keys.size() ? 4 : 1;
			for (int32 q = 0; q < Cut; ++q)
			{
				const double T = static_cast<double>(q) / Cut, Ledge = 0.1 * CourHash(Index * 5.7 + static_cast<double>(k) * 2.9 + q * 1.3) - 0.05;
				Rock.push_back({R * (CourMix(Keys[k].first, Keys[k + 1].first, T) * (1.0 + Ledge)), R * CourMix(Keys[k].second, Keys[k + 1].second, T) + 0.02 * k});
			}
		}
		Rock.push_back({R * 0.86, 0.14});
		Rock.push_back({0.0, 0.3});
		M.Lathe(Far, F, Rock, 48, true, 0.35, 0.15, Index * 0.3);
		for (int32 k = 0; k < 4; ++k)   // stalactites de roche
		{
			const double A = CourTau * (k + CourHash(Index * 2.0 + k)) / 4.0, D = R * 0.5;
			M.Lathe(Far, F.Moved(std::cos(A) * D, 0, std::sin(A) * D), {{0.1, -R * (1.0 + 0.5 * CourHash(k * 3.0 + Index))}, {R * 0.13, -R * 0.6}, {R * 0.2, -R * 0.2}}, 14, true, 0.3, 0.2);
		}
		const int32 Towers = 2 + Index % 3;
		for (int32 k = 0; k < Towers; ++k)
		{
			const double Ox = (k - (Towers - 1) * 0.5) * R * 0.42, Oz = (k % 2) * R * 0.3 - R * 0.1;
			const double Th = R * (1.0 + 0.45 * ((Index + k) % 3)), W = R * (0.14 + 0.05 * CourHash(k * 2.2 + Index));
			const FCourFrame T = F.Moved(Ox, 0, Oz);
			M.Lathe(Far, T, {{W * 1.35, 0.0}, {W * 1.1, Th * 0.12}, {W, Th * 0.2}, {W * 0.96, Th * 0.86}, {W * 1.22, Th * 0.9}, {W * 1.22, Th * 0.98}, {W * 0.9, Th}}, 16, false, 0.45);
			M.Lathe(Far, T, {{W * 1.0, Th * 0.52}, {W * 1.12, Th * 0.535}, {W * 1.12, Th * 0.555}, {W * 1.0, Th * 0.57}}, 16, false, 0.6);
			Crown(M, T, W * 1.18, Th * 0.98, W * 0.34, 9);
			M.Spire(Far, T.Moved(0, Th, 0), W * 1.05, R * (0.75 + 0.3 * CourHash(k + Index * 1.1)), 12, 0, 0.35);
			for (int32 w = 0; w < 3; ++w)
			{
				const double A = CourTau * (w + CourHash(Index + k * 1.7)) / 3.0, Y = Th * (0.45 + 0.14 * w);
				const FCourFrame Win = T.Turned(-A).Moved(W * 0.955, Y, 0);
				M.Box(bLitWindows && CourHash(w * 3.3 + k + Index * 0.7) > 0.35 ? EMat::Fenetre : EMat::Sombre, Win, FVector(0, 0, 0), FVector(0.1, R * 0.07, R * 0.022));
			}
		}
		for (int32 k = 0; k < 5; ++k)   // courtine crénelée
		{
			const double X = (k - 2) * R * 0.24;
			M.Box(Far, F, FVector(X, R * 0.17, R * 0.24), FVector(R * 0.22, R * (0.3 + 0.08 * CourHash(k + Index)), R * 0.14), 0.42);
			M.Box(Far, F, FVector(X, R * 0.37, R * 0.24), FVector(R * 0.09, R * 0.09, R * 0.16), 0.42);
		}
	}

	void PlaceBlock(FBSCourBlock& Block, const FCourFrame& F, double SpinRad)
	{
		// axes locaux d'Unreal : X = −Z de Godot, Y = X de Godot, Z = Y de Godot (BSRadomeSpace)
		Block.AxisX = BSRadomeSpace::DirToUnreal(-F.Z);
		Block.AxisY = BSRadomeSpace::DirToUnreal(F.X);
		Block.AxisZ = BSRadomeSpace::DirToUnreal(F.Y);
		Block.Origin = BSRadomeSpace::ToUnreal(F.O);
		Block.SpinRad = SpinRad;
	}

	void SkyAndMist(FCourBuilder& Flat)
	{
		constexpr double R = 900.0;
		constexpr int32 Cols = 48, Rows = 24;
		auto P = [&](int32 r, int32 c)
		{
			const double E = CourPi * (static_cast<double>(r) / Rows - 0.5), A = CourTau * c / Cols;
			return FVector(std::cos(E) * std::cos(A) * R, std::sin(E) * R, std::cos(E) * std::sin(A) * R);
		};
		for (int32 r = 0; r < Rows; ++r)
		{
			for (int32 c = 0; c < Cols; ++c)
			{
				const FVector A = P(r, c), C = P(r + 1, c + 1);
				Flat.Quad(EMat::Ciel, A, P(r, c + 1), C, P(r + 1, c), (A + C) * -0.5);
			}
		}
		// trois nappes : la parallaxe entre elles donne de la profondeur au vide
		const double Levels[3] = {-9.0, -15.0, -24.0};
		for (int32 l = 0; l < 3; ++l)
		{
			const double Rings[6] = {0.0, 60.0, 120.0, 220.0, 380.0, 640.0};
			for (int32 i = 0; i < 5; ++i)
			{
				for (int32 k = 0; k < 40; ++k)
				{
					const double A0 = CourTau * k / 40.0, A1 = CourTau * (k + 1) / 40.0;
					auto Q = [&](double Rr, double A) { return FVector(std::cos(A) * Rr, Levels[l], std::sin(A) * Rr); };
					Flat.Quad(EMat::Brume, Q(Rings[i], A0), Q(Rings[i + 1], A0), Q(Rings[i + 1], A1), Q(Rings[i], A1), FVector(0, 1, 0), l * 0.5);
				}
			}
		}
	}
}
