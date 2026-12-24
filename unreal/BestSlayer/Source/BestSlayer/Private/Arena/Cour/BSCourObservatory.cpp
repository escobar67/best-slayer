// L'observatoire des Astres Morts (`src/levels/astres_morts/`) : cour carrée de 48 m, deux arcades en ruine, terrasse nord,
// sphère armillaire et éclat de lune au-dessus du vide. Mêmes places que `observatoire_decor.gd`.

#include "Arena/Cour/BSCourDecor.h"

#include "BSCourPieces.h"

#include <cmath>
#include <vector>

namespace BSCourObservatoryImpl
{
	using namespace BSCourMesh;
	using namespace BSCourPieces;
	using EMat = EBSCourMat;

	void ObsGround(FCourBuilder& M)
	{
		constexpr int32 N = 28;
		constexpr double Half = 28.0, Step = 2.0;
		for (int32 j = 0; j < N; ++j)
		{
			for (int32 i = 0; i < N; ++i)
			{
				const double X = -Half + i * Step, Z = -Half + j * Step;
				if (Z < -26.0)
				{
					continue;   // au nord, le vide
				}
				M.Quad(EMat::Sol, FVector(X, 0, Z), FVector(X + Step, 0, Z), FVector(X + Step, 0, Z + Step), FVector(X, 0, Z + Step), FVector(0, 1, 0));
			}
		}
	}

	/** Socle rond : cadran solaire de pierre, bas, où l'on peut sauter. */
	void ObsPlinth(FCourBuilder& M, const FVector2D& P, double R, double H)
	{
		const FCourFrame F = FCourFrame().Moved(P.X, 0, P.Y);
		M.Lathe(EMat::Milieu, F, {{R, 0.0}, {R, H * 0.22}, {R - 0.06, H * 0.28}, {R - 0.1, H * 0.34}, {R - 0.12, H * 0.72}, {R - 0.02, H * 0.8}, {R, H * 0.86}, {R - 0.01, H * 0.96}, {R - 0.05, H}},
			12, true, 0.45);
		// dessus en pierre sombre, sans rayons : clair et rayonnant, il passait pour une zone de danger
		M.Lathe(EMat::Sombre, F, {{R - 0.05, H}, {R - 0.3, H}, {0.0, H}}, 12, true, 0.5);
		for (int32 k = 0; k < 12; ++k)   // repères d'heure en bronze, courts : vus de haut, de longs rayons passaient pour une zone de danger
		{
			const FCourFrame G = F.Turned(CourTau * k / 12.0);
			const double L = k % 3 == 0 ? 0.5 : 0.22;
			M.Box(EMat::Bronze, G, FVector(R - 0.35 - L * 0.5, H + 0.002, 0), FVector(L, 0.012, k % 3 == 0 ? 0.08 : 0.04));
			M.Stone(EMat::Milieu, G, FVector(R - 0.09, H * 0.53, 0), FVector(0.1, H * 0.36, 0.2), 0.02, 0.55);
		}
	}

	void ObsArcade(FCourBuilder& M, FCourBuilder& Fire, double Side, TArray<FBSCourLight>& Lights)
	{
		// X le long du mur, −Z vers la cour
		const FCourFrame G = FCourFrame().Moved(Side * 25.4, 0, 0).Turned(Side > 0 ? CourPi * 0.5 : -CourPi * 0.5);
		const EMat St = EMat::Maconnerie;
		M.Stone(EMat::Sombre, G, FVector(0, 0.35, 0.3), FVector(48.0, 0.7, 3.4), 0.05, 0.4);
		M.Stone(St, G, FVector(0, 0.77, 0.3), FVector(48.0, 0.16, 3.6), 0.05, 0.5);
		for (int32 i = -3; i <= 3; ++i)
		{
			Column(M, G, FVector(i * 8.0, 0.85, 0.3), 6.75, 1.3, St);
			M.Stone(St, G, FVector(i * 8.0, 9.6, 0.3), FVector(1.35, 4.0, 1.2), 0.06, 0.5);
			if (i % 2 == 0)
			{
				M.Spire(St, G.Moved(i * 8.0, 11.6, 0.3), 0.95, 3.6, 4, 5);
			}
		}
		for (int32 i = -3; i < 3; ++i)
		{
			const double X = i * 8.0 + 4.0;
			const FCourFrame A = G.Moved(X, 7.6, 0.3);
			const bool bBroken = (i + 3 + (Side > 0 ? 1 : 0)) % 3 == 1;
			M.Arch(St, A, 3.3, 3.95, 1.3, 17, 0.0, bBroken ? 5 : 0);
			if (!bBroken)
			{
				M.ArchRoll(St, A, 3.33, 0.0, -0.42, 0.1, 22);
				M.ArchWall(St, A, 3.9, 0.0, 4.0, 4.15, 1.1, 0.48);
				M.Stone(St, G, FVector(X, 11.9, 0.3), FVector(7.96, 0.34, 1.6), 0.06, 0.6);
				for (int32 k = 0; k < 4; ++k)
				{
					if (CourHash(k * 2.7 + i + Side) > 0.3)
					{
						M.Stone(St, G, FVector(X - 3.0 + k * 2.0, 12.45, 0.3), FVector(1.0, 0.75, 1.1), 0.06, 0.5);
					}
				}
			}
			if ((i + 3) % 2 == 0)
			{
				Swag(M, G, FVector(X, 8.2, -0.5), 6.7, 2.3);
			}
			else
			{
				Candelabra(M, Fire, G, FVector(X, 0.85, 0.9), true, Lights);
			}
			// mur bas du fond : ferme la vue entre les colonnes sans boucher le ciel
			M.Stone(EMat::Sombre, G, FVector(X, 2.1, 2.2), FVector(7.98, 2.6 + 0.8 * CourHash(i * 1.9 + Side), 0.7), 0.06, 0.4);
		}
		for (const double X : {-12.0, 12.0})
		{
			Brazier(M, Fire, G, FVector(X, 0.85, -0.9), Lights);
		}
	}

