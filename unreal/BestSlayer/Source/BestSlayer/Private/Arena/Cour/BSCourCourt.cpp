// La Cour, nuit et jour : relief de la partie, trois galeries, bord nord en ruine, tours, lointain, astrolabe.
// Portage enrichi de `arena_terrain.gd` et `arena_cour.gd` : mêmes places, mêmes hauteurs, pierre mieux taillée.

#include "Arena/Cour/BSCourDecor.h"

#include "BSCourPieces.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace BSCourCourtImpl
{
	using namespace BSCourMesh;
	using namespace BSCourPieces;
	using EMat = EBSCourMat;

	constexpr double WallLine = 30.5;       // ligne des murs de collision
	constexpr double GalleryIn = 31.2;      // nu des colonnes
	constexpr double GalleryOut = 39.0;     // mur du fond
	constexpr double GalleryFloor = 0.8;    // sol de la galerie (= terrasse)
	constexpr double Bay = 6.0;
	constexpr double ColumnH = 7.2;
	constexpr double Upper = 11.0;          // sol de la galerie haute
	constexpr double DoorHalf = 3.4;        // demi-ouverture du mur du fond devant la porte de forge (3,25 m + jeu)
	constexpr double DoorTop = 12.0;
	constexpr double PortalBack = GalleryIn + 1.95;   // la voûte du portail monte derrière la corniche, sous un caisson
	constexpr double PortalHalf = 4.5;      // le portail élargit sa travée : la porte de 11 m se voit depuis la cour

	// --- Relief -----------------------------------------------------------------------------------------------------------

	void Ground(FCourBuilder& M, const FBSCourLayout& L)
	{
		const double Half = L.Rules.HalfSize + 1.0, Step = L.Rules.GridStep;
		const int32 N = static_cast<int32>(std::ceil(Half * 2.0 / Step));
		// bord des bassins ondulé de ±15 cm, à l'œil seulement : la pente douce garde l'écart avec la collision sous 5 cm
		auto H = [&](double X, double Z)
		{
			return L.GroundHeight(FVector2D(X + 0.15 * std::sin(Z * 1.9 + X * 0.6), Z + 0.15 * std::sin(X * 2.3 + 1.7)));
		};
		auto P = [&](int32 i, int32 j) { const double X = -Half + i * Step, Z = -Half + j * Step; return FVector(X, H(X, Z), Z); };
		auto Nm = [&](const FVector& Q)
		{
			constexpr double E = 0.2;
			return FVector(H(Q.X - E, Q.Z) - H(Q.X + E, Q.Z), 2.0 * E, H(Q.X, Q.Z - E) - H(Q.X, Q.Z + E)).GetSafeNormal();
		};
		for (int32 j = 0; j < N; ++j)
		{
			for (int32 i = 0; i < N; ++i)
			{
				const FVector Q[4] = {P(i, j), P(i + 1, j), P(i + 1, j + 1), P(i, j + 1)};
				const FVector Nn[4] = {Nm(Q[0]), Nm(Q[1]), Nm(Q[2]), Nm(Q[3])};
				M.Open = 1.0 + (Q[0].Y + Q[2].Y) * 0.6;   // un bassin voit moins de ciel
				M.QuadN(EMat::Sol, Q, Nn);
			}
		}
		M.Open = 1.0;
		// couronne plate sous les galeries
		const double Outer = Half + 12.0;
		auto Flat = [&](double X0, double Z0, double X1, double Z1)
		{
			M.Quad(EMat::Sol, FVector(X0, 0, Z0), FVector(X1, 0, Z0), FVector(X1, 0, Z1), FVector(X0, 0, Z1), FVector(0, 1, 0));
		};
		Flat(-Outer, -Half, -Half, Half);
		Flat(Half, -Half, Outer, Half);
		Flat(-Outer, Half, Outer, Outer);
		Flat(-Outer, -WallLine - 2.3, Outer, -Half);   // au nord, le rebord s'arrête au vide
	}

	/** Margelle disjointe d'un bassin : dalles de longueurs inégales, déplacées, quelques-unes manquent. */
	void Basin(FCourBuilder& M, const FBSCourFeature& F)
	{
		const double Lip = F.Radius + F.Rim, Key = F.Pos.X * 1.7 + F.Pos.Y;
		double A = CourTau * CourHash(Key);
		const double End = A + CourTau;
		for (int32 k = 0; A < End - 0.12; ++k)
		{
			const double Arc = std::min((0.65 + 0.75 * CourHash(k * 2.3 + Key)) / Lip, End - A);
			const double Mid = A + Arc * 0.5, Wide = 0.25 + 0.12 * CourHash(k * 5.9 + Key);
			A += Arc;
			if (CourHash(k * 3.7 + Key) < 0.2)
			{
				continue;
			}
			const double R = Lip - 0.12 + 0.16 * std::sin(Mid * 3.0 + Key) + 0.1 * (CourHash(k * 7.3 + Key) - 0.5);
			const FCourFrame S = FCourFrame().Moved(F.Pos.X + std::cos(Mid) * R, 0, F.Pos.Y + std::sin(Mid) * R)
				.Turned(-Mid - CourPi * 0.5 + 0.16 * (CourHash(k * 1.1 + Key) - 0.5)).Pitched(0.05);
			M.Stone(EMat::Milieu, S, FVector(0, -0.02, 0), FVector(Arc * Lip * 0.95, 0.1, Wide), 0.025, 0.35 + 0.35 * CourHash(k * 9.1 + Key));
		}
	}

	void Dais(FCourBuilder& M, const FBSCourFeature& F)
	{
		const double Tread = F.Run / F.Steps;
		const double Tone = 0.42 + 0.2 * CourHash(F.Pos.X + F.Pos.Y);
		for (int32 k = 0; k < F.Steps; ++k)
		{
			M.Prism(EMat::Milieu, F.DaisOutline(F.Run - k * Tread - Tread * 0.5), -0.05, F.Height * (k + 0.5) / F.Steps, 0.03, Tone + 0.05 * k);
		}
		M.Prism(EMat::Milieu, F.DaisOutline(Tread * 0.5), -0.05, F.Height, 0.035, Tone + 0.15);
		// dallage du plateau en retrait, bordé d'un filet creux
		M.Prism(EMat::Sombre, F.DaisOutline(-F.TopHalf * 0.12), F.Height - 0.02, F.Height + 0.006, 0.0, 0.3);
		M.Prism(EMat::Milieu, F.DaisOutline(-F.TopHalf * 0.12 - 0.06), F.Height - 0.02, F.Height + 0.012, 0.0, Tone);
		M.Prism(EMat::Sol, F.DaisOutline(-F.TopHalf * 0.45), F.Height - 0.02, F.Height + 0.018, 0.0, 0.5);
	}

	void Plinth(FCourBuilder& M, const FBSCourFeature& Fe)
	{
		const FCourFrame F = FCourFrame().Moved(Fe.Pos.X, 0, Fe.Pos.Y).Turned(Fe.Rot);
		const FVector S = Fe.Size;
		const EMat Mt = EMat::Milieu;
		M.Stone(Mt, F, FVector(0, 0.09, 0), FVector(S.X + 0.2, 0.18, S.Z + 0.2), 0.04, 0.4);
		M.Stone(Mt, F, FVector(0, 0.21, 0), FVector(S.X + 0.06, 0.08, S.Z + 0.06), 0.03, 0.5);
		M.Stone(EMat::Sombre, F, FVector(0, (S.Y - 0.33) * 0.5 + 0.18, 0), FVector(S.X - 0.22, S.Y - 0.33, S.Z - 0.22), 0.02, 0.45);
		M.Stone(Mt, F, FVector(0, S.Y - 0.18, 0), FVector(S.X, 0.08, S.Z), 0.03, 0.5);
		M.Stone(Mt, F, FVector(0, S.Y - 0.07, 0), FVector(S.X + 0.14, 0.14, S.Z + 0.14), 0.045, 0.58);
		// niches à arc brisé sur les quatre faces, le fond sombre donne la profondeur
		auto Face = [&](const FCourFrame& W, double Width, int32 Count)
		{
			const double Step = Width / Count;
			for (int32 k = 0; k <= Count; ++k)
			{
				M.Stone(Mt, W, FVector(-Width * 0.5 + k * Step, 0.42, 0), FVector(0.1, S.Y - 0.5, 0.12), 0.02, 0.55);
			}
			for (int32 k = 0; k < Count; ++k)
			{
				const FCourFrame A = W.Moved(-Width * 0.5 + (k + 0.5) * Step, 0.42, 0);
				M.ArchWall(Mt, A, Step * 0.5 - 0.09, 0.25, Step * 0.5, S.Y - 0.63, 0.1, 0.52);
				M.ArchRoll(Mt, A, Step * 0.5 - 0.09, (Step * 0.5 - 0.09) * 0.25, 0.05, 0.022, 10);
			}
		};
		Face(F.Moved(0, 0, S.Z * 0.5 - 0.05), S.X - 0.3, 5);
		Face(F.Turned(CourPi).Moved(0, 0, S.Z * 0.5 - 0.05), S.X - 0.3, 5);
		Face(F.Turned(CourPi * 0.5).Moved(0, 0, S.X * 0.5 - 0.05), S.Z - 0.3, 2);
		Face(F.Turned(-CourPi * 0.5).Moved(0, 0, S.X * 0.5 - 0.05), S.Z - 0.3, 2);
		// drap jeté en travers : il couvre le dessus et retombe sur les deux grandes faces
		M.Cloth(EMat::Drap, F, [&S](double U, double V)
		{
			double Z = (V - 0.5) * (S.Z + 1.7);
			const double Over = std::max(std::fabs(Z) - S.Z * 0.5 - 0.07, 0.0);
			const double Sg = Z < 0.0 ? -1.0 : 1.0;
			const double Y = S.Y + 0.02 + 0.014 * std::sin(U * 17.0) - Over * (0.8 + 0.14 * std::sin(U * 9.0 + Sg));
			Z = std::clamp(Z, -S.Z * 0.5 - 0.09, S.Z * 0.5 + 0.09) + Sg * Over * (0.1 + 0.09 * std::sin(U * 21.0));
			return FVector((U - 0.5) * (1.3 + 0.2 * Over) + 0.35, Y, Z);
		}, 22, 26);
	}

	void Stump(FCourBuilder& M, const FBSCourFeature& Fe)
	{
		const FCourFrame F = FCourFrame().Moved(Fe.Pos.X, 0, Fe.Pos.Y).Turned(Fe.Rot);
		const double R = Fe.Radius, H = Fe.Height;
		const EMat Mt = EMat::Milieu;
		M.Stone(Mt, F, FVector(0, 0.11, 0), FVector(R * 2.3, 0.22, R * 2.3), 0.05, 0.45);
		M.Lathe(Mt, F, {{R * 1.02, 0.2}, {R * 1.08, 0.26}, {R * 1.02, 0.33}, {R * 0.88, 0.38}}, 20, true, 0.5);
		// fût cannelé, couronne d'éclats
		constexpr int32 Sides = 32;
		auto P = [&](int32 k, double Y, double Rr)
		{
			const double A = CourTau * k / Sides, Fl = k % 2 == 0 ? 1.0 : 0.93;
			return F.At(std::cos(A) * Rr * Fl, Y, std::sin(A) * Rr * Fl);
		};
		auto Lip = [&](int32 k) { return H * (0.8 + 0.2 * CourHash((k % Sides) * 0.31 + std::floor((k % Sides) / 4.0) * 2.7 + Fe.Rot)); };
		for (int32 k = 0; k < Sides; ++k)
		{
			const FVector A = P(k, 0.36, R * 0.86), B = P(k + 1, 0.36, R * 0.86), C = P(k + 1, Lip(k + 1), R * 0.82), D = P(k, Lip(k), R * 0.82);
			const FVector Core = F.At(0, H * 0.5, 0);
			M.Quad(Mt, A, B, C, D, (A + B + C + D) * 0.25 - Core, 0.5);
			const FVector E = P(k, Lip(k) - 0.06 * H, R * 0.45), G = P(k + 1, Lip(k + 1) - 0.06 * H, R * 0.45);
			M.Quad(Mt, D, C, G, E, F.Y, 0.36);
			M.Tri(Mt, E, G, F.At(0, H * 0.8, 0), F.Y, 0.3);
		}
		for (int32 k = 0; k < 4; ++k)   // éclats tombés au pied, plus bas que la cheville
		{
			const double A = CourTau * CourHash(k * 2.1 + Fe.Rot), D = R * (1.35 + 0.5 * CourHash(k * 3.7 + Fe.Rot)), W = 0.13 + 0.16 * CourHash(k + Fe.Rot);
			const FCourFrame C = F.Moved(std::cos(A) * D, W * 0.3, std::sin(A) * D).Turned(A * 3.0).Rolled(0.3);
			M.Stone(Mt, C, FVector(0, 0, 0), FVector(W * 1.3, W * 0.7, W), 0.03, 0.5);
		}
	}

	void Terrace(FCourBuilder& M, const FBSCourFeature& F, double HalfSize)
	{
		const double Wall = HalfSize + 1.0, Tread = F.Run / F.Steps;
		for (int32 k = 0; k < F.Steps; ++k)
		{
			const double O = F.Run - k * Tread - Tread * 0.5;
			M.Prism(EMat::Milieu, FBSCourFeature::TerraceOutline(F.Side, F.InnerEdge + F.Run - O, Wall + 1.0, F.HalfLength + O), -0.05,
				F.Height * (k + 0.5) / F.Steps, 0.03, 0.42 + 0.05 * k);
		}
		M.Prism(EMat::Milieu, FBSCourFeature::TerraceOutline(F.Side, F.InnerEdge + F.Run, Wall + 1.0, F.HalfLength), -0.05, F.Height, 0.035, 0.58);
		M.Prism(EMat::Sol, FBSCourFeature::TerraceOutline(F.Side, F.InnerEdge + F.Run + 0.4, Wall + 0.5, F.HalfLength - 0.4), F.Height - 0.02, F.Height + 0.012);
	}

	/** Gravats et poussière de pierre au pied des murs : hors du combat, plus bas que la cheville. */
	void Rubble(FCourBuilder& M, const FBSCourLayout& L)
	{
		for (int32 k = 0; k < 170; ++k)
		{
			const double T = (CourHash(k * 1.13) * 2.0 - 1.0) * 29.0, Out = 28.6 + 1.3 * CourHash(k * 2.77);
			const bool bNorth = k % 3 == 0;
			const FVector2D P = bNorth ? FVector2D(T, -Out) : FVector2D(T, Out);
			if (std::fabs(L.WalkHeight(P)) > 0.001)
			{
				continue;
			}
			const double W = 0.07 + 0.2 * CourHash(k * 4.1) * CourHash(k * 6.3);
			const FCourFrame F = FCourFrame().Moved(P.X, W * 0.25, P.Y).Turned(k * 1.7).Rolled(0.35 * CourHash(k * 3.3));
			M.Stone(EMat::Milieu, F, FVector(0, 0, 0), FVector(W * 1.5, W * 0.8, W), W * 0.15, 0.3 + 0.4 * CourHash(k * 8.1));
		}
	}

	/** Éboulis tombés de la galerie : tas serrés contre le mur ou le pied des marches, trois tailles de pierre, les petites roulées plus loin. */
	void Heaps(FCourBuilder& M, const FBSCourLayout& L)
	{
		auto Flat = [&L](const FVector2D& P) { return std::fabs(L.WalkHeight(P)) < 0.001; };
		for (int32 k = 0; k < 20; ++k)
		{
			const double T = (CourHash(k * 2.17 + 4.0) * 2.0 - 1.0) * 27.0, Big = CourHash(k * 3.91);
			const int32 Side = k % 4;
			auto At = [Side](double Along, double Out) { return Side == 0 ? FVector2D(Along, -Out) : Side == 1 ? FVector2D(Along, Out) : Side == 2 ? FVector2D(-Out, Along) : FVector2D(Out, Along); };
			double Wall = 29.7;
			while (Wall > 20.0 && !Flat(At(T, Wall))) { Wall -= 0.1; }
			if (Wall <= 20.0)
			{
				continue;
			}
			const bool bGallery = Wall > 28.5;   // au pied des marches, on passe : rien de plus haut que la cheville
			const int32 Count = 8 + static_cast<int32>(15.0 * Big);
			for (int32 i = 0; i < Count; ++i)
			{
				const double U = CourHash(k * 7.3 + i * 1.9), V = CourHash(k * 5.1 + i * 2.7) + CourHash(k * 8.7 + i * 3.1) - 1.0, Pick = CourHash(k * 1.7 + i * 4.3);
				const FVector2D P = At(T + V * (0.7 + 1.1 * Big), Wall - 0.05 - (0.5 + 0.8 * Big) * U * U);
				if (!Flat(P))
				{
					continue;
				}
				double W = Pick < 0.55 ? 0.03 + 0.05 * U : (Pick < 0.88 ? 0.09 + 0.08 * (1.0 - U) : 0.2 + 0.16 * (1.0 - U));
				W = bGallery ? W : FMath::Min(W, 0.085);
				const FCourFrame F = FCourFrame().Moved(P.X, W * 0.22, P.Y).Turned(k + i * 2.3).Rolled(0.5 * (CourHash(k * 3.3 + i) - 0.3));
				M.Stone(Pick > 0.7 ? EMat::Pale : EMat::Milieu, F, FVector(0, 0, 0), FVector(W * 1.5, W * 0.8, W), W * 0.13, 0.35 + 0.4 * CourHash(i * 8.1 + k));
			}
		}
	}

	/** Impacts : dalles soulevées et éclats, par foyers loin du centre. Rien ne dépasse de 7 cm : on marche dessus sans accrocher. */
	void Impacts(FCourBuilder& M, const FBSCourLayout& L)
	{
		for (int32 k = 0; k < 26; ++k)
		{
			const double A = CourTau * (k + 0.7 * CourHash(k * 3.1)) / 26.0, R = 8.0 + 16.0 * CourHash(k * 5.3);
			const FVector2D C(std::cos(A) * R, std::sin(A) * R);
			auto Flat = [&L](const FVector2D& P) { return std::fabs(L.WalkHeight(P)) < 0.001; };
			for (int32 i = 0; i < 4; ++i)   // morceaux de dalle basculés
			{
				const double B = CourTau * (i + 0.6 * CourHash(k + i * 7.7)) / 4.0, D = 0.32 + 0.34 * CourHash(k * 1.9 + i);
				const FVector2D P(C.X + std::cos(B) * D, C.Y + std::sin(B) * D);
				if (!Flat(P) || !Flat(C))
				{
					continue;
				}
				const double W = 0.34 + 0.24 * CourHash(k * 2.3 + i * 1.3);
				const FCourFrame F = FCourFrame().Moved(P.X, -0.005, P.Y).Turned(B + 0.7 * CourHash(k + i)).Rolled(0.05 + 0.07 * CourHash(k * 4.7 + i));
				M.Stone(EMat::Sol, F, FVector(0, 0, 0), FVector(W, 0.06, W * (0.6 + 0.3 * CourHash(i * 3.3 + k))), 0.012, 0.5);
			}
			for (int32 i = 0; i < 14; ++i)   // éclats projetés, de plus en plus rares
			{
				const double B = CourTau * CourHash(k * 9.1 + i * 1.7), U = CourHash(k * 6.7 + i * 2.9), D = 0.25 + 1.9 * U * U;
				const FVector2D P(C.X + std::cos(B) * D, C.Y + std::sin(B) * D);
				if (!Flat(P) || !Flat(C))
				{
					continue;
				}
				const double W = 0.035 + 0.085 * CourHash(k + i * 5.1) * (1.0 - 0.5 * U);
				const FCourFrame F = FCourFrame().Moved(P.X, W * 0.22, P.Y).Turned(B * 3.0).Rolled(0.5 * CourHash(k * 3.3 + i));
				M.Stone(EMat::Milieu, F, FVector(0, 0, 0), FVector(W * 1.5, W * 0.7, W), W * 0.15, 0.42);
			}
		}
	}

	// --- Galeries ---------------------------------------------------------------------------------------------------------

	enum class ECourUpper { Whole, Broken, Gone };
	struct FCourBay { double X0, X1; bool bPortal = false; ECourUpper Upper; };

	/** Tête du mur du fond, rongée : assises de plus en plus rares, pas de coupe droite sur le ciel. */
	void CrownWall(FCourBuilder& M, const FCourFrame& G, double X0, double X1, double Y, int32 Key)
	{
		const int32 Count = static_cast<int32>(std::lround((X1 - X0) / 1.2));
		const double W = (X1 - X0) / Count;
		for (int32 k = 0; k < Count; ++k)
		{
			const double Wave = 0.5 + 0.5 * std::sin(Key * 1.7 + k * 0.55);
			const int32 Rows = static_cast<int32>(4.6 * Wave * (0.6 + 0.6 * CourHash(k * 2.1 + Key)));
			for (int32 r = 0; r < Rows; ++r)
			{
				M.Stone(EMat::Sombre, G, FVector(X0 + (k + 0.5) * W, Y + 0.35 + r * 0.7, GalleryOut + 0.6), FVector(W - 0.02, 0.68, 1.15 - 0.06 * r), 0.05, 0.35 + 0.3 * CourHash(k + r * 3.0 + Key));
			}
		}
	}

	/** Couloir de forge derrière la porte : dix mètres de voûte nervurée qui rougeoie au fond (`forge_door.gd > _build_vault`). */
	void ForgeVault(FCourBuilder& M, const FCourFrame& F)
	{
		constexpr double Depth = 10.0, Wide = 3.4, Spring = 7.7, Rise = 3.4;
		constexpr int32 Seg = 12;
		const double Was = M.Open;
		M.Open = 0.08;
		M.ArchWall(EMat::Sombre, F.Moved(0, Spring, 0), Wide, 0.0, Wide + 0.05, DoorTop - GalleryFloor - Spring, 1.1, 0.35);
		M.Box(EMat::Sombre, F, FVector(0, -0.02, Depth * 0.5), FVector(Wide * 2.0, 0.08, Depth), 0.2);
		for (const double S : {-1.0, 1.0})
		{
			M.Quad(EMat::Sombre, F.At(S * Wide, 0, 0), F.At(S * Wide, 0, Depth), F.At(S * Wide, Spring, Depth), F.At(S * Wide, Spring, 0), F.X * -S, 0.3);
		}
		for (int32 k = 0; k < Seg; ++k)
		{
			const double A0 = CourPi * k / Seg, A1 = CourPi * (k + 1) / Seg, Am = (A0 + A1) * 0.5;
			auto Q = [&](double A, double Z) { return F.At(std::cos(A) * Wide, Spring + std::sin(A) * Rise, Z); };
			M.Quad(EMat::Sombre, Q(A0, 0), Q(A1, 0), Q(A1, Depth), Q(A0, Depth), F.X * -std::cos(Am) - F.Y * std::sin(Am), 0.3);
		}
		for (int32 r = 0; r < 4; ++r)
		{
			const double Z = 1.6 + r * 2.5;
			M.ArchRoll(EMat::Fer, F.Moved(0, Spring, 0), Wide - 0.12, 0.0, Z, 0.16, 16);
			for (const double S : {-1.0, 1.0})
			{
				M.Box(EMat::Fer, F, FVector(S * (Wide - 0.12), Spring * 0.5, Z), FVector(0.32, Spring, 0.32));
			}
		}
		// grille de fournaise au fond
		M.Quad(EMat::Braise, F.At(-Wide, 0, Depth), F.At(Wide, 0, Depth), F.At(Wide, Spring + Rise, Depth), F.At(-Wide, Spring + Rise, Depth), F.Z * -1.0, 0.2);
		for (int32 k = 0; k < 9; ++k)
		{
			M.Box(EMat::Fer, F, FVector(-Wide + (k + 0.5) * Wide * 2.0 / 9.0, 5.5, Depth - 0.2), FVector(0.22, 11.0, 0.22));
		}
		for (int32 k = 0; k < 5; ++k)
		{
			M.Box(EMat::Fer, F, FVector(0, 1.0 + k * 2.2, Depth - 0.3), FVector(Wide * 2.0, 0.26, 0.2));
		}
		M.Open = Was;
	}

	/** Repère de l'ouest : pignon à redents percé d'une rosace de neuf mètres, vitrail ancien à demi tombé. X = 0 au milieu. */
	void RoseGable(FCourBuilder& M, const FCourFrame& G)
	{
		constexpr double R = 4.1, Half = 6.6, Foot = Upper + 0.5, Cy = Foot + 5.4, Shoulder = Cy + 5.0, Z = GalleryIn + 1.6;
		const FCourFrame Top = G.Moved(0, Cy, Z), Low = Top.Rolled(CourPi);
		// deux moitiés de mur autour de l'oculus, puis deux ordres de claveaux et leurs boudins
		M.ArchWall(EMat::Pale, Top, R + 0.6, 0.0, Half, Shoulder - Cy, 1.3, 0.5);
		M.ArchWall(EMat::Pale, Low, R + 0.6, 0.0, Half, Cy - Foot, 1.3, 0.45);
		for (const FCourFrame& Side : {Top, Low})
		{
			M.Arch(EMat::Pale, Side, R, R + 0.68, 1.6, 17);
			M.ArchRoll(EMat::Pale, Side, R + 0.04, 0.0, -0.66, 0.13, 28);
			M.ArchRoll(EMat::Pale, Side, R + 0.78, 0.0, -0.72, 0.1, 28);
		}
		// remplage : moyeu, douze rayons, douze lobes au bord
		auto Ring = [&](double X, double Y, double Radius, double Thick, int32 Points)
		{
			std::vector<FVector> Path;
			for (int32 k = 0; k < Points; ++k)
			{
				const double A = CourTau * k / Points;
				Path.push_back(Top.At(X + std::cos(A) * Radius, Y + std::sin(A) * Radius, -0.12));
			}
			M.Sweep(EMat::Pale, Path, Thick, 6, true, 0.6);
		};
		Ring(0, 0, 0.95, 0.15, 24);
		Ring(0, 0, 2.75, 0.1, 36);
		for (int32 k = 0; k < 12; ++k)
		{
			const double A = CourTau * k / 12.0, B = A + CourTau / 24.0, C = std::cos(A), S = std::sin(A);
			M.Sweep(EMat::Pale, {Top.At(C * 1.0, S * 1.0, -0.12), Top.At(C * (R + 0.05), S * (R + 0.05), -0.12)}, 0.1, 6, false, 0.6);
			Ring(std::cos(B) * 3.42, std::sin(B) * 3.42, 0.56, 0.065, 14);
			for (int32 q = 0; q < 2; ++q)   // verres : un sur trois est tombé, les autres n'ont pas la même force
			{
				if (CourHash(k * 2.3 + q * 5.1) < 0.34)
				{
					continue;
				}
				const double R0 = q == 0 ? 1.05 : 2.85, R1 = q == 0 ? 2.65 : R - 0.02, A0 = A + 0.03, A1 = A + CourTau / 12.0 - 0.03;
				auto P = [&](double Rr, double T) { return Top.At(std::cos(T) * Rr, std::sin(T) * Rr, 0.05); };
				const double Force = 0.006 + 0.03 * CourHash(k * 4.7 + q * 1.9);
				M.Quad(EMat::Fenetre, P(R0, A0), P(R1, A0), P(R1, B), P(R0, B), G.Z * -1.0, Force);
				M.Quad(EMat::Fenetre, P(R0, B), P(R1, B), P(R1, A1), P(R0, A1), G.Z * -1.0, Force);
			}
		}
		// pignon à redents, rongé d'un côté
		constexpr int32 Rows = 7;
		for (int32 r = 0; r < Rows; ++r)
		{
			const double Y = Shoulder + 0.4 + r * 0.8, Left = -Half + (r + 1) * 0.86, Right = Half - (r + 1) * 0.86 - (r > 3 ? 1.1 * (r - 3) : 0.0);
			if (Right - Left < 0.8)
			{
				break;
			}
			M.Stone(EMat::Pale, G, FVector((Left + Right) * 0.5, Y, Z), FVector(Right - Left, 0.8, 1.25 - 0.03 * r), 0.07, 0.42 + 0.03 * (r % 3));
			for (const double X : {Left, Right})
			{
				M.Stone(EMat::Pale, G, FVector(X, Y + 0.48, Z), FVector(0.7, 0.18, 1.5), 0.05, 0.6);
			}
		}
		for (const double S : {-1.0, 1.0})   // contreforts à flèche
		{
			M.Stone(EMat::Pale, G, FVector(S * (Half + 0.55), (Foot + Shoulder + 1.0) * 0.5, Z), FVector(1.5, Shoulder + 1.0 - Foot, 2.0), 0.1, 0.5);
			M.Stone(EMat::Pale, G, FVector(S * (Half + 0.55), Shoulder + 1.1, Z), FVector(1.8, 0.35, 2.3), 0.08, 0.6);
			M.Spire(EMat::Pale, G.Moved(S * (Half + 0.55), Shoulder + 1.25, Z), 1.0, 5.2, 4, 7);
		}
	}

	/** Gardien du registre, au sud : un astronome colossal, debout sur la galerie, un soleil de bronze derrière la capuche. */
	void Colossus(FCourBuilder& M, const FCourFrame& G)
	{
		constexpr double Scale = 2.45;
		const FVector Foot(-4.9, Upper + 0.5, GalleryIn + 2.4);
		int32 Before[static_cast<int32>(EMat::Count)];
		for (int32 m = 0; m < static_cast<int32>(EMat::Count); ++m)
		{
			Before[m] = M.Block->Sections[m].Vertices.Num();
		}
		Astronomer(M, G, Foot, EMat::Pale);
		const FCourFrame Sun = G.Moved(Foot.X, Foot.Y + 3.02, Foot.Z + 0.3);
		std::vector<FVector> Halo;
		for (int32 k = 0; k < 36; ++k)
		{
			Halo.push_back(Sun.At(std::cos(CourTau * k / 36.0) * 0.82, std::sin(CourTau * k / 36.0) * 0.82, 0));
		}
		M.Sweep(EMat::Bronze, Halo, 0.055, 8, true, 0.6);
		for (int32 k = 0; k < 16; ++k)   // rayons droits et courts en alternance ; deux ont cassé
		{
			if (k == 3 || k == 4)
			{
				continue;
			}
			const FCourFrame Ray = Sun.Rolled(CourTau * k / 16.0).Moved(0, 0.84, 0);
			M.Lathe(EMat::Bronze, Ray, {{0.075, 0.0}, {0.06, 0.12}, {0.0, k % 2 == 0 ? 0.62 : 0.34}}, 6, true, 0.6);
		}
		const FVector Pivot = BSRadomeSpace::ToUnreal(G.At(Foot.X, Foot.Y, Foot.Z));
		for (int32 m = 0; m < static_cast<int32>(EMat::Count); ++m)
		{
			TArray<FVector>& Vertices = M.Block->Sections[m].Vertices;
			for (int32 v = Before[m]; v < Vertices.Num(); ++v)
			{
				Vertices[v] = Pivot + (Vertices[v] - Pivot) * Scale;
			}
		}
	}

	/**
	 * Repère du sud, hors de l'axe : le registre des astres. Une veilleuse par étoile, scellée dans un pan de mur, éteinte le soir
	 * où l'étoile meurt ; toutes sont noires sauf une. L'astronome, à côté, garde la dernière.
	 */
	void StarRegister(FCourBuilder& M, const FCourFrame& G, TArray<FBSCourLight>& Lights)
	{
		constexpr double Center = -14.0, HalfW = 5.6, Course = 1.05;
		constexpr int32 Courses = 11;
		const double Z = GalleryIn + 3.3, Front = Z - 0.75;
		// pan rompu en escalier : il monte vers la lampe qui veille encore, comme si le reste s'était défait autour d'elle
		auto Crest = [&](double Lx) { return Upper + 0.3 + (Lx < -3.2 ? 6.8 : (Lx < -0.6 ? 9.6 : (Lx < 3.6 ? 11.5 : 8.4))); };
		for (int32 r = 0; r < Courses; ++r)
		{
			const double Y = Upper + 0.3 + (r + 0.5) * Course;
			double X = -HalfW;
			for (int32 k = 0; X < HalfW - 0.01; ++k)
			{
				const double Wide = std::min(1.5 + 1.1 * CourHash(r * 7.3 + k * 2.1) + (k == 0 && r % 2 ? 0.7 : 0.0), HalfW - X);
				const double Room = Crest(X + Wide * 0.5) + 1.5 * (CourHash(r * 1.9 + k * 4.3) - 0.62) - Y;   // ce qui reste de mur au-dessus de ce bloc
				if (Room > 0.0 && Room < 1.0 && r > 0)
				{
					// bloc de la ligne de rupture : épaufré, plus bas d'un bout, déchaussé de quelques degrés
					const double Tall = Course * (0.55 + 0.45 * CourHash(r * 2.3 + k * 6.7)), Slip = 0.12 * (CourHash(r * 8.9 + k * 1.7) - 0.5);
					const double Lean = 0.26 * (CourHash(r * 4.1 + k * 7.9) - 0.5), Chip = Wide * (0.62 + 0.3 * CourHash(r * 6.3 + k * 2.9));
					const double Side = CourHash(r * 5.7 + k * 3.7) < 0.5 ? -1.0 : 1.0;
					const FCourFrame Loose = G.Moved(Center + X + Wide * 0.5, Y - (Course - Tall) * 0.5, Z + Slip);
					M.Stone(EMat::Pale, Loose, FVector(0, -Tall * 0.18, 0), FVector(Wide - 0.02, Tall * 0.64, 1.5), 0.12, 0.5);
					M.Stone(EMat::Pale, Loose.Moved(Side * (Wide - Chip) * 0.5, Tall * 0.2, 0).Rolled(Lean), FVector(0, 0, 0), FVector(Chip, Tall * 0.62, 1.38), 0.17, 0.6);
				}
				else if (Room > 0.0)
				{
					const double Push = 0.07 * (CourHash(r * 3.7 + k * 5.9) - 0.5);
					M.Stone(EMat::Pale, G, FVector(Center + X + Wide * 0.5, Y, Z + Push), FVector(Wide - 0.02, Course - 0.02, 1.5), 0.05, 0.38 + 0.3 * CourHash(r * 5.1 + k * 3.3));
				}
				X += Wide;
			}
		}
		for (const double S : {-1.0, 1.0})   // contreforts à ressaut
		{
			const double Tall = S < 0.0 ? 5.2 : 7.6;
			M.Stone(EMat::Pale, G, FVector(Center + S * (HalfW + 0.5), Upper + 0.3 + Tall * 0.5, Z), FVector(1.2, Tall, 2.1), 0.08, 0.5);
			M.Stone(EMat::Pale, G, FVector(Center + S * (HalfW + 0.5), Upper + 0.45 + Tall, Z), FVector(1.5, 0.32, 2.4), 0.07, 0.6);
			M.Spire(EMat::Pale, G.Moved(Center + S * (HalfW + 0.5), Upper + 0.6 + Tall, Z), 0.75, 3.4, 4, 5);
		}

		auto Ring = [&](const FCourFrame& F, double R, double Radius, double From, double To, EMat Mat)
		{
			const int32 Steps = R > 1.0 ? 28 : 16;
			std::vector<FVector> Path;
			const bool bWhole = To - From > 0.999;
			for (int32 k = 0; k < (bWhole ? Steps : Steps + 1); ++k)
			{
				const double A = CourTau * (From + (To - From) * k / Steps);
				Path.push_back(F.At(std::cos(A) * R, std::sin(A) * R, 0));
			}
			M.Sweep(Mat, Path, Radius, R > 1.0 ? 7 : 5, bWhole, 0.6);
		};
		// la dernière lampe : grande, encore pleine, cerclée de ses rayons de bronze
		const FVector2D Last(1.5, Upper + 7.2);
		const FCourFrame Lamp = G.Moved(Center + Last.X, Last.Y, Front);
		Ring(Lamp.Moved(0, 0, -0.1), 1.5, 0.13, 0.0, 1.0, EMat::Bronze);
		Ring(Lamp.Moved(0, 0, -0.06), 1.95, 0.05, 0.0, 1.0, EMat::Bronze);
		for (int32 k = 0; k < 20; ++k)
		{
			const FCourFrame Ray = Lamp.Moved(0, 0, -0.06).Rolled(CourTau * k / 20.0).Moved(0, 1.62, 0);
			M.Lathe(EMat::Bronze, Ray, {{0.075, 0.0}, {0.05, 0.2}, {0.0, k % 5 == 0 ? 1.15 : 0.5}}, 6, true, 0.6);
		}
		M.Ball(EMat::Lune, Lamp, FVector(0, 0, 0.35), 1.38, 26);

		// veilleuses éteintes : niche noire, cercle de bronze, coupelle ; certaines n'ont plus que leur trou
		std::vector<FVector2D> Dead;
		for (int32 r = 0; r < 7; ++r)
		{
			for (int32 k = 0; k < 7; ++k)
			{
				const double Lx = -4.7 + k * 1.6 + (r % 2) * 0.75 + 0.7 * (CourHash(r * 2.7 + k * 9.1) - 0.5);
				const double Y = Upper + 1.9 + r * 1.55 + 0.6 * (CourHash(r * 6.1 + k * 1.3) - 0.5);
				const double Size = 0.17 + 0.36 * std::pow(CourHash(r * 4.9 + k * 3.1), 1.6);
				if (std::fabs(Lx) > HalfW - 0.5 || Y > Crest(Lx) - 2.1 || Y > Crest(Lx - 0.7) - 1.8 || Y > Crest(Lx + 0.7) - 1.8
					|| std::hypot(Lx - Last.X, Y - Last.Y) < 2.6)
				{
					continue;
				}
				const FCourFrame N = G.Moved(Center + Lx, Y, Front);
				const double Fate = CourHash(r * 8.3 + k * 4.7);
				M.Open = 0.2;
				M.Lathe(EMat::Fer, N.Moved(0, 0, -0.055).Pitched(-CourPi * 0.5), {{Size, -0.02}, {Size, 0.0}, {0.0, 0.0}}, 18, false, 0.1);
				M.Open = 1.0;
				Ring(N.Moved(0, 0, -0.07), Size + 0.05, 0.055, Fate < 0.25 ? 0.12 + Fate : 0.0, Fate < 0.25 ? 0.75 + Fate : 1.0, EMat::Bronze);
				if (Fate > 0.18)
				{
					M.Ball(EMat::Milieu, N, FVector(0, 0, 0.02), Size * 0.62, 10, 0.35);
				}
				if (Fate > 0.4)   // la fumée du soir où on l'a mouchée, restée sur la pierre
				{
					const double Tall = Size * (1.8 + 2.2 * Fate), Lean = 0.3 * (Fate - 0.6);
					M.Quad(EMat::Sombre, N.At(-Size * 0.7, Size * 0.6, -0.05), N.At(Size * 0.7, Size * 0.6, -0.05), N.At(Lean + 0.05, Size + Tall, -0.05), N.At(Lean - 0.05, Size + Tall, -0.05), -N.Z, 0.2);
				}
				Dead.push_back(FVector2D(Lx, Y));
			}
		}
		// fils de laiton entre veilleuses voisines : les constellations du registre
		for (size_t i = 0; i < Dead.size(); ++i)
		{
			size_t Near = i;
			double Best = 2.6;
			for (size_t j = i + 1; j < Dead.size(); ++j)
			{
				const double D = std::hypot(Dead[i].X - Dead[j].X, Dead[i].Y - Dead[j].Y);
				if (D < Best && CourHash(static_cast<double>(i) * 1.7 + static_cast<double>(j) * 0.9) > 0.35)
				{
					Best = D;
					Near = j;
				}
			}
			if (Near != i)
			{
				const FVector2D A = Dead[i], B = Dead[Near];
				const double Ux = (B.X - A.X) / Best, Uy = (B.Y - A.Y) / Best;
				M.Sweep(EMat::Bronze, {G.At(Center + A.X + Ux * 0.55, A.Y + Uy * 0.55, Front - 0.05), G.At(Center + B.X - Ux * 0.55, B.Y - Uy * 0.55, Front - 0.05)}, 0.03, 5);
			}
		}
		M.Light(EBSCourLight::LastStar, G.At(Center + Last.X, Last.Y - 0.6, Front - 3.2), Lights);
	}

	/** Statue ou candélabre, bannière ou feston : même règle que Godot pour les tentures et les bougies. */
	void Gallery(FCourBuilder& M, FCourBuilder& Fire, const FBSCourLayout& L, int32 SideIndex, TArray<FBSCourLight>& Lights)
	{
		// 0 est, 1 ouest, 2 sud ; X le long du mur, +Z vers l'extérieur
		const FCourFrame G = FCourFrame().Turned(SideIndex == 0 ? CourPi * 0.5 : (SideIndex == 1 ? -CourPi * 0.5 : 0.0));
		const int32 NameLength = SideIndex == 0 ? 3 : (SideIndex == 1 ? 5 : 3);   // « Est », « Ouest », « Sud » : le décalage des tentures de Godot
		const bool bSouth = SideIndex == 2;
		const double Length = bSouth ? 66.0 : 54.0, Half = Length * 0.5;
		const int32 N = static_cast<int32>(Length / Bay);
		const bool bDoor = SideIndex == 0 && L.Door.bPresent;
		const double DoorX = -L.Door.AlongM;   // vers le nord (−z) = +X local de la galerie est
		std::vector<FCourBay> Bays;
		std::vector<double> Lines;
		int32 DoorBay = -1;
		for (int32 i = 0; i < N; ++i)
		{
			FCourBay B{-Half + i * Bay, -Half + (i + 1) * Bay, false, ECourUpper::Whole};
			if (bDoor && std::fabs((B.X0 + B.X1) * 0.5 - DoorX) < 0.1)
			{
				DoorBay = i;
			}
			Bays.push_back(B);
		}
		if (DoorBay >= 0)
		{
			Bays[static_cast<size_t>(DoorBay)] = {DoorX - PortalHalf, DoorX + PortalHalf, true, ECourUpper::Whole};
			if (DoorBay > 0)
			{
				Bays[static_cast<size_t>(DoorBay - 1)].X1 = DoorX - PortalHalf;
			}
			if (DoorBay + 1 < N)
			{
				Bays[static_cast<size_t>(DoorBay + 1)].X0 = DoorX + PortalHalf;
			}
		}
		for (const FCourBay& B : Bays)
		{
			Lines.push_back(B.X0);
		}
		Lines.push_back(Bays.back().X1);
		// la galerie haute est en ruine : une colonne tombée emporte ses deux arcs, d'autres arcs n'ont perdu que leur clef
		auto Fallen = [&](int32 Line)
		{
			return Line > 1 && Line < N - 1 && std::abs(Line - DoorBay) > 1 && CourHash(Line * 5.7 + SideIndex * 2.3) < 0.2;
		};
		// trois travées hautes laissent la place au repère du côté : rosace à l'ouest, registre des astres au sud, hors de l'axe
		const bool bLandmark = SideIndex != 0;
		const double LandmarkX = bSouth ? -12.0 : 0.0;
		auto Cleared = [&](double X) { return bLandmark && std::fabs(X - LandmarkX) < 8.9; };
		for (int32 i = 0; i < N; ++i)
		{
			FCourBay& B = Bays[static_cast<size_t>(i)];
			if (Cleared((B.X0 + B.X1) * 0.5))
			{
				B.Upper = ECourUpper::Gone;
				continue;
			}
			B.Upper = Fallen(i) || Fallen(i + 1) ? ECourUpper::Gone : (!B.bPortal && CourHash(i * 2.9 + SideIndex * 7.1) < 0.25 ? ECourUpper::Broken : ECourUpper::Whole);
		}

		const double ZFront = GalleryIn + 0.6, ZBack = GalleryOut - 0.9, Spring = GalleryFloor + ColumnH;
		// soubassement, nez de sol mouluré et dallage
		M.Stone(EMat::Milieu, G, FVector(0, GalleryFloor * 0.5 - 0.08, (GalleryIn + GalleryOut) * 0.5), FVector(Length + 8.0, GalleryFloor - 0.16, GalleryOut - GalleryIn + 1.9), 0.04, 0.4);
		M.Stone(EMat::Pale, G, FVector(0, GalleryFloor - 0.08, (GalleryIn + GalleryOut) * 0.5), FVector(Length + 8.0, 0.16, GalleryOut - GalleryIn + 2.1), 0.05, 0.5);
		M.Open = 0.55;
		M.Box(EMat::Sol, G, FVector(0, GalleryFloor + 0.004, (GalleryIn + GalleryOut) * 0.5 + 0.3), FVector(Length + 7.0, 0.016, GalleryOut - GalleryIn));
		M.Open = 1.0;

		// mur du fond : un pan par travée, niche à arc brisé, bandeau ; ouvert devant la porte de forge
		for (int32 i = 0; i < N; ++i)
		{
			const FCourBay& B = Bays[static_cast<size_t>(i)];
			const double X = (B.X0 + B.X1) * 0.5, W = B.X1 - B.X0;
			M.Open = 0.28;
			if (B.bPortal)
			{
				for (const double S : {-1.0, 1.0})
				{
					const double Hw = (W * 0.5 - DoorHalf);
					M.Box(EMat::Sombre, G, FVector(X + S * (DoorHalf + Hw * 0.5), DoorTop * 0.5, GalleryOut + 0.6), FVector(Hw, DoorTop, 1.2), 0.45);
					M.Lathe(EMat::Pale, G.Moved(X + S * (DoorHalf + 0.18), GalleryFloor, GalleryOut - 0.12), {{0.26, 0.0}, {0.26, 0.3}, {0.16, 0.42}, {0.16, 9.6}, {0.24, 9.75}, {0.3, 10.1}}, 12, true, 0.5);
				}
				CrownWall(M, G, B.X0, B.X1, DoorTop, 5);
				ForgeVault(M, G.Moved(X, GalleryFloor, GalleryOut + 0.6));
				continue;
			}
			const double R = std::min(1.9, W * 0.5 - 0.75);
			M.Box(EMat::Sombre, G, FVector(X, 6.0, GalleryOut + 0.95), FVector(W, 12.0, 0.5), 0.35);
			CrownWall(M, G, B.X0, B.X1, 12.0, i + SideIndex * 11);
			const FCourFrame Niche = G.Moved(X, 5.6, GalleryOut + 0.35);
			M.Open = 0.36;
			M.ArchWall(EMat::Sombre, Niche, R, 0.35, W * 0.5, 12.0 - 5.6, 0.7, 0.5);
			for (const double S : {-1.0, 1.0})
			{
				M.Box(EMat::Sombre, G, FVector(X + S * (R + W * 0.5) * 0.5, 2.8, GalleryOut + 0.35), FVector(W * 0.5 - R, 5.6, 0.7), 0.5);
				M.Lathe(EMat::Pale, G.Moved(X + S * R, GalleryFloor, GalleryOut - 0.02), {{0.17, 0.0}, {0.17, 0.25}, {0.1, 0.35}, {0.1, 4.35}, {0.17, 4.5}, {0.2, 4.8}}, 10, true, 0.45);
			}
			M.ArchRoll(EMat::Pale, Niche, R, R * 0.35, -0.37, 0.1, 18);
			M.ArchRoll(EMat::Sombre, Niche, R + 0.24, R * 0.35, -0.36, 0.06, 18);
			M.Stone(EMat::Sombre, G, FVector(X, GalleryFloor + 0.35, GalleryOut - 0.06), FVector(W, 0.7, 0.16), 0.03, 0.5);
		}

		// colonnade avant et arrière, colonnes de la galerie haute
		for (size_t i = 0; i < Lines.size(); ++i)
		{
			M.Open = 0.92;
			Column(M, G, FVector(Lines[i], GalleryFloor, ZFront), ColumnH, 1.3, EMat::Pale, false, bSouth);   // le sud est dans le dos de la caméra
			M.Open = 0.42;
			Column(M, G, FVector(Lines[i], GalleryFloor, ZBack), ColumnH, 1.0, EMat::Pale, false, true);
			M.Open = 1.0;
			// quelques colonnes hautes sont tombées : la ligne de crête est brisée
			const bool bFallen = Fallen(static_cast<int32>(i));
			if (!Cleared(Lines[i] * 1.2))   // les colonnes du milieu ; celles du bord portent encore l'arc voisin
			{
				Column(M, G, FVector(Lines[i], Upper + 0.5, GalleryIn + 1.6), bFallen ? 1.6 + CourHash(i * 3.1) : 4.6, 0.9, EMat::Pale, bFallen, true);
			}
			// console sous la corniche et contrefort adossé
			M.Stone(EMat::Pale, G, FVector(Lines[i], (Spring + Upper) * 0.5, GalleryIn + 0.02), FVector(0.62, Upper - Spring, 0.3), 0.04, 0.5);
			M.Lathe(EMat::Pale, G.Moved(Lines[i], Upper - 0.72, GalleryIn - 0.12), {{0.0, -0.5}, {0.14, -0.3}, {0.2, -0.05}, {0.34, 0.2}, {0.36, 0.32}}, 10, true, 0.6);
		}

		for (int32 i = 0; i < N; ++i)
		{
			const FCourBay& B = Bays[static_cast<size_t>(i)];
			const double X = (B.X0 + B.X1) * 0.5, W = B.X1 - B.X0;
			const double Rin = W * 0.5 - 0.65, Rout = Rin + 0.55;
			const double Ys = B.bPortal ? Upper - 0.35 - Rout : Spring;
			const FCourFrame A = G.Moved(X, Ys, ZFront);
			// trois ordres en retrait : claveaux, boudin, claveaux du fond ; mur de l'arc jusqu'à la corniche
			M.Open = 0.95;
			M.Arch(EMat::Pale, A, Rin, Rout, 1.4, B.bPortal ? 21 : 15);
			M.ArchRoll(EMat::Pale, A, Rin + 0.03, 0.0, -0.46, 0.09);
			M.ArchRoll(EMat::Pale, A, Rin + 0.03, 0.0, 0.46, 0.09);
			M.ArchRoll(EMat::Pale, A, Rout + 0.07, 0.0, -0.66, 0.075, 22);
			M.ArchWall(EMat::Pale, A, Rout - 0.05, 0.0, W * 0.5, Upper - Ys, 1.2, 0.5);
			if (B.bPortal)
			{
				for (const double S : {-1.0, 1.0})   // piédroits du portail : trois colonnettes par côté
				{
					for (int32 k = 0; k < 3; ++k)
					{
						M.Lathe(EMat::Pale, G.Moved(X + S * (Rin + 0.12), GalleryFloor, ZFront + (k - 1) * 0.48),
							{{0.24, 0.0}, {0.24, 0.35}, {0.15, 0.5}, {0.15, Ys - GalleryFloor - 0.5}, {0.2, Ys - GalleryFloor - 0.4}, {0.28, Ys - GalleryFloor}}, 12, true, 0.55);
					}
				}
			}
			else
			{
				// œil quadrilobé dans chaque écoinçon
				for (const double S : {-1.0, 1.0})
				{
					const double Ex = X + S * (W * 0.5 - 0.42), Ey = Upper - 0.72;
					for (int32 k = 0; k < 4; ++k)
					{
						const double T = CourTau * k / 4.0;
						std::vector<FVector> Lobe;
						for (int32 q = 0; q < 12; ++q)
						{
							const double U = CourTau * q / 12.0;
							Lobe.push_back(G.At(Ex + std::cos(T) * 0.13 + std::cos(U) * 0.13, Ey + std::sin(T) * 0.13 + std::sin(U) * 0.13, GalleryIn - 0.01));
						}
						M.Sweep(EMat::Pale, Lobe, 0.035, 5, true, 0.6);
					}
				}
				M.Open = 0.3;
				Vault(M, G, B.X0, B.X1, ZFront + 0.6, GalleryOut, Spring, std::min(2.7, W * 0.5 - 0.3), i == 0 || Bays[static_cast<size_t>(i - 1)].bPortal);
			}
			if (B.bPortal)
			{
				// berceau plus haut au-dessus de la porte, joues pleines vers les voûtes voisines
				M.Open = 0.3;
				constexpr int32 Seg = 16;
				for (int32 k = 0; k < Seg; ++k)
				{
					const double T0 = CourPi * k / Seg, T1 = CourPi * (k + 1) / Seg;
					auto Q = [&](double T, double Z) { return G.At(X + std::cos(T) * W * 0.5, 9.3 + std::sin(T) * 3.1, Z); };
					M.Quad(EMat::Sombre, Q(T0, PortalBack), Q(T1, PortalBack), Q(T1, GalleryOut), Q(T0, GalleryOut), G.At(X, 9.3, 35.0) - Q((T0 + T1) * 0.5, 35.0), 0.5);
				}
				// caisson au-dessus du plancher, que la voûte traverse : rien ne se croise, vu d'en haut ou d'en bas
				M.Stone(EMat::Sombre, G, FVector(X, 12.52, (PortalBack + GalleryOut) * 0.5), FVector(W + 0.5, 0.16, GalleryOut - PortalBack + 0.4), 0.04, 0.45);
				M.Box(EMat::Sombre, G, FVector(X, 11.95, PortalBack - 0.08), FVector(W + 0.3, 1.1, 0.16), 0.4);
				for (const double S : {-1.0, 1.0})
				{
					M.Box(EMat::Sombre, G, FVector(X + S * (W * 0.5 + 0.07), 11.95, (PortalBack + GalleryOut) * 0.5), FVector(0.16, 1.1, GalleryOut - PortalBack), 0.4);
				}
				for (const double S : {-1.0, 1.0})
				{
					const FCourFrame Cheek = G.Moved(X + S * W * 0.5, Spring, (ZFront + 0.6 + GalleryOut) * 0.5).Turned(CourPi * 0.5);
					M.ArchWall(EMat::Sombre, Cheek, 2.65, 0.0, (GalleryOut - ZFront - 0.6) * 0.5, 9.4 - Spring + 1.6, 0.3, 0.5);
				}
			}
			M.Open = 1.0;

			// tentures, statues, candélabres, garde-corps
			if (!B.bPortal)
			{
				// bannières seules au sud, festons seuls à l'ouest, les deux à l'est : chaque façade se reconnaît sans son couronnement
				if ((i + NameLength) % 3 == 0 && SideIndex != 1)
				{
					Banner(M, G, FVector(X, Upper - 0.6, GalleryIn - 0.1), 2.2, 5.2);
				}
				else if ((i + NameLength) % 3 == 1 && !bSouth)
				{
					Swag(M, G, FVector(X, Spring + 0.3, GalleryIn - 0.12), W - 0.8, 1.6);
				}
				M.Open = 0.5;
				if (i % 2 == 0)
				{
					M.Light(EBSCourLight::Gallery, G.At(X, GalleryFloor + 4.4, (GalleryIn + GalleryOut) * 0.5 + 0.4), Lights);
					Candelabra(M, Fire, G, FVector(X, GalleryFloor, GalleryOut - 2.2), i % 4 == 0, Lights);
				}
				else if (i > 1 || bSouth)
				{
					Astronomer(M, G, FVector(X, GalleryFloor, GalleryOut - 0.75));
				}
				M.Open = 1.0;
				const bool bBrazier = std::fabs(std::fabs(X) - 12.0) < 3.1;
				if (!bBrazier && i > 0 && i + 1 < N)
				{
					Balustrade(M, G, FVector(B.X0 + 1.0, GalleryFloor, ZFront), FVector(B.X1 - 1.0, GalleryFloor, ZFront), 0.95);
				}
			}

			// galerie haute : arc brisé, remplage à deux lancettes et œil
			const double Ru = W * 0.5 - 0.5;
			const FCourFrame Hi = G.Moved(X, Upper + 5.1, GalleryIn + 1.6);
			const bool bBroken = B.Upper == ECourUpper::Broken;
			if (B.Upper == ECourUpper::Gone)
			{
				continue;
			}
			M.Arch(EMat::Pale, Hi, Ru, Ru + 0.42, 0.9, 13, 0.22, bBroken ? 5 : 0);
			if (!bBroken)
			{
				M.ArchRoll(EMat::Pale, Hi, Ru + 0.02, Ru * 0.22, -0.3, 0.07);
				M.ArchWall(EMat::Pale, Hi, Ru + 0.38, 0.22, W * 0.5, 4.0, 0.8, 0.5);
				for (const int32 S : {-1, 1})   // la tranche du mur se voit là où la travée voisine est tombée
				{
					const int32 Next = i + S;
					if (Next < 0 || Next >= N || Bays[static_cast<size_t>(Next)].Upper != ECourUpper::Whole)
					{
						const double E = S * W * 0.5;
						M.Quad(EMat::Pale, Hi.At(E, 0, -0.4), Hi.At(E, 0, 0.4), Hi.At(E, 4.0, 0.4), Hi.At(E, 4.0, -0.4), Hi.X * static_cast<double>(S), 0.42);
					}
				}
			}
		}

		// frise d'arcatures, corniche à denticules, garde-corps, couronnement crénelé
		M.Stone(EMat::Pale, G, FVector(0, Upper - 0.12, GalleryIn + 0.7), FVector(Length + 4.0, 0.2, 1.9), 0.05, 0.45);
		M.Stone(EMat::Pale, G, FVector(0, Upper + 0.14, GalleryIn + 0.7), FVector(Length + 4.0, 0.3, 2.5), 0.08, 0.55);
		M.Stone(EMat::Pale, G, FVector(0, Upper + 0.4, GalleryIn + 0.6), FVector(Length + 4.0, 0.22, 2.2), 0.06, 0.6);
		const int32 Dentils = static_cast<int32>((Length + 3.6) / 0.62);
		for (int32 k = 0; k < Dentils; ++k)
		{
			M.Box(EMat::Pale, G, FVector(-(Length + 3.6) * 0.5 + (k + 0.5) * 0.62, Upper - 0.1, GalleryIn - 0.36), FVector(0.28, 0.2, 0.26), 0.6);
		}
		// plancher de la galerie haute, derrière la corniche
		auto Planks = [&](double X0, double X1)
		{
			M.Box(EMat::Sombre, G, FVector((X0 + X1) * 0.5, Upper + 0.42, (GalleryIn + GalleryOut) * 0.5 + 1.2), FVector(X1 - X0, 0.12, GalleryOut - GalleryIn - 1.6), 0.4);
		};
		const double Tip = (Length + 4.0) * 0.5;
		if (DoorBay >= 0)   // la voûte du portail monte plus haut que le plancher : il s'arrête de part et d'autre
		{
			Planks(-Tip, DoorX - PortalHalf);
			Planks(DoorX + PortalHalf, Tip);
		}
		else
		{
			Planks(-Tip, Tip);
		}
		Balustrade(M, G, FVector(-Half - 1.5, Upper + 0.5, GalleryIn - 0.1), FVector(Half + 1.5, Upper + 0.5, GalleryIn - 0.1), 1.0);
		// architrave par tronçons : absente au-dessus des arcs tombés
		for (int32 i = 0; i < N; ++i)
		{
			const FCourBay& B = Bays[static_cast<size_t>(i)];
			if (B.Upper != ECourUpper::Whole)
			{
				continue;
			}
			const double X = (B.X0 + B.X1) * 0.5, W = B.X1 - B.X0;
			M.Stone(EMat::Pale, G, FVector(X, Upper + 9.6, GalleryIn + 1.6), FVector(W - 0.03, 1.0, 1.3), 0.06, 0.4 + 0.2 * CourHash(i * 1.1));
			M.Stone(EMat::Pale, G, FVector(X, Upper + 10.2, GalleryIn + 1.6), FVector(W - 0.03, 0.24, 1.6), 0.06, 0.6);
			const int32 Merlons = static_cast<int32>(W / 1.9);
			for (int32 k = 0; k < Merlons; ++k)
			{
				if (CourHash(k * 3.3 + i * 1.7 + SideIndex) < 0.2)
				{
					continue;
				}
				M.Stone(EMat::Pale, G, FVector(B.X0 + (k + 0.5) * W / Merlons, Upper + 10.72, GalleryIn + 1.6), FVector(0.95, 0.8, 1.1), 0.07, 0.5);
			}
		}
		for (size_t i = 0; i < Lines.size(); ++i)
		{
			const bool bBefore = i > 0 && Bays[i - 1].Upper == ECourUpper::Whole;
			const bool bAfter = i < static_cast<size_t>(N) && Bays[i].Upper == ECourUpper::Whole;
			if (bBefore || bAfter)
			{
				const FCourFrame Pin = G.Moved(Lines[i], Upper + 10.3, GalleryIn + 1.6);
				M.Stone(EMat::Pale, Pin, FVector(0, 0.45, 0), FVector(0.9, 0.9, 0.9), 0.06, 0.5);
				M.Spire(EMat::Pale, Pin.Moved(0, 0.9, 0), 0.6, 2.9, 4, 4);
			}
		}

		// escalier monumental vers le balcon, au bout nord ou sud des galeries est et ouest
		if (!bSouth)
		{
			constexpr int32 Steps = 14;
			constexpr double Rise = 0.22, Tread = 0.42;
			const FCourFrame S = G.Moved(-Half + 1.0, GalleryFloor, GalleryIn + 2.5);
			M.Open = 0.7;
			for (int32 k = 0; k < Steps; ++k)
			{
				M.Stone(EMat::Pale, S, FVector((k + 0.5) * Tread, Rise * (k + 1) * 0.5, 1.6), FVector(Tread, Rise * (k + 1), 3.0), 0.03, 0.4 + 0.03 * (k % 4));
			}
			M.Stone(EMat::Pale, S, FVector(Steps * Tread + 1.5, Rise * Steps * 0.5, 1.6), FVector(3.0, Rise * Steps, 3.0), 0.05, 0.5);
			Balustrade(M, S, FVector(0, 0.2, 0.2), FVector(Steps * Tread, Rise * Steps, 0.2), 0.95);
			M.Open = 1.0;
		}
		if (SideIndex == 1)
		{
			RoseGable(M, G);
		}
		else if (bSouth)
		{
			Colossus(M, G);
			StarRegister(M, G, Lights);
		}
		for (const double X : {-12.0, 12.0})
		{
			Brazier(M, Fire, G, FVector(X, GalleryFloor, GalleryIn - 0.4), Lights);
		}
	}

	// --- Nord, tours, lointain ----------------------------------------------------------------------------------------

	void North(FCourBuilder& M, FCourBuilder& Fire, TArray<FBSCourLight>& Lights)
	{
		const FCourFrame W;
		M.Stone(EMat::Milieu, W, FVector(0, -0.25, -WallLine - 1.0), FVector(66.0, 0.5, 2.6), 0.06, 0.45);
		M.Stone(EMat::Pale, W, FVector(0, 0.17, -WallLine - 0.35), FVector(66.0, 0.35, 0.9), 0.06, 0.5);
		// garde-corps rompu devant l'astrolabe : le vide s'ouvre par une brèche
		Balustrade(M, W, FVector(-27.0, 0.35, -WallLine - 0.35), FVector(-1.3, 0.35, -WallLine - 0.35), 1.05);
		Balustrade(M, W, FVector(5.6, 0.35, -WallLine - 0.35), FVector(27.0, 0.35, -WallLine - 0.35), 1.05);
		for (int32 k = 0; k < 5; ++k)
		{
			const double S = 0.24 + 0.2 * CourHash(k * 2.3);
			M.Stone(EMat::Pale, W.Moved(-0.4 + k * 1.2, 0.35 + S * 0.4, -WallLine - 0.35 + 0.3 * (CourHash(k * 4.0) - 0.5)).Turned(k * 2.1).Rolled(0.2), FVector(0, 0, 0), FVector(S * 1.6, S * 0.8, S), 0.04, 0.5);
		}
		// falaise : contreforts de roche qui plongent dans la brume
		M.Box(EMat::Sombre, W, FVector(0, -20.5, -WallLine - 4.0 + 1.4), FVector(80.0, 40.0, 4.0), 0.3);
		for (int32 i = 0; i < 9; ++i)
		{
			const double X = -36.0 + i * 9.0, H = 14.0 + ((i * 7) % 5) * 3.0;
			const FCourFrame R = W.Moved(X, -0.5, -WallLine - 5.0 - (i % 2) * 1.5);
			M.Lathe(EMat::Sombre, R, {{0.4, -H * 1.5}, {1.6, -H}, {2.6, -H * 0.55}, {3.2, -H * 0.2}, {2.9, -0.4}, {0.0, -0.1}}, 9, false, 0.35, 0.2, i * 0.37);
		}
		// deux arcades en ruine qui encadrent l'astrolabe
		for (const double S : {-1.0, 1.0})
		{
			const FCourFrame B = W.Moved(S * 16.0, 0.0, -WallLine - 2.2);
			M.Stone(EMat::Pale, B, FVector(0, 0.1, 0), FVector(9.6, 0.5, 3.0), 0.08, 0.4);
			for (const double K : {-1.0, 1.0})
			{
				const bool bOuterBroken = K == S;
				Column(M, B, FVector(K * 3.2, 0.35, 0), 10.5, 1.5);
				M.Stone(EMat::Pale, B, FVector(K * 3.2, 11.45, 0), FVector(1.5, 1.2, 1.5), 0.08, 0.5);
				if (!bOuterBroken)
				{
					M.Spire(EMat::Pale, B.Moved(K * 3.2, 12.05, 0), 0.95, 3.4, 4, 5);
				}
			}
			const FCourFrame A = B.Moved(0, 10.85, 0);
			M.Arch(EMat::Pale, A, 2.5, 3.3, 1.6, 15, 0.2, S < 0 ? 3 : 4);
			for (int32 k = 0; k < 3; ++k)   // claveaux tombés au pied de l'arc
			{
				M.Stone(EMat::Pale, B.Moved(-1.2 + k * 1.1, 0.62 + 0.1 * k, 0.5 * (k % 2)).Turned(k * 1.3).Rolled(0.25 * k), FVector(0, 0, 0), FVector(0.8, 0.55, 0.9), 0.05, 0.45);
			}
			Swag(M, B, FVector(0, 10.4, 0.85), 5.2, 1.4);
			Candelabra(M, Fire, B, FVector(S * -4.6, 0.35, 1.2), true, Lights);
			Brazier(M, Fire, W, FVector(S * 16.0, 0.0, -WallLine - 1.4), Lights);
		}
		for (const double S : {-1.0, 1.0})   // massifs d'angle vers les galeries
		{
			const FCourFrame C = W.Moved(S * 32.0, 0.0, -WallLine - 1.5);
			Column(M, C, FVector(0, 0, 0), 12.5, 2.6);
			for (int32 k = 0; k < 4; ++k)
			{
				M.Spire(EMat::Pale, C.Moved((k & 1 ? 1.3 : -1.3), 12.5, (k & 2 ? 1.3 : -1.3)), 0.42, 2.4, 4, 3);
			}
			M.Stone(EMat::Pale, C, FVector(0, 13.1, 0), FVector(2.2, 1.2, 2.2), 0.08, 0.5);
			M.Spire(EMat::Pale, C.Moved(0, 13.7, 0), 1.3, 6.6, 8, 7);
			Banner(M, C.Turned(-S * CourPi * 0.5), FVector(0, 10.5, -1.45), 1.8, 5.5);
		}
	}

	void Tower(FCourBuilder& M, const FVector& P, double Scale, bool bLit)
	{
		FCourFrame T;
		T.O = P;
		const double H = 22.0 * Scale;
		M.Stone(EMat::Pale, T, FVector(0, 0.8, 0), FVector(8.6, 1.6, 8.6), 0.2, 0.4);
		M.Stone(EMat::Pale, T, FVector(0, H * 0.5, 0), FVector(7.0, H, 7.0), 0.12, 0.45);
		for (const double Y : {0.34, 0.62})   // bandeaux qui coupent le fût en trois étages
		{
			M.Stone(EMat::Pale, T, FVector(0, H * Y, 0), FVector(7.5, 0.4, 7.5), 0.1, 0.6);
		}
		for (int32 k = 0; k < 4; ++k)
		{
			const double Sx = k & 1 ? 1.0 : -1.0, Sz = k & 2 ? 1.0 : -1.0;
			// contreforts à trois ressauts
			for (int32 s = 0; s < 3; ++s)
			{
				const double W = 2.1 - 0.35 * s, Y0 = H * (s == 0 ? 0.0 : (s == 1 ? 0.34 : 0.6)), Y1 = H * (s == 0 ? 0.36 : (s == 1 ? 0.62 : 0.84));
				M.Stone(EMat::Pale, T, FVector(Sx * 3.55, (Y0 + Y1) * 0.5, Sz * 3.55), FVector(W, Y1 - Y0, W), 0.08, 0.5 + 0.05 * s);
			}
			M.Spire(EMat::Pale, T.Moved(Sx * 3.55, H * 0.84, Sz * 3.55), 1.05, 4.6, 4, 6);
		}
		for (int32 k = 0; k < 4; ++k)
		{
			const FCourFrame Side = T.Turned(k * CourPi * 0.5);
			// lancettes géminées, vitrail éclairé la nuit
			for (const double X : {-0.85, 0.85})
			{
				const FCourFrame A = Side.Moved(X, H * 0.75, 3.52);
				M.Arch(EMat::Pale, A, 0.55, 0.78, 0.36, 9, 0.35);
				M.Box(bLit ? EMat::Fenetre : EMat::Sombre, Side, FVector(X, H * 0.75 - 0.75, 3.51), FVector(1.06, 2.1, 0.08), 0.2 + 0.6 * CourHash(k + X + P.X));
				for (const double J : {-0.63, 0.63})
				{
					M.Stone(EMat::Pale, Side, FVector(X + J, H * 0.75 - 0.95, 3.58), FVector(0.2, 1.9, 0.3), 0.03, 0.6);
				}
				M.Box(EMat::Fer, Side, FVector(X, H * 0.75 - 0.75, 3.58), FVector(0.05, 2.1, 0.05));
			}
			M.Arch(EMat::Pale, Side.Moved(0, H * 0.45, 3.5), 0.4, 0.62, 0.3, 7, 0.4);
			M.Box(EMat::Sombre, Side, FVector(0, H * 0.45 - 0.5, 3.5), FVector(0.8, 1.6, 0.06), 0.1);
			for (int32 m = 0; m < 5; ++m)
			{
				M.Stone(EMat::Pale, Side, FVector(-3.2 + m * 1.6, H + 1.25, 3.55), FVector(0.95, 0.95, 0.6), 0.06, 0.5);
				M.Lathe(EMat::Pale, Side.Moved(-3.2 + m * 1.6, H - 0.55, 3.6), {{0.0, -0.6}, {0.2, -0.25}, {0.38, 0.35}}, 8, true, 0.5);
			}
		}
		M.Stone(EMat::Pale, T, FVector(0, H + 0.4, 0), FVector(8.1, 0.8, 8.1), 0.15, 0.55);
		M.Spire(EMat::Sombre, T.Moved(0, H + 0.8, 0), 3.7, 12.5 * Scale, 8, 12, 0.5);
	}

	void Horizon(FCourBuilder& M, bool bLit)
	{
		const double Spots[8][3] = {{-70, 4, -95}, {58, 10, -110}, {-30, -8, -140}, {95, -2, -60}, {-105, 6, -40}, {20, 18, -170}, {-120, -6, 30}, {110, 8, 40}};
		for (int32 i = 0; i < 8; ++i)
		{
			Island(M, FVector(Spots[i][0], Spots[i][1], Spots[i][2]), 9.0 + ((i * 5) % 7), i, bLit);
		}
		// chaîne de flèches derrière les galeries, pied noyé dans la brume
		for (int32 i = 0; i < 14; ++i)
		{
			const double A = -CourPi * 0.92 + i * (CourPi * 1.84 / 13.0), D = 150.0 + ((i * 37) % 40);
			const FVector P(std::cos(A) * D, -22.0, std::sin(A) * D);
			if (P.Z > 40.0)
			{
				continue;
			}
			FCourFrame F;
			F.O = P;
			F = F.Turned(CourHash(i * 1.7) * 1.2);
			const double H = 30.0 + ((i * 13) % 18);
			const EMat Far = EMat::Lointain;
			M.Lathe(Far, F, {{7.0, 0.0}, {5.4, H * 0.3}, {4.8, H * 0.86}, {6.0, H * 0.9}, {6.0, H}, {4.6, H + 0.5}}, 16, false, 0.45);
			for (const double Y : {0.34, 0.6})   // bandeaux
			{
				const double Rr = CourMix(5.4, 4.8, (Y - 0.3) / 0.56);
				M.Lathe(Far, F, {{Rr - 0.1, H * Y - 0.5}, {Rr + 0.45, H * Y - 0.3}, {Rr + 0.45, H * Y + 0.3}, {Rr - 0.1, H * Y + 0.5}}, 16, false, 0.6);
			}
			Crown(M, F, 6.0, H, 1.3, 12);
			M.Spire(Far, F.Moved(0, H + 0.5, 0), 5.2, 17.0 + 6.0 * CourHash(i * 2.2), 12, 0, 0.35);
			for (int32 k = 0; k < 3; ++k)
			{
				const double Tx = 9.0 + k * 6.0, Th = H * (0.62 - 0.12 * k + 0.1 * CourHash(i + k * 2.0));
				M.Box(Far, F, FVector(Tx - 2.0, Th * 0.4, 1.5), FVector(7.0, Th * 0.8, 4.0), 0.4);
				M.Lathe(Far, F.Moved(Tx, 0, 1.0), {{2.6, 0.0}, {2.2, Th * 0.9}, {2.8, Th * 0.94}, {2.8, Th}}, 12, false, 0.45);
				Crown(M, F.Moved(Tx, 0, 1.0), 2.8, Th, 0.8, 8);
				M.Spire(Far, F.Moved(Tx, Th, 1.0), 2.4, 7.5, 12, 0, 0.35);
			}
			for (int32 w = 0; w < 6; ++w)
			{
				const double Wa = CourTau * CourHash(w * 3.1 + i), Y = H * (0.35 + 0.5 * CourHash(w * 1.3 + i * 2.0));
				M.Box(bLit ? EMat::Fenetre : EMat::Sombre, F.Turned(-Wa).Moved(5.0, Y, 0), FVector(0, 0, 0), bLit ? FVector(0.5, 1.3, 0.45) : FVector(0.5, 2.2, 0.7), bLit ? CourHash(w + i) : 0.0);
			}
		}
	}

	void Astrolabe(FBSCourDecor& Out)
	{
		const FVector At(0, 6.5, -58.0);   // plus bas que Godot : le croissant et l'anneau tiennent dans la vue de jeu
		struct FCourRing { double R = 0.0, W = 0.0, T = 0.0; FVector Tilt = FVector::ZeroVector; double A0 = 0.0, Sweep = 0.0; };
		const FCourRing Rings[3] = {{19.0, 2.8, 1.5, FVector(62, -12, 18), 0.4, 5.6}, {14.5, 2.2, 1.2, FVector(-48, 20, -16), 1.9, 5.9},
			{10.5, 1.7, 1.0, FVector(75, 34, 6), 3.3, 5.8}};
		for (int32 i = 0; i < 3; ++i)
		{
			FBSCourBlock& B = Out.Blocks.AddDefaulted_GetRef();
			B.Name = i == 0 ? TEXT("Anneau1") : (i == 1 ? TEXT("Anneau2") : TEXT("Anneau3"));
			FCourBuilder M(B);
			B.bCastShadow = false;   // il tourne : son ombre serait recalculée à chaque image, et elle tombe dans le vide
			OrbitRing(M, FCourFrame(), Rings[i].R, Rings[i].W, Rings[i].T, Rings[i].A0, Rings[i].Sweep, 4, EMat::PaleMobile, EMat::BronzeMobile);
			// lacet positif de Godot = lacet négatif d'Unreal
			PlaceBlock(B, FCourFrame::Euler(At, Rings[i].Tilt), -(0.012 + 0.006 * i) * (i % 2 == 0 ? 1.0 : -1.0));
		}
		FBSCourBlock& Heart = Out.Blocks.AddDefaulted_GetRef();
		Heart.Name = TEXT("Astrolabe");
		FCourBuilder M(Heart);
		FCourFrame F;
		F.O = At;
		for (int32 k = 0; k < 2; ++k)   // axe et traverse
		{
			const FCourFrame R = k == 0 ? F : F.Rolled(CourPi * 0.5);
			M.Lathe(EMat::Bronze, R, {{0.0, -12.0}, {0.1, -11.2}, {0.14, -10.6}, {0.14, -6.0}, {0.24, -5.9}, {0.24, -5.6}, {0.12, -5.5}, {0.12, 5.5}, {0.24, 5.6}, {0.24, 5.9},
				{0.14, 6.0}, {0.14, 10.6}, {0.1, 11.2}, {0.0, 12.0}}, 12);
		}
		for (const double S : {-1.0, 1.0})
		{
			M.Ball(EMat::Bronze, F, FVector(0, S * 10.5, 0), 0.72, 18);
			std::vector<FVector> Collar;
			for (int32 k = 0; k < 20; ++k)
			{
				Collar.push_back(F.At(std::cos(CourTau * k / 20.0) * 0.86, S * 10.5, std::sin(CourTau * k / 20.0) * 0.86));
			}
			M.Sweep(EMat::Bronze, Collar, 0.09, 6, true);
		}
		Crescent(M, F.Rolled(-0.42).Turned(-0.25), 5.2, 1.9, EMat::Lune);
		FBSCourLight Glow;
		Glow.Kind = EBSCourLight::Focal;
		Glow.Location = BSRadomeSpace::ToUnreal(At + FVector(0, 0, 4.0));
		Out.Lights.Add(Glow);
	}
}