	void ObsTerrace(FCourBuilder& M)
	{
		const FCourFrame T = FCourFrame().Moved(0, 0, -24.8);
		M.Stone(EMat::Sombre, T, FVector(0, 0.1, -0.2), FVector(52.0, 0.5, 2.0), 0.06, 0.4);
		Balustrade(M, T, FVector(-24.0, 0.35, 0), FVector(24.0, 0.35, 0), 1.05, EMat::Maconnerie);
		for (const double S : {-1.0, 1.0})
		{
			Column(M, T, FVector(S * 16.0, 0.35, -0.6), 8.5, 1.3, EMat::Maconnerie);
			Column(M, T, FVector(S * 22.0, 0.35, -0.6), 8.5, 1.3, EMat::Maconnerie);
			const FCourFrame A = T.Moved(S * 19.0, 8.85, -0.6);
			M.Arch(EMat::Maconnerie, A, 2.35, 3.0, 1.5, 15, 0.15, S < 0 ? 0 : 4);
			Swag(M, T, FVector(S * 19.0, 9.0, 0.3), 5.4, 1.8);
			M.Spire(EMat::Maconnerie, T.Moved(S * 16.0, 8.85, -0.6), 0.9, 3.6, 4, 5);
		}
		for (int32 i = 0; i < 9; ++i)   // falaise sous la terrasse
		{
			const double H = 13.0 + ((i * 7) % 5) * 2.5;
			M.Lathe(EMat::Sombre, T.Moved(-28.0 + i * 7.0, -0.2, -2.2 - (i % 2)), {{0.4, -H * 1.5}, {1.5, -H}, {2.4, -H * 0.5}, {2.8, -H * 0.2}, {2.4, -0.3}, {0.0, 0.0}}, 9, false, 0.35, 0.2, i * 0.41);
		}
	}

	/** Corps bas au flanc d'une tour lointaine : deux travées en gradins, créneaux, toits en croupe et tourelle au bout. */
	void ObsWing(FCourBuilder& M, const FCourFrame& Foot, double From, double Width, double Top, double Depth)
	{
		constexpr EMat Far = EMat::Lointain;
		const double Bay = Width * 0.5;
		for (int32 k = 0; k < 2; ++k)
		{
			const FCourFrame F = Foot.Moved(From + Bay * (k + 0.5), 0, 0);
			const double H = Top * (k == 0 ? 1.0 : 0.76), D = Depth * (k == 0 ? 1.0 : 0.86);
			M.Box(Far, F, FVector(0, H * 0.5, 0), FVector(Bay, H, D), 0.4);
			M.Box(Far, F, FVector(0, H - 0.1, 0), FVector(Bay + 0.24, 0.3, D + 0.36), 0.55);
			for (int32 m = 0; m < 4; ++m)
			{
				for (const double Face : {-0.5, 0.5})   // la cour voit l'une ou l'autre face selon l'horizon
				{
					M.Box(Far, F, FVector(((m + 0.5) / 4.0 - 0.5) * Bay, H + 0.32, D * Face), FVector(Bay * 0.13, 0.55, 0.34), 0.5);
				}
			}
			// toit en croupe : le faîte est plus court que l'égout, la silhouette n'a plus d'angle droit
			const double Ew = Bay * 0.47, Ed = D * 0.42, Rw = Bay * 0.16, Rise = H + D * 0.85;
			const FVector A = F.At(-Ew, H, Ed), B = F.At(Ew, H, Ed), C = F.At(Ew, H, -Ed), E = F.At(-Ew, H, -Ed);
			const FVector R0 = F.At(-Rw, Rise, 0), R1 = F.At(Rw, Rise, 0);
			M.Quad(Far, A, B, R1, R0, F.Y * 0.5 + F.Z, 0.35);
			M.Quad(Far, C, E, R0, R1, F.Y * 0.5 - F.Z, 0.35);
			M.Tri(Far, B, C, R1, F.Y * 0.5 + F.X, 0.35);
			M.Tri(Far, E, A, R0, F.Y * 0.5 - F.X, 0.35);
		}
		const FCourFrame T = Foot.Moved(From + Width, 0, 0);
		const double Th = Top * 0.98, W = Depth * 0.34;
		M.Lathe(Far, T, {{W * 1.3, 0.0}, {W, Th * 0.3}, {W * 0.94, Th * 0.88}, {W * 1.25, Th * 0.93}, {W * 1.25, Th}}, 12, false, 0.45);
		M.Spire(Far, T.Moved(0, Th, 0), W * 1.1, W * 4.2, 12, 0, 0.35);
	}

	void ObsHorizon(FCourBuilder& M)
	{
		for (const double Side : {-1.0, 1.0})
		{
			for (int32 i = 0; i < 6; ++i)
			{
				const double H = 8.0 + ((i * 5) % 11);
				const FCourFrame F = FCourFrame().Moved(Side * (23.0 + i * 5.2), -9.0, -57.0 - (i % 3) * 4.0);
				M.Lathe(EMat::Lointain, F, {{2.6, 0.0}, {1.7, 6.0}, {1.85, 6.1}, {1.85, 6.5}, {1.66, 6.6}, {1.6, H * 0.5 + 5.0}, {1.74, H * 0.5 + 5.1}, {1.74, H * 0.5 + 5.4}, {1.56, H * 0.5 + 5.5},
					{1.5, H + 4.0}, {1.95, H + 4.4}, {1.95, H + 5.2}}, 14, false, 0.4);
				Crown(M, F, 1.95, H + 5.2, 0.55, 8);
				M.Spire(EMat::Lointain, F.Moved(0, H + 5.2, 0), 1.55, 6.0, 12, 0, 0.35);
				ObsWing(M, F, 0.2, 4.4, (H + 6.0) * 0.7, 2.6);
				if ((i + (Side > 0 ? 1 : 0)) % 2 == 0)   // une tour sur deux est habitée : une lancette au fond de son embrasure
				{
					const FCourFrame Win = F.Moved(0.2, H + 2.0, 1.5);
					M.Box(EMat::Fenetre, Win, FVector(0, 0, 0.02), FVector(0.15, 0.5, 0.06), CourHash(i + Side));
					M.Box(EMat::Fenetre, Win, FVector(0, 0.29, 0.02), FVector(0.08, 0.1, 0.06), CourHash(i + Side));
					for (const double K : {-1.0, 1.0})
					{
						M.Box(EMat::Lointain, Win, FVector(K * 0.14, 0.02, 0.06), FVector(0.12, 0.74, 0.2), 0.3);
					}
					M.Box(EMat::Lointain, Win, FVector(0, 0.44, 0.06), FVector(0.42, 0.14, 0.26), 0.3);
					M.Box(EMat::Lointain, Win, FVector(0, -0.34, 0.08), FVector(0.46, 0.1, 0.3), 0.3);
				}
			}
		}
		Island(M, FVector(-46, 2, -92), 9.0, 2, true);
		Island(M, FVector(52, 8, -108), 11.0, 4, true);
		Island(M, FVector(8, -10, -130), 10.0, 1, true);
		// au sud, Godot n'a que le ciel : une île habitée hors axe, deux plus loin, et des flèches qui sortent de la brume
		Island(M, FVector(27, 1, 84), 12.0, 5, true);
		Island(M, FVector(-34, 6, 104), 11.0, 3, true);
		Island(M, FVector(-6, -6, 140), 13.0, 7, true);
		for (int32 i = 0; i < 7; ++i)
		{
			const double H = 13.0 + ((i * 5) % 9);
			const FCourFrame F = FCourFrame().Moved(-62.0 + i * 20.0 + 5.0 * CourHash(i * 1.9), -9.0, 66.0 + 14.0 * CourHash(i * 3.7));
			M.Lathe(EMat::Lointain, F, {{2.9, 0.0}, {2.0, 6.0}, {1.8, H}, {2.3, H + 0.5}, {2.3, H + 1.4}}, 14, false, 0.4);
			Crown(M, F, 2.3, H + 1.4, 0.6, 8);
			M.Spire(EMat::Lointain, F.Moved(0, H + 1.4, 0), 1.85, 7.0, 12, 0, 0.35);
			ObsWing(M, F, 0.6, 8.0, H * 0.6, 2.8);
		}
	}