void FBSCourDecor::FillRelief(const FBSCourLayout& L, FBSCourBlock& Block)
{
	using namespace BSCourCourtImpl;
	FCourBuilder Relief(Block);
	Ground(Relief, L);
	for (const FBSCourFeature& F : L.Features)
	{
		switch (F.Kind)
		{
		case EBSCourFeature::Pit: Basin(Relief, F); break;
		case EBSCourFeature::Dais: Dais(Relief, F); break;
		case EBSCourFeature::Plinth: Plinth(Relief, F); break;
		case EBSCourFeature::Stump: Stump(Relief, F); break;
		case EBSCourFeature::Terrace: Terrace(Relief, F, L.Rules.HalfSize); break;
		default: break;
		}
	}
	Rubble(Relief, L);
	Heaps(Relief, L);
	Impacts(Relief, L);
	for (const FVector2D& P : L.SlabPoints())
	{
		GateSlab(Relief, P, L.WalkHeight(P), L.SlabSize);
	}
}

void FBSCourDecor::BuildCourt(const FBSCourLayout& L, FBSCourDecor& Out)
{
	using namespace BSCourCourtImpl;
	const bool bNight = !L.Look.bDay;
	// réserve : les références de blocs restent valables pendant toute la construction
	Out.Blocks.Reserve(16);
	auto Add = [&Out](const TCHAR* Name, bool bShadow) -> FBSCourBlock&
	{
		FBSCourBlock& B = Out.Blocks.AddDefaulted_GetRef();
		B.Name = Name;
		B.bCastShadow = bShadow;
		return B;
	};
	FCourBuilder Fire(Add(TEXT("Feux"), false));

	FillRelief(L, Add(TEXT("Relief"), true));
	const TCHAR* const Sides[3] = {TEXT("Est"), TEXT("Ouest"), TEXT("Sud")};
	for (int32 i = 0; i < 3; ++i)
	{
		// la galerie sud est à contre-jour : son ombre entière plongerait la cour dans le noir
		FCourBuilder M(Add(Sides[i], i != 2));
		Gallery(M, Fire, L, i, Out.Lights);
	}
	{
		// un toit bas et invisible garde l'intérieur du sud à l'ombre, sans que celle-ci entre de plus de 3 m dans la cour
		FBSCourBlock& Shade = Add(TEXT("OmbreSud"), true);
		Shade.bShadowOnly = true;
		FCourBuilder M(Shade);
		M.Box(EMat::Sombre, FCourFrame(), FVector(0, 3.6, 38.0), FVector(104.0, 0.2, 12.6), 0.5);
		// mur du fond : le soleil ne passe plus par-dessus pour rayer colonnes et voûtes
		M.Box(EMat::Sombre, FCourFrame(), FVector(0, 5.0, 39.6), FVector(104.0, 10.0, 0.3), 0.5);
	}
	FCourBuilder NorthSide(Add(TEXT("Nord"), true));
	North(NorthSide, Fire, Out.Lights);
	FCourBuilder Towers(Add(TEXT("Tours"), true));
	for (const double Sx : {-1.0, 1.0})
	{
		Tower(Towers, FVector(Sx * 42.0, 0, -37.0), 0.85, bNight);
		Tower(Towers, FVector(Sx * 42.0, 0, 40.0), 1.0, bNight);
	}
	FCourBuilder Far(Add(TEXT("Lointain"), false));
	Horizon(Far, bNight);
	SkyAndMist(Far);

	// poussière qui dérive dans la cour, hors de l'axe du regard
	for (int32 k = 0; k < 160; ++k)
	{
		const FVector P((CourHash(k * 1.1) - 0.5) * 60.0, 0.6 + CourHash(k * 2.3) * 8.0, (CourHash(k * 3.7) - 0.5) * 60.0);
		Fire.Sprite(EMat::Poussiere, P, CourHash(k * 5.9), (0.03 + 0.03 * CourHash(k * 7.1)) / 4.0);
	}
	Astrolabe(Out);
	if (L.Door.bPresent)
	{
		FBSCourLight Spill;
		Spill.Kind = EBSCourLight::Door;
		Spill.Location = BSRadomeSpace::ToUnreal(FVector(L.Door.SillX - 1.6, 4.2, L.Door.AlongM));
		Out.Lights.Add(Spill);
	}
}