	void ObsArmillary(FBSCourDecor& Out)
	{
		const FVector At(0, 6.5, -37.0);   // plus bas et plus loin que Godot : visible en jeu, hors de la cour
		const FVector Tilt[3] = {FVector(49, -17, 14), FVector(-36, 24, -21), FVector(64, 22, 7)};
		const double Radius[3] = {15.0, 11.7, 8.6};
		for (int32 i = 0; i < 3; ++i)
		{
			FBSCourBlock& B = Out.Blocks.AddDefaulted_GetRef();
			B.Name = i == 0 ? TEXT("Anneau1") : (i == 1 ? TEXT("Anneau2") : TEXT("Anneau3"));
			FCourBuilder M(B);
			// l'anneau de Godot est dans le plan XY de son repère : un quart de tour couche notre plan XZ dessus
			B.bCastShadow = false;   // il tourne : son ombre serait recalculée à chaque image, et elle tombe dans le vide
			OrbitRing(M, FCourFrame(), Radius[i], 0.95, 1.1, 0.5 + i * 1.7, CourTau - 0.42, 3, EMat::PaleMobile, EMat::BronzeMobile);
			PlaceBlock(B, FCourFrame::Euler(At, Tilt[i]).Pitched(CourPi * 0.5), (0.01 + 0.005 * i) * (i % 2 == 0 ? -1.0 : 1.0));
		}
		FBSCourBlock& Heart = Out.Blocks.AddDefaulted_GetRef();
		Heart.Name = TEXT("Astrolabe");
		FCourBuilder M(Heart);
		Crescent(M, FCourFrame::Euler(At, FVector(11, -14, -32)), 3.4, 1.4, EMat::Lune);
		FBSCourLight Glow;
		Glow.Kind = EBSCourLight::Focal;
		Glow.Location = BSRadomeSpace::ToUnreal(At + FVector(0, 0, 3.0));
		Out.Lights.Add(Glow);
	}
}

void FBSCourDecor::BuildObservatory(const FBSCourLayout& L, FBSCourDecor& Out)
{
	using namespace BSCourObservatoryImpl;
	Out.Blocks.Reserve(16);
	auto Add = [&Out](const TCHAR* Name, bool bShadow) -> FBSCourBlock&
	{
		FBSCourBlock& B = Out.Blocks.AddDefaulted_GetRef();
		B.Name = Name;
		B.bCastShadow = bShadow;
		return B;
	};
	FCourBuilder Fire(Add(TEXT("Feux"), false));
	FCourBuilder Relief(Add(TEXT("Relief"), true));
	ObsGround(Relief);
	for (const FVector2D& P : L.ObsPlinths)
	{
		ObsPlinth(Relief, P, L.ObsPlinthRadius, L.ObsPlinthHeight);
	}
	for (const FVector2D& P : L.SlabPoints())
	{
		GateSlab(Relief, P, 0.0, L.SlabSize);
	}
	FCourBuilder East(Add(TEXT("Est"), true));
	ObsArcade(East, Fire, 1.0, Out.Lights);
	FCourBuilder West(Add(TEXT("Ouest"), true));
	ObsArcade(West, Fire, -1.0, Out.Lights);
	FCourBuilder NorthSide(Add(TEXT("Nord"), true));
	ObsTerrace(NorthSide);
	// au sud, muret et balustrade : la caméra recule par-dessus sans mur devant l'objectif
	FCourBuilder South(Add(TEXT("Sud"), false));
	South.Stone(EMat::Sombre, FCourFrame(), FVector(0, 0.1, 25.2), FVector(52.0, 0.5, 2.0), 0.06, 0.4);
	Balustrade(South, FCourFrame(), FVector(-24.0, 0.35, 25.0), FVector(24.0, 0.35, 25.0), 1.05, EMat::Maconnerie);
	FCourBuilder Far(Add(TEXT("Lointain"), false));
	ObsHorizon(Far);
	SkyAndMist(Far);
	for (int32 k = 0; k < 110; ++k)
	{
		const FVector P((CourHash(k * 1.1) - 0.5) * 46.0, 0.6 + CourHash(k * 2.3) * 7.0, (CourHash(k * 3.7) - 0.5) * 46.0);
		Fire.Sprite(EMat::Poussiere, P, CourHash(k * 5.9), (0.03 + 0.03 * CourHash(k * 7.1)) / 4.0);
	}
	ObsArmillary(Out);
}
