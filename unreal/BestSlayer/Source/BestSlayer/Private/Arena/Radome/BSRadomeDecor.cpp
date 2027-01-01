#include "Arena/Radome/BSRadomeDecor.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <set>
#include <utility>
#include <vector>

namespace BSRadomeDecorImpl
{
	constexpr double DecorPi = 3.14159265358979323846;
	constexpr double DecorTau = 2.0 * DecorPi;
	using EMat = EBSRadomeMat;

	double DecorRad(double Deg) { return Deg * DecorPi / 180.0; }
	double DecorDeg(double Rad) { return Rad * 180.0 / DecorPi; }

	double WrapDeg(double A)
	{
		A = std::fmod(A + 180.0, 360.0);
		return (A < 0.0 ? A + 360.0 : A) - 180.0;
	}

	FVector DecorCross(const FVector& A, const FVector& B)
	{
		return FVector(A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X);
	}

	const FVector DecorUp(0, 1, 0);

	/** Repère local dans le monde de Godot (axes unitaires ou étirés, m). */
	struct FRadomeFrame
	{
		FVector X = FVector(1, 0, 0);
		FVector Y = FVector(0, 1, 0);
		FVector Z = FVector(0, 0, 1);
		FVector O = FVector(0, 0, 0);

		FVector At(double Lx, double Ly, double Lz) const { return O + X * Lx + Y * Ly + Z * Lz; }
		FRadomeFrame Moved(double Lx, double Ly, double Lz) const { FRadomeFrame F = *this; F.O = At(Lx, Ly, Lz); return F; }
		FRadomeFrame Turned(double Yaw) const
		{
			FRadomeFrame F = *this;
			F.X = X * std::cos(Yaw) - Z * std::sin(Yaw);
			F.Z = X * std::sin(Yaw) + Z * std::cos(Yaw);
			return F;
		}
		/** Roulis autour de l'axe Z local. */
		FRadomeFrame Rolled(double Roll) const
		{
			FRadomeFrame F = *this;
			F.X = X * std::cos(Roll) + Y * std::sin(Roll);
			F.Y = Y * std::cos(Roll) - X * std::sin(Roll);
			return F;
		}
		/** Tangage autour de l'axe X local. */
		FRadomeFrame Pitched(double Pitch) const
		{
			FRadomeFrame F = *this;
			F.Y = Y * std::cos(Pitch) + Z * std::sin(Pitch);
			F.Z = Z * std::cos(Pitch) - Y * std::sin(Pitch);
			return F;
		}
		static FRadomeFrame Yawed(const FVector& Origin, double Yaw)
		{
			FRadomeFrame F;
			F.X = FVector(std::cos(Yaw), 0, -std::sin(Yaw));
			F.Z = FVector(std::sin(Yaw), 0, std::cos(Yaw));
			F.O = Origin;
			return F;
		}
	};

	/** Écrit des faces dans les sections du décor ; toutes les entrées sont en mètres, repère de Godot. */
	class FRadomeBuilder
	{
	public:
		explicit FRadomeBuilder(FBSRadomeDecor& InDecor) : Decor(InDecor) {}

		void Vertex(FBSRadomeSection& S, const FVector& P, const FVector& N, const FVector& FaceN, const FVector2D& Uv1, double Shade)
		{
			// UV en mètres par projection sur le plan le plus proche de la face (même règle que FBSArenaMeshBuilder)
			const FVector U = BSRadomeSpace::ToUnreal(P);
			const FVector Un = BSRadomeSpace::DirToUnreal(FaceN);
			const double Ax = std::fabs(Un.X), Ay = std::fabs(Un.Y), Az = std::fabs(Un.Z);
			if (Az >= Ax && Az >= Ay)
			{
				S.UV0.Add(FVector2D(U.Y / 100.0, -U.X / 100.0));
				S.Tangents.Add(FVector(0, 1, 0));
			}
			else if (Ax >= Ay)
			{
				const double Sg = Un.X < 0.0 ? -1.0 : 1.0;
				S.UV0.Add(FVector2D(U.Y * Sg / 100.0, -U.Z / 100.0));
				S.Tangents.Add(FVector(0, Sg, 0));
			}
			else
			{
				const double Sg = Un.Y < 0.0 ? -1.0 : 1.0;
				S.UV0.Add(FVector2D(-U.X * Sg / 100.0, -U.Z / 100.0));
				S.Tangents.Add(FVector(-Sg, 0, 0));
			}
			S.Vertices.Add(U);
			S.Normals.Add(BSRadomeSpace::DirToUnreal(N));
			S.UV1.Add(Uv1);
			S.Shade.Add(static_cast<float>(Shade < 0.0 ? 0.0 : (Shade > 1.0 ? 1.0 : Shade)));
		}

		/** Triangle tourné vers Outward, normales par sommet facultatives (lissage). */
		void Tri(EMat Mat, FVector A, FVector B, FVector C, const FVector& Outward, double Shade = 0.5,
			const FVector* Na = nullptr, const FVector* Nb = nullptr, const FVector* Nc = nullptr, bool bBary = false)
		{
			FVector N = DecorCross(B - A, C - A);
			if (N.SizeSquared() < 1.0e-14)
			{
				return;
			}
			N = N.GetSafeNormal();
			if (FVector::DotProduct(N, Outward) < 0.0)
			{
				std::swap(B, C);
				std::swap(Nb, Nc);
				N = -N;
			}
			FBSRadomeSection& S = Decor.Sections[static_cast<int32>(Mat)];
			const int32 First = S.Vertices.Num();
			const FVector2D Zero(0, 0);
			Vertex(S, A, Na ? *Na : N, N, bBary ? FVector2D(1, 0) : Zero, Shade);
			Vertex(S, B, Nb ? *Nb : N, N, bBary ? FVector2D(0, 1) : Zero, Shade);
			Vertex(S, C, Nc ? *Nc : N, N, Zero, Shade);
			// Le passage Godot → Unreal est un miroir : (A, B, C) direct dans Godot est l'ordre des faces visibles d'Unreal
			S.Triangles.Add(First);
			S.Triangles.Add(First + 1);
			S.Triangles.Add(First + 2);
		}

		void Quad(EMat Mat, const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Outward, double Shade = 0.5)
		{
			Tri(Mat, A, B, C, Outward, Shade);
			Tri(Mat, A, C, D, Outward, Shade);
		}

		/** Quad à normales lissées (N0 sur A et D, N1 sur B et C). */
		void SmoothQuad(EMat Mat, const FVector& A, const FVector& B, const FVector& C, const FVector& D,
			const FVector& N0, const FVector& N1, double Shade = 0.5)
		{
			const FVector Out = N0 + N1;
			Tri(Mat, A, B, C, Out, Shade, &N0, &N1, &N1);
			Tri(Mat, A, C, D, Out, Shade, &N0, &N1, &N0);
		}

		/** Boîte pleine : centre local, taille entière, dans le repère F. */
		void Box(EMat Mat, const FRadomeFrame& F, const FVector& C, const FVector& Size, double Shade = 0.5)
		{
			const FVector H = Size * 0.5;
			auto P = [&](double Sx, double Sy, double Sz) { return F.At(C.X + Sx * H.X, C.Y + Sy * H.Y, C.Z + Sz * H.Z); };
			for (const double S : {-1.0, 1.0})
			{
				Quad(Mat, P(S, -1, -1), P(S, 1, -1), P(S, 1, 1), P(S, -1, 1), F.X * S, Shade);
				Quad(Mat, P(-1, S, -1), P(1, S, -1), P(1, S, 1), P(-1, S, 1), F.Y * S, Shade);
				Quad(Mat, P(-1, -1, S), P(1, -1, S), P(1, 1, S), P(-1, 1, S), F.Z * S, Shade);
			}
		}

		/** Boîte à arêtes hautes cassées (chanfrein Bevel) : l'arête accroche la lumière rasante. */
		void BevelBox(EMat Mat, const FRadomeFrame& F, const FVector& C, const FVector& Size, double Bevel, double Shade = 0.5)
		{
			const double Hx = Size.X * 0.5, Hz = Size.Z * 0.5;
			const double Y0 = C.Y - Size.Y * 0.5, Y1 = C.Y + Size.Y * 0.5 - Bevel, Y2 = C.Y + Size.Y * 0.5;
			auto P = [&](double Lx, double Ly, double Lz) { return F.At(C.X + Lx, Ly, C.Z + Lz); };
			for (const double S : {-1.0, 1.0})
			{
				Quad(Mat, P(S * Hx, Y0, -Hz), P(S * Hx, Y1, -Hz), P(S * Hx, Y1, Hz), P(S * Hx, Y0, Hz), F.X * S, Shade);
				Quad(Mat, P(-Hx, Y0, S * Hz), P(Hx, Y0, S * Hz), P(Hx, Y1, S * Hz), P(-Hx, Y1, S * Hz), F.Z * S, Shade);
				Quad(Mat, P(S * Hx, Y1, -Hz), P(S * (Hx - Bevel), Y2, -Hz + Bevel), P(S * (Hx - Bevel), Y2, Hz - Bevel), P(S * Hx, Y1, Hz), F.X * S + F.Y, Shade);
				Quad(Mat, P(-Hx, Y1, S * Hz), P(Hx, Y1, S * Hz), P(Hx - Bevel, Y2, S * (Hz - Bevel)), P(-Hx + Bevel, Y2, S * (Hz - Bevel)), F.Z * S + F.Y, Shade);
			}
			Quad(Mat, P(-Hx + Bevel, Y2, -Hz + Bevel), P(Hx - Bevel, Y2, -Hz + Bevel), P(Hx - Bevel, Y2, Hz - Bevel), P(-Hx + Bevel, Y2, Hz - Bevel), F.Y, Shade);
		}

		/** Poutre carrée de côté W entre deux points. */
		void Beam(EMat Mat, const FVector& A, const FVector& B, double W, double Shade = 0.5)
		{
			const FVector D = B - A;
			const double Length = D.Size();
			if (Length < 0.001)
			{
				return;
			}
			FRadomeFrame F;
			F.Z = D / Length;
			const FVector Ref = std::fabs(F.Z.Y) < 0.95 ? DecorUp : FVector(1, 0, 0);
			F.X = DecorCross(Ref, F.Z).GetSafeNormal();
			F.Y = DecorCross(F.Z, F.X);
			F.O = (A + B) * 0.5;
			Box(Mat, F, FVector(0, 0, 0), FVector(W, W, Length), Shade);
		}

		/** Tube rond lissé entre deux points, sans couvercles. */
		void Tube(EMat Mat, const FVector& A, const FVector& B, double Radius, int32 Sides = 8, double Shade = 0.5)
		{
			const FVector Axis = (B - A).GetSafeNormal();
			const FVector Ref = std::fabs(Axis.Y) < 0.95 ? DecorUp : FVector(1, 0, 0);
			const FVector U = DecorCross(Ref, Axis).GetSafeNormal();
			const FVector V = DecorCross(Axis, U);
			for (int32 k = 0; k < Sides; ++k)
			{
				const double A0 = DecorTau * k / Sides, A1 = DecorTau * (k + 1) / Sides;
				const FVector N0 = U * std::cos(A0) + V * std::sin(A0);
				const FVector N1 = U * std::cos(A1) + V * std::sin(A1);
				SmoothQuad(Mat, A + N0 * Radius, A + N1 * Radius, B + N1 * Radius, B + N0 * Radius, N0, N1, Shade);
			}
		}

		/**
		 * Révolution d'un profil (rayon, hauteur le long de l'axe Y du repère F), lissée autour de l'axe. Le profil monte :
		 * la matière est du côté de l'axe. bInside retourne les faces (creux).
		 */
		void Lathe(EMat Mat, const FRadomeFrame& F, std::initializer_list<std::pair<double, double>> Profile, int32 Sides,
			double Shade = 0.5, bool bInside = false)
		{
			const std::vector<std::pair<double, double>> P(Profile);
			for (size_t i = 0; i + 1 < P.size(); ++i)
			{
				const double Dr = P[i + 1].first - P[i].first, Dy = P[i + 1].second - P[i].second;
				const double Len = std::hypot(Dr, Dy);
				if (Len < 1.0e-6)
				{
					continue;
				}
				const double Sg = bInside ? -1.0 : 1.0;
				const double Nr = Dy / Len * Sg, Ny = -Dr / Len * Sg;
				for (int32 k = 0; k < Sides; ++k)
				{
					const double A0 = DecorTau * k / Sides, A1 = DecorTau * (k + 1) / Sides;
					const FVector D0 = F.X * std::cos(A0) + F.Z * std::sin(A0);
					const FVector D1 = F.X * std::cos(A1) + F.Z * std::sin(A1);
					const FVector N0 = (D0 * Nr + F.Y * Ny).GetSafeNormal();
					const FVector N1 = (D1 * Nr + F.Y * Ny).GetSafeNormal();
					const FVector B0 = F.O + F.Y * P[i].second, B1 = F.O + F.Y * P[i + 1].second;
					SmoothQuad(Mat, B0 + D0 * P[i].first, B0 + D1 * P[i].first, B1 + D1 * P[i + 1].first, B1 + D0 * P[i + 1].first, N0, N1, Shade);
				}
			}
		}

		/** Anneau plat horizontal (disque si R0 = 0), à la hauteur Y. */
		void Annulus(EMat Mat, double R0, double R1, double Y, int32 Sides, double Shade = 0.5)
		{
			for (int32 k = 0; k < Sides; ++k)
			{
				const double A0 = DecorTau * k / Sides, A1 = DecorTau * (k + 1) / Sides;
				const FVector D0(std::cos(A0), 0, std::sin(A0)), D1(std::cos(A1), 0, std::sin(A1));
				const FVector H(0, Y, 0);
				Quad(Mat, D0 * R0 + H, D0 * R1 + H, D1 * R1 + H, D1 * R0 + H, DecorUp, Shade);
			}
		}

		/** Ruban plat (trait de peinture) dans le plan X/Y du repère F, d'épaisseur W, normale +Z. */
		void Ribbon(EMat Mat, const FRadomeFrame& F, const std::vector<FVector2D>& Pts, double W)
		{
			for (size_t i = 0; i + 1 < Pts.size(); ++i)
			{
				const FVector2D D = (Pts[i + 1] - Pts[i]).GetSafeNormal();
				const double Nx = -D.Y * W * 0.5, Ny = D.X * W * 0.5;
				const double Ex = D.X * W * 0.18, Ey = D.Y * W * 0.18;   // recouvrement aux coudes
				Quad(Mat, F.At(Pts[i].X - Ex + Nx, Pts[i].Y - Ey + Ny, 0), F.At(Pts[i].X - Ex - Nx, Pts[i].Y - Ey - Ny, 0),
					F.At(Pts[i + 1].X + Ex - Nx, Pts[i + 1].Y + Ey - Ny, 0), F.At(Pts[i + 1].X + Ex + Nx, Pts[i + 1].Y + Ey + Ny, 0), F.Z);
			}
		}

		/** Pose un module (axes du repère F, étirés) : axes du maillage importé = x, z, y du modèle. */
		void Place(const TCHAR* Module, const FRadomeFrame& F)
		{
			FBSRadomePlacement& P = Decor.Placements.AddDefaulted_GetRef();
			P.Module = Module;
			P.AxisX = BSRadomeSpace::DirToUnreal(F.X);
			P.AxisY = BSRadomeSpace::DirToUnreal(F.Z);
			P.AxisZ = BSRadomeSpace::DirToUnreal(F.Y);
			P.Origin = BSRadomeSpace::ToUnreal(F.O);
		}

		void Light(EBSRadomeLightKind Kind, const FVector& P, const FBSRadomeRgb& Color, float Energy, float RangeM)
		{
			FBSRadomeLight& L = Decor.Lights.AddDefaulted_GetRef();
			L.Kind = Kind;
			L.Location = BSRadomeSpace::ToUnreal(P);
			L.Color = Color;
			L.Energy = Energy;
			L.RangeM = RangeM;
		}

		FBSRadomeDecor& Decor;
	};

	FBSRadomeRgb RadomeRgb(float R, float G, float B)
	{
		FBSRadomeRgb C;
		C.R = R;
		C.G = G;
		C.B = B;
		return C;
	}

	/** Lampe de façade allumée (`_lamp`) : boîtier émissif et lumière sans ombre. */
	void RadomeLamp(FRadomeBuilder& M, const FRadomeFrame& F, double X, double Y, double Z)
	{
		M.Box(EMat::Lamp, F, FVector(X, Y, Z + 0.15), FVector(0.6, 0.12, 0.25));
		M.Box(EMat::DarkSteel, F, FVector(X, Y + 0.1, Z + 0.12), FVector(0.72, 0.08, 0.36));
		M.Light(EBSRadomeLightKind::Lamp, F.At(X, Y - 0.1, Z + 0.6), RadomeRgb(1.f, 0.86f, 0.62f), 0.9f, 6.f);
	}

	// --- Terrain ------------------------------------------------------------------------------------------------------

	void RadomeGround(FRadomeBuilder& M, const FBSRadomeLayout& L)
	{
		const double R = L.PlayRadius;
		// piste : disque de 4 cm posé sur la dalle, bord visible
		const double Edge = R + 0.6;
		M.Annulus(EMat::Track, 0.0, Edge * 0.5, 0.04, 96);   // même nombre de pans : pas de fente entre le disque et l'anneau
		M.Annulus(EMat::Track, Edge * 0.5, Edge, 0.04, 96);
		// caniveau : grille en léger relief (anneau bombé, 2 cm)
		const double D0 = L.DrainInner, D1 = L.DrainInner + L.DrainWidth;
		M.Annulus(EMat::Drain, D0, D1, 0.055, 128);
		M.Lathe(EMat::DarkSteel, FRadomeFrame(), {{D1, 0.04}, {D1 + 0.05, 0.065}, {D1 + 0.1, 0.065}, {D1 + 0.12, 0.04}}, 128);
		M.Lathe(EMat::DarkSteel, FRadomeFrame(), {{D0 - 0.12, 0.04}, {D0 - 0.1, 0.065}, {D0 - 0.05, 0.065}, {D0, 0.04}}, 128, 0.5, true);
		// toundra en anneaux (900 × 900 m dans Godot) et lac du nord-ouest
		const double Rings[] = {Edge - 0.2, 60.0, 140.0, 320.0, 700.0, 1500.0};
		for (int32 i = 0; i + 1 < 6; ++i)
		{
			M.Annulus(EMat::Tundra, Rings[i], Rings[i + 1], -0.01, 64);
		}
		const FRadomeFrame Lake = FRadomeFrame::Yawed(FVector(-180, 0.02, -200), 0.4);
		constexpr int32 Shore = 48;
		for (int32 k = 0; k < Shore; ++k)   // berge irrégulière : pas un rectangle d'eau
		{
			auto Bank = [&Lake](int32 i)
			{
				const double A = DecorTau * i / Shore;
				const double W = 0.86 + 0.09 * std::sin(A * 3.0 + 0.7) + 0.05 * std::sin(A * 7.0 + 2.1);
				return Lake.At(130.0 * W * std::cos(A), 0, 60.0 * W * std::sin(A));
			};
			M.Tri(EMat::Lake, Lake.O, Bank(k), Bank((k + 1) % Shore), DecorUp);
		}
	}

	/** Muret : pans de béton chanfreinés, plinthe, joints, garde-corps à deux lisses (dans l'épaisseur de la collision). */
	void RadomeWall(FRadomeBuilder& M, const FBSRadomeLayout& L)
	{
		const double Mid = L.PlayRadius + L.WallThickness * 0.5;
		const double Length = L.WallSegmentLength();
		const double H = L.WallHeight, T = L.WallThickness;
		for (int32 i = 0; i < L.WallSegments; ++i)
		{
			const double A = 360.0 * i / L.WallSegments;
			const FVector2D D = BSRadomeSpace::Dir(A);
			// +Z local = vers l'extérieur
			const FRadomeFrame F = FRadomeFrame::Yawed(FVector(D.X * Mid, 0, D.Y * Mid), -DecorRad(A) + DecorPi * 0.5);
			const double Tone = 0.4 + 0.35 * BSRadomeSpace::Hash(i * 0.73);
			M.BevelBox(EMat::Concrete, F, FVector(0, H * 0.5, 0), FVector(Length - 0.04, H, T - 0.12), 0.06, Tone);
			M.BevelBox(EMat::Concrete, F, FVector(0, 0.15, 0), FVector(Length, 0.3, T), 0.05, Tone * 0.8);   // plinthe
			M.Box(EMat::Dark, F, FVector(Length * 0.5 - 0.025, H * 0.5 - 0.01, 0), FVector(0.05, H - 0.04, T - 0.16));   // joint
			if (L.RailHeight <= 0.f)
			{
				continue;
			}
			const double Top = H + L.RailHeight;
			M.Tube(EMat::Rail, F.At(-Length * 0.5, Top, 0), F.At(Length * 0.5, Top, 0), 0.03);
			M.Tube(EMat::Rail, F.At(-Length * 0.5, H + L.RailHeight * 0.5, 0), F.At(Length * 0.5, H + L.RailHeight * 0.5, 0), 0.018, 6);
			constexpr int32 Posts = 4;
			for (int32 k = 0; k < Posts; ++k)
			{
				const double X = Length * ((k + 0.5) / Posts - 0.5);
				M.Tube(EMat::Rail, F.At(X, H - 0.01, 0), F.At(X, Top, 0), 0.025, 6);
				M.Box(EMat::DarkSteel, F, FVector(X, H + 0.01, 0), FVector(0.16, 0.02, 0.16));
			}
			// signalétique : bande jaune et noire un pan sur quatre, face intérieure
			if (i % 4 == 2)
			{
				M.Box(EMat::Hazard, F, FVector(0, H * 0.62, -(T - 0.12) * 0.5 - 0.004), FVector(1.6, 0.22, 0.012));
			}
		}
	}

	/** Bloc « jersey » de la planche : pied large, fût étroit, passages de fourche, usure ; dans la boîte de collision. */
	void RadomeJersey(FRadomeBuilder& M, const FBSRadomeBarrier& B, int32 Index)
	{
		const FRadomeFrame F = FRadomeFrame::Yawed(FVector(B.Pos.X, 0, B.Pos.Y), B.RotRad);
		const double Hx = B.Size.X * 0.5, D = B.Size.Z * 0.5, H = B.Size.Y;
		const double Tone = 0.45 + 0.3 * BSRadomeSpace::Hash(Index * 2.7);
		const std::vector<FVector2D> Prof = {FVector2D(-D, 0), FVector2D(-D, 0.12 * H), FVector2D(-D * 0.62, 0.32 * H),
			FVector2D(-D * 0.34, 0.94 * H), FVector2D(-D * 0.26, H), FVector2D(D * 0.26, H), FVector2D(D * 0.34, 0.94 * H),
			FVector2D(D * 0.62, 0.32 * H), FVector2D(D, 0.12 * H), FVector2D(D, 0)};
		const FVector Core = F.At(0, H * 0.35, 0);
		for (size_t i = 0; i + 1 < Prof.size(); ++i)
		{
			const FVector A = F.At(-Hx, Prof[i].Y, Prof[i].X), A2 = F.At(-Hx, Prof[i + 1].Y, Prof[i + 1].X);
			const FVector C = F.At(Hx, Prof[i].Y, Prof[i].X), C2 = F.At(Hx, Prof[i + 1].Y, Prof[i + 1].X);
			// profil presque convexe : l'extérieur est du côté opposé à l'axe du bloc, vu en coupe
			FVector Out = (A + A2 + C + C2) * 0.25 - Core;
			M.Quad(EMat::Concrete, A, C, C2, A2, Out, Tone);
			M.Tri(EMat::Concrete, F.At(-Hx, 0, 0), A, A2, -F.X, Tone);   // depuis le milieu du pied : profil creux
			M.Tri(EMat::Concrete, F.At(Hx, 0, 0), C, C2, F.X, Tone);
		}
		for (const double S : {-1.0, 1.0})
		{
			// passages de fourche au pied, bandes de danger sur les flancs, anneaux de levage
			M.Box(EMat::Dark, F, FVector(S * Hx * 0.45, 0.05 * H, 0), FVector(0.34, 0.1 * H, B.Size.Z + 0.006));
			const double Slope = std::atan2(0.28 * D, 0.62 * H);
			for (const double Side : {-1.0, 1.0})
			{
				FRadomeFrame Face = F.Moved(S * Hx * 0.62, 0.63 * H, Side * (0.48 * D + 0.004)).Pitched(-Side * Slope);
				M.Box(EMat::Hazard, Face, FVector(0, 0, 0), FVector(0.42, 0.34 * H, 0.012));
			}
			M.Tube(EMat::Steel, F.At(S * Hx * 0.55 - 0.07, H - 0.03, 0), F.At(S * Hx * 0.55 + 0.07, H - 0.03, 0), 0.03, 6);
		}
	}

	void RadomeSlabs(FRadomeBuilder& M, const FBSRadomeLayout& L)
	{
		if (!L.bGateSlabs)
		{
			return;
		}
		const double W = L.SlabSize.X, H = std::min(std::max(L.SlabSize.Y, 0.01), 0.09), D = L.SlabSize.Z;
		for (const FVector2D& G : L.GatePoints)
		{
			if (G.Size() < L.SlabMinRadius)
			{
				continue;
			}
			// −Z local vers le centre (`wave_gate_slab.gd`)
			const FRadomeFrame F = FRadomeFrame::Yawed(FVector(G.X, 0, G.Y), std::atan2(G.X, G.Y));
			M.BevelBox(EMat::Slab, F, FVector(0, H * 0.5 + 0.01, 0), FVector(W, H, D), 0.02);
			M.Box(EMat::SlabInlay, F, FVector(0, H + 0.012, 0), FVector(W * 0.72, 0.012, 0.07));
			M.Box(EMat::SlabInlay, F, FVector(0, H + 0.012, -D * 0.38), FVector(W * 0.9, 0.012, 0.04));
			for (const double S : {-1.0, 1.0})
			{
				M.Box(EMat::SlabInlay, F.Moved(S * W * 0.42, 0, 0).Turned(DecorPi * 0.25), FVector(0, H + 0.012, 0), FVector(0.22, 0.012, 0.22));
			}
		}
	}

	// --- Îlots --------------------------------------------------------------------------------------------------------

	/** Fût d'acier : deux bourrelets, rebords, couvercle en creux et bonde. Axe = Y du repère. */
	void RadomeDrum(FRadomeBuilder& M, EMat Mat, const FRadomeFrame& F, double R, double H, double Shade)
	{
		const double Rb = R * 0.94;
		M.Lathe(Mat, F, {{0.0, 0.0}, {R * 0.97, 0.0}, {R, 0.02 * H}, {R, 0.04 * H}, {Rb, 0.06 * H}, {Rb, 0.31 * H}, {R, 0.33 * H},
			{R, 0.36 * H}, {Rb, 0.38 * H}, {Rb, 0.63 * H}, {R, 0.65 * H}, {R, 0.68 * H}, {Rb, 0.7 * H}, {Rb, 0.95 * H},
			{R, 0.965 * H}, {R, H}, {R * 0.95, H}, {R * 0.93, 0.97 * H}, {0.0, 0.97 * H}}, 18, Shade);
		M.Lathe(EMat::DarkSteel, F.Moved(R * 0.6, 0.97 * H, 0), {{0.035, 0.0}, {0.035, 0.018}, {0.0, 0.018}}, 8);
	}

	void RadomeCrate(FRadomeBuilder& M, const FRadomeFrame& F, const FVector& S)
	{
		const double T = 0.07;
		M.Box(EMat::Metal, F, FVector(0, S.Y * 0.5, 0), S - FVector(0.06, 0.04, 0.06));
		const double Hx = S.X * 0.5 - T * 0.5, Hz = S.Z * 0.5 - T * 0.5;
		for (const double Ex : {-1.0, 1.0})
		{
			for (const double Ez : {-1.0, 1.0})
			{
				M.Box(EMat::Steel, F, FVector(Ex * Hx, S.Y * 0.5, Ez * Hz), FVector(T, S.Y, T));
			}
		}
		for (const double Y : {T * 0.5, S.Y - T * 0.5})
		{
			for (const double E : {-1.0, 1.0})
			{
				M.Box(EMat::Steel, F, FVector(0, Y, E * Hz), FVector(S.X - 0.002, T - 0.002, T - 0.002));
				M.Box(EMat::Steel, F, FVector(E * Hx, Y, 0), FVector(T - 0.002, T - 0.002, S.Z - 0.002));
			}
		}
		// croix de renfort sur les deux grandes faces
		const double Dx = S.X - T * 2.0, Dy = S.Y - T * 2.0;
		const double Ang = std::atan2(Dy, Dx), Len = std::hypot(Dx, Dy);
		for (const double E : {-1.0, 1.0})
		{
			for (const double Sg : {-1.0, 1.0})
			{
				M.Box(EMat::Steel, F.Moved(0, S.Y * 0.5, E * (S.Z * 0.5 - 0.02)).Rolled(Ang * Sg), FVector(0, 0, 0), FVector(Len, 0.06, 0.02));
			}
		}
	}

	/** Poutrelle en I le long de l'axe X du repère. */
	void RadomeIBeam(FRadomeBuilder& M, EMat Mat, const FRadomeFrame& F, double Len, double H, double W)
	{
		M.Box(Mat, F, FVector(0, H * 0.5, 0), FVector(Len, H, 0.03));
		M.Box(Mat, F, FVector(0, 0.02, 0), FVector(Len, 0.04, W));
		M.Box(Mat, F, FVector(0, H - 0.02, 0), FVector(Len, 0.04, W));
	}

	/** Éclats et boulons au pied d'un îlot (`fonderie_islands.gd > _debris`) : moins de 7 cm, sans collision. */
	void RadomeDebris(FRadomeBuilder& M, const FBSRadomeIsland& I, int32 Index, int32 Count)
	{
		const FRadomeFrame F = FRadomeFrame::Yawed(FVector(I.Pos.X, 0, I.Pos.Y), I.RotRad);
		constexpr double Floor = 0.04;   // dessus de la piste
		for (int32 k = 0; k < Count; ++k)
		{
			const double A = DecorTau * (k + 0.37 * Index) / Count + 0.6 * std::sin(k * 2.1 + Index);
			const double R = 0.5 * std::hypot(I.Size.X, I.Size.Z) + 0.3 + 0.7 * std::fabs(std::sin(k * 1.7 + Index * 3.1));
			const double X = std::cos(A) * R, Z = std::sin(A) * R;
			if (k % 3 == 2)
			{
				const FVector Along(std::cos(A * 1.7), 0, std::sin(A * 1.7));
				const FVector Mid = F.At(X, Floor + 0.03, Z);
				M.Tube(EMat::DarkSteel, Mid - Along * 0.07, Mid + Along * 0.05, 0.028, 6);
				M.Tube(EMat::DarkSteel, Mid + Along * 0.05, Mid + Along * 0.08, 0.036, 6);
				continue;
			}
			const EMat Mat = k % 2 == 0 ? EMat::Concrete : EMat::DarkSteel;   // pas la rouille : un éclat orangé se lirait comme un effet de feu
			const int32 Sides = 5 + k % 2;
			const double Size = 0.13 + 0.06 * std::fabs(std::sin(k * 3.3));
			auto Rim = [&](int32 v, double Scale, double Y)
			{
				const int32 W = v % Sides;
				const double B = DecorTau * W / Sides + A * 1.3;
				const double Rr = Size * Scale * (0.65 + 0.6 * BSRadomeSpace::Hash(Index * 13.1 + k * 3.7 + W * 1.9));
				return F.At(X + Rr * std::cos(B), Floor + Y, Z + 0.8 * Rr * std::sin(B));
			};
			const FVector Top = F.At(X, Floor + 0.055, Z);
			for (int32 v = 0; v < Sides; ++v)
			{
				const FVector A0 = Rim(v, 1.0, -0.005), A1 = Rim(v + 1, 1.0, -0.005), B0 = Rim(v, 0.6, 0.045), B1 = Rim(v + 1, 0.6, 0.045);
				M.Quad(Mat, A0, A1, B1, B0, (A0 + A1) * 0.5 - Top + F.Y * 0.1, 0.4);
				M.Tri(Mat, B0, B1, Top, F.Y, 0.55);
			}
		}
	}

	/** Bitume brisé : croûtes soulevées et miettes, par foyers loin du centre. Rien ne dépasse de 7 cm, sans collision. */
	void RadomeBrokenTrack(FRadomeBuilder& M, const FBSRadomeLayout& L)
	{
		constexpr double Floor = 0.04;   // dessus de la piste
		constexpr int32 Spots = 30;
		auto H = [](double K) { return BSRadomeSpace::Hash(K); };
		auto Chunk = [&](const FVector2D& P, double Size, double Low, double High, double Lean, int32 Sides, EMat Mat, double Key)
		{
			const double Way = DecorTau * H(Key * 1.3);
			auto Rim = [&](int32 v, double Scale, double Y)
			{
				const int32 W = v % Sides;
				const double B = DecorTau * (W + 0.5 * H(Key + W * 2.3)) / Sides;
				const double Rr = Size * Scale * (0.68 + 0.5 * H(Key * 2.7 + W * 1.9));
				const double X = std::cos(B) * Rr, Z = std::sin(B) * Rr;
				return FVector(P.X + X, Floor + Y + Lean * (X * std::cos(Way) + Z * std::sin(Way)), P.Y + Z);
			};
			FVector Mid(0, 0, 0);
			for (int32 v = 0; v < Sides; ++v) { Mid = Mid + Rim(v, 0.92, High) * (1.0 / Sides); }
			for (int32 v = 0; v < Sides; ++v)
			{
				const FVector A0 = Rim(v, 1.0, Low), A1 = Rim(v + 1, 1.0, Low), B0 = Rim(v, 0.92, High), B1 = Rim(v + 1, 0.92, High);
				M.Quad(Mat, A0, A1, B1, B0, (A0 + A1) * 0.5 - Mid, 0.35);
				M.Tri(Mat, B0, B1, Mid, DecorUp, 0.5);
				M.Tri(Mat, A0, A1, FVector(P.X, Floor + Low, P.Y), DecorUp * -1.0, 0.1);   // volume fermé : aucune arête libre sur la piste
			}
		};
		for (int32 k = 0; k < Spots; ++k)
		{
			const double A = DecorTau * (k + 0.7 * H(k * 3.1)) / Spots, R = 7.5 + (L.PlayRadius - 9.5) * std::sqrt(H(k * 5.3));
			const FVector2D C(std::cos(A) * R, std::sin(A) * R);
			for (int32 i = 0; i < 5; ++i)   // croûtes décollées
			{
				const double B = DecorTau * (i + 0.6 * H(k + i * 7.7)) / 5.0, D = 0.3 + 0.45 * H(k * 1.9 + i);
				Chunk(FVector2D(C.X + std::cos(B) * D, C.Y + std::sin(B) * D), 0.22 + 0.2 * H(k * 2.3 + i), -0.03, 0.028 + 0.014 * H(i * 1.1 + k), 0.07, 6, EMat::Track, k * 11.3 + i);
			}
			for (int32 i = 0; i < 22; ++i)   // miettes
			{
				const double B = DecorTau * H(k * 9.1 + i * 1.7), U = H(k * 6.7 + i * 2.9), D = 0.2 + 2.1 * U * U;
				const double Size = 0.028 + 0.07 * H(k + i * 5.1) * (1.0 - 0.5 * U);
				Chunk(FVector2D(C.X + std::cos(B) * D, C.Y + std::sin(B) * D), Size, -0.004, std::min(Size * 0.7, 0.05), 0.15, 5, i % 5 == 0 ? EMat::Concrete : EMat::Track, k * 23.7 + i * 1.7);
			}
		}
	}

	void RadomeIsland(FRadomeBuilder& M, const FBSRadomeIsland& I, bool bModules)
	{
		const FRadomeFrame F = FRadomeFrame::Yawed(FVector(I.Pos.X, 0, I.Pos.Y), I.RotRad);
		const FVector S = I.Size;
		if (I.Kind == TEXT("futs"))
		{
			// vrais fûts de 200 litres (30 cm de rayon) : quatre au fond, trois en quinconce, un couché devant ; tout tient
			// dans la boîte de collision de l'îlot
			const double R = std::min(S.X / 8.6, S.Z / 6.0);
			const double Pallet = 0.12, H = S.Y - Pallet;
			const double Depth = R * 3.9, Pz = -S.Z * 0.5 + Depth * 0.5;
			for (const double Z : {-0.44, 0.0, 0.44})
			{
				M.Box(EMat::DarkSteel, F, FVector(0, 0.04, Pz + Z * Depth), FVector(S.X, 0.08, 0.1));
			}
			for (int32 k = 0; k < 11; ++k)
			{
				M.Box(EMat::Steel, F, FVector(S.X * ((k + 0.5) / 11.0 - 0.5), 0.1, Pz), FVector(S.X / 11.0 * 0.82, 0.04, Depth));
			}
			for (int32 k = 0; k < 7; ++k)
			{
				const bool bBack = k < 4;
				const double X = (bBack ? k - 1.5 : k - 5.0) * R * 2.08;
				const double Z = -S.Z * 0.5 + R + (bBack ? 0.0 : R * 1.86);
				const EMat Mat = k == 1 || k == 6 ? EMat::Steel : EMat::Barrel;   // fûts verts éteints, deux rouillés
				RadomeDrum(M, Mat, F.Moved(X, Pallet, Z).Turned(k * 1.3), R, H * (k == 5 ? 0.97 : 1.0), 0.25 + 0.1 * k);
			}
			// fût couché devant : axe du fût le long de X
			const FRadomeFrame Lying = F.Moved(S.X * 0.05 + H * 0.5, R, S.Z * 0.5 - R).Rolled(DecorPi * 0.5);
			RadomeDrum(M, EMat::Steel, Lying, R, H, 0.7);
		}
		else if (I.Kind == TEXT("parabole"))
		{
			// parabole tombée de son mât : coupe couchée face contre ciel, nervures, cornet, socle de béton
			FRadomeFrame Dish = F.Moved(S.X * 0.06, 0.02, 0).Pitched(DecorPi * 0.05);
			Dish.X = Dish.X * (S.X * 0.44);
			Dish.Z = Dish.Z * (S.Z * 0.46);
			const double H = S.Y * 0.62;
			M.Lathe(EMat::Dish, Dish, {{0.0, 0.0}, {0.35, 0.06 * H}, {0.6, 0.24 * H}, {0.8, 0.5 * H}, {0.94, 0.82 * H}, {1.0, H}}, 28, 0.6);
			M.Lathe(EMat::Dish, Dish, {{0.0, 0.05}, {0.35, 0.05 + 0.06 * H}, {0.58, 0.05 + 0.24 * H}, {0.78, 0.04 + 0.5 * H}, {0.92, 0.03 + 0.82 * H}, {0.975, H}}, 28, 0.35, true);
			M.Lathe(EMat::Steel, Dish, {{1.0, H}, {1.015, H + 0.012}, {0.99, H + 0.022}, {0.965, H}}, 28);
			for (int32 k = 0; k < 8; ++k)   // nervures du dos
			{
				const double A = DecorTau * (k + 0.5) / 8.0;
				const std::pair<double, double> Back[] = {{0.36, 0.05 * H}, {0.61, 0.22 * H}, {0.81, 0.48 * H}, {0.955, 0.8 * H}, {1.0, 0.98 * H}};
				for (size_t j = 0; j + 1 < std::size(Back); ++j)
				{
					M.Beam(EMat::DarkSteel, Dish.At(Back[j].first * std::cos(A), Back[j].second, Back[j].first * std::sin(A)),
						Dish.At(Back[j + 1].first * std::cos(A), Back[j + 1].second, Back[j + 1].first * std::sin(A)), 0.045);
				}
			}
			const FVector Horn = F.At(S.X * 0.1, S.Y * 0.82, S.Z * 0.04);   // cornet tenu par trois bras
			for (int32 k = 0; k < 3; ++k)
			{
				const double A = DecorTau * k / 3.0 + 0.4;
				M.Tube(EMat::Steel, Dish.At(0.84 * std::cos(A), 0.62 * H, 0.84 * std::sin(A)), Horn, 0.022, 6);
			}
			FRadomeFrame Hf = F;
			Hf.O = Horn;
			M.Lathe(EMat::DarkSteel, Hf.Moved(0, -0.12, 0), {{0.0, 0.0}, {0.09, 0.0}, {0.09, 0.1}, {0.05, 0.16}, {0.05, 0.24}, {0.0, 0.24}}, 12);
			// socle arraché avec son moignon de mât
			M.BevelBox(EMat::Concrete, F.Moved(-S.X * 0.34, 0, -S.Z * 0.28).Turned(0.25), FVector(0, S.Y * 0.2, 0), FVector(S.X * 0.26, S.Y * 0.4, S.Z * 0.34), 0.05, 0.45);
			M.Tube(EMat::Steel, F.At(-S.X * 0.34, S.Y * 0.4, -S.Z * 0.28), F.At(-S.X * 0.27, S.Y * 0.86, -S.Z * 0.24), 0.07, 10);
		}
		else if (bModules && (I.Kind == TEXT("caisses") || I.Kind == TEXT("poutrelles")))
		{
			// modèles de la Fonderie, étirés de leur taille nominale à celle de l'îlot (`place_module`)
			const bool bCrates = I.Kind == TEXT("caisses");
			const FVector Nominal = bCrates ? FVector(2.4, 1.0, 2.4) : FVector(4.0, 0.5, 1.6);
			FRadomeFrame P = F;
			P.X = F.X * (S.X / Nominal.X);
			P.Y = F.Y * (S.Y / Nominal.Y);
			P.Z = F.Z * (S.Z / Nominal.Z);
			M.Place(bCrates ? TEXT("caisses") : TEXT("poutrelles"), P);
		}
		else if (I.Kind == TEXT("poutrelles"))
		{
			const double H = S.Y * 0.5;
			for (int32 k = 0; k < 4; ++k)   // lit du bas dans la longueur, deux poutrelles jetées en travers
			{
				RadomeIBeam(M, EMat::Steel, F.Moved(0.1 * std::sin(k * 2.1), 0, S.Z * ((k + 0.5) / 4.0 - 0.5) * 0.86), S.X * 0.94, H * 0.96, 0.24);
			}
			for (int32 k = 0; k < 2; ++k)
			{
				RadomeIBeam(M, EMat::Steel, F.Moved((k == 0 ? -0.22 : 0.2) * S.X, H, 0).Turned(DecorPi * 0.5 + (k == 0 ? 0.16 : -0.1)), S.Z * 0.94, H * 0.9, 0.22);
			}
		}
		else
		{
			RadomeCrate(M, F.Moved(-S.X * 0.2, 0, -S.Z * 0.2).Turned(0.05), FVector(S.X * 0.55, S.Y, S.Z * 0.55));
			RadomeCrate(M, F.Moved(S.X * 0.28, 0, -S.Z * 0.22).Turned(-0.12), FVector(S.X * 0.4, S.Y * 0.6, S.Z * 0.42));
			RadomeCrate(M, F.Moved(S.X * 0.18, 0, S.Z * 0.28).Turned(0.2), FVector(S.X * 0.38, S.Y * 0.45, S.Z * 0.4));
		}
	}

	// --- Dôme ---------------------------------------------------------------------------------------------------------

	void RadomeTornPanel(FRadomeBuilder& M, const FVector& Pa, const FVector& Pb, const FVector& Pc, const FVector& N)
	{
		std::vector<FVector> P = {Pa, Pb, Pc};
		std::sort(P.begin(), P.end(), [](const FVector& A, const FVector& B) { return A.Y > B.Y; });
		const FVector Axis = (P[1] - P[0]).GetSafeNormal();
		const FVector Pivot = (P[0] + P[1]) * 0.5;
		const FVector Arm = P[2] - Pivot;
		const double Ang = DecorRad(14.0 + 22.0 * BSRadomeSpace::Hash(P[2].X * 3.1 + P[2].Z * 1.3));
		auto Rotate = [&Axis, &Arm](double A)
		{
			return Arm * std::cos(A) + DecorCross(Axis, Arm) * std::sin(A) + Axis * (FVector::DotProduct(Axis, Arm) * (1.0 - std::cos(A)));
		};
		FVector Turned = Rotate(Ang);
		if (FVector::DotProduct(Turned, N) < FVector::DotProduct(Arm, N))
		{
			Turned = Rotate(-Ang);   // toujours vers l'extérieur du dôme
		}
		const FVector Bent = Pivot + Turned;
		const FVector Fold = Pivot + Turned * 0.45 + N * 0.25;   // pli au milieu de la tôle
		const double Shade = BSRadomeSpace::Hash(P[2].X * 0.37 + P[2].Z * 0.71);
		M.Tri(EMat::Panel, P[0], P[1], Fold, N, Shade, nullptr, nullptr, nullptr, true);
		M.Tri(EMat::Panel, P[0], Fold, Bent, N, Shade, nullptr, nullptr, nullptr, true);
		M.Tri(EMat::Panel, P[1], Bent, Fold, N, Shade, nullptr, nullptr, nullptr, true);
	}

	void RadomeDome(FRadomeBuilder& M, const FBSRadomeDecorConfig& C)
	{
		const double R = C.DomeRadius;
		const FVector Center(0, C.DomeCenterY, C.DomeCenterZ);
		const TArray<FVector> Tris = FBSRadomeDecor::Geodesic(C.DomeFrequency);
		const double Cut = -C.DomeCenterY / R + 0.02;   // sous le sol : rien
		std::set<std::pair<long long, long long>> Edges;
		auto Key = [](const FVector& P)
		{
			auto Q = [](double V) { return std::llround(V * 50.0) + 100000; };
			return ((Q(P.X) * 1000003LL) + Q(P.Y)) * 1000003LL + Q(P.Z);
		};
		for (int32 t = 0; t + 2 < Tris.Num(); t += 3)
		{
			const FVector A = Tris[t], B = Tris[t + 1], D = Tris[t + 2];
			const FVector Mid = (A + B + D) / 3.0;
			if (Mid.Y < Cut)
			{
				continue;
			}
			const FVector Pa = Center + A * R, Pb = Center + B * R, Pc = Center + D * R;
			const std::pair<FVector, FVector> Sides[3] = {{Pa, Pb}, {Pb, Pc}, {Pc, Pa}};
			for (const auto& E : Sides)
			{
				const long long K0 = Key(E.first), K1 = Key(E.second);
				if (Edges.insert({std::min(K0, K1), std::max(K0, K1)}).second)
				{
					M.Beam(EMat::Steel, E.first, E.second, C.Strut);   // charpente : visible dans la brèche et entre les tôles
				}
			}
			const FVector N = Mid.GetSafeNormal();
			if (FBSRadomeDecor::IsPanelMissing(C, N))
			{
				const double El = DecorDeg(std::asin(N.Y < -1.0 ? -1.0 : (N.Y > 1.0 ? 1.0 : N.Y)));
				if (FBSRadomeDecor::BreachMargin(C, N) < C.TornMarginDeg && El < C.BreachMaxEl - 12.0
					&& BSRadomeSpace::Hash(Mid.X * 13.1 + Mid.Z * 7.7) < 0.6)
				{
					RadomeTornPanel(M, Pa, Pb, Pc, N);
				}
				continue;
			}
			// tôle épaisse décollée de la charpente : chants biseautés qui accrochent la lumière, léger voilage
			const FVector Cm = (Pa + Pb + Pc) / 3.0;
			const double Reach = std::max((Pa - Cm).Size(), 0.1);
			const double K = 1.0 - C.PanelGap * 3.0 / Reach;
			const double Kt = 1.0 - (C.PanelGap * 3.0 + C.PanelThickness * 1.2) / Reach;
			const FVector Lift = N * (C.PanelThickness + 0.05 * BSRadomeSpace::Hash(Cm.X * 2.1 + Cm.Z * 1.7));
			const double Shade = BSRadomeSpace::Hash(Cm.X * 0.37 + Cm.Y * 1.3 + Cm.Z * 0.71);
			const FVector Pts[3] = {Pa, Pb, Pc};
			FVector Lo[3], Hi[3];
			for (int32 k = 0; k < 3; ++k)
			{
				Lo[k] = Cm + (Pts[k] - Cm) * K;
				Hi[k] = Cm + (Pts[k] - Cm) * Kt + Lift;
			}
			M.Tri(EMat::Panel, Hi[0], Hi[1], Hi[2], N, Shade, nullptr, nullptr, nullptr, true);
			for (int32 k = 0; k < 3; ++k)
			{
				const int32 k1 = (k + 1) % 3;
				M.Quad(EMat::Panel, Lo[k], Lo[k1], Hi[k1], Hi[k], (Pts[k] + Pts[k1]) * 0.5 - Cm + N * 0.2, Shade);
			}
		}
	}

	/** Bâche claire accrochée au bas de la brèche, ondulée, bas déchiré. */
	void RadomeTarp(FRadomeBuilder& M, const FBSRadomeDecorConfig& C)
	{
		const FVector Center(0, C.DomeCenterY, C.DomeCenterZ);
		const double Az = DecorRad(C.BreachAzimuth - 8.0), TopEl = DecorRad(C.BreachMinEl + 7.0), Width = DecorRad(11.0);
		constexpr int32 Cols = 12, Rows = 9;
		FVector P[Rows + 1][Cols + 1];
		for (int32 j = 0; j <= Rows; ++j)
		{
			for (int32 i = 0; i <= Cols; ++i)
			{
				const double Gi = 8.0 * i / Cols, Gj = 6.0 * j / Rows;   // ondulations de Godot (grille 8 × 6), maillage plus fin
				const double A = Az - Width * 0.5 + Width * i / Cols, Drop = static_cast<double>(j) / Rows;
				const double El = TopEl - Drop * DecorRad(16.0);
				const double R = C.DomeRadius + 0.25 + 0.9 * std::sin(Gi * 1.7 + Gj * 0.8) * Drop + Drop * 1.6;
				P[j][i] = Center + FVector(std::cos(A) * std::cos(El), std::sin(El), std::sin(A) * std::cos(El)) * R;
				P[j][i].Y -= Drop * Drop * 1.5 * (0.6 + 0.4 * std::sin(Gi * 0.9));
			}
		}
		auto NormalAt = [&](int32 j, int32 i)
		{
			const FVector U = P[j][std::min(i + 1, Cols)] - P[j][std::max(i - 1, 0)];
			const FVector V = P[std::min(j + 1, Rows)][i] - P[std::max(j - 1, 0)][i];
			const FVector N = DecorCross(U, V).GetSafeNormal();
			return FVector::DotProduct(N, FVector(std::cos(Az), 0, std::sin(Az))) < 0.0 ? -N : N;
		};
		for (int32 j = 0; j < Rows; ++j)
		{
			for (int32 i = 0; i < Cols; ++i)
			{
				if (j == Rows - 1 && (i * 7) % 3 == 0)
				{
					continue;
				}
				const FVector N[4] = {NormalAt(j, i), NormalAt(j, i + 1), NormalAt(j + 1, i + 1), NormalAt(j + 1, i)};
				M.Tri(EMat::Tarp, P[j][i], P[j][i + 1], P[j + 1][i + 1], N[0] + N[1] + N[2], 0.5, &N[0], &N[1], &N[2]);
				M.Tri(EMat::Tarp, P[j][i], P[j + 1][i + 1], P[j + 1][i], N[0] + N[2] + N[3], 0.5, &N[0], &N[2], &N[3]);
			}
		}
	}

	/** Anneau de bâtiments au pied du dôme, tourné vers l'extérieur ; percé au sud par le porche « 12 ». */
	void RadomeSocle(FRadomeBuilder& M, const FBSRadomeDecorConfig& C, bool bModules)
	{
		const FVector Floor(0, 0, C.DomeCenterZ);
		const double RingR = C.BaseRadius(), H = C.BaseHeight;
		constexpr double ModuleW = 6.0, ModuleH = 7.0;
		const int32 Count = std::max(static_cast<int32>(std::lround(DecorTau * RingR / ModuleW)), 8);
		const double Sx = DecorTau * RingR / Count / ModuleW;
		for (int32 i = 0; i < Count; ++i)
		{
			const double A = DecorTau * (i + 0.5) / Count;
			if (std::fabs(WrapDeg(DecorDeg(A) - 90.0)) < 13.0)
			{
				continue;   // place du porche (raccordé par ses ailes)
			}
			FRadomeFrame F = FRadomeFrame::Yawed(Floor + FVector(std::cos(A), 0, std::sin(A)) * RingR, -A + DecorPi * 0.5);
			const bool bDoor = BSRadomeSpace::Hash(i * 1.37) < 0.4;
			if (bModules)
			{
				F.X = F.X * Sx;
				F.Y = F.Y * (H / ModuleH);
				M.Place(bDoor ? TEXT("socle_a") : TEXT("socle_b"), F);
				continue;
			}
			// volumes simples : corps, corniche, garde-corps, porte ou grille, conduite
			const double W = ModuleW * Sx + 0.05, Tone = 0.4 + 0.3 * BSRadomeSpace::Hash(i * 0.73);
			M.Box(EMat::Concrete, F, FVector(0, H * 0.5, -2.4), FVector(W, H, 4.8), Tone);
			M.Box(EMat::Concrete, F, FVector(0, H - 0.2, 0.1), FVector(W, 0.4, 0.6), Tone * 0.85);
			for (const double Y : {0.5, 1.05})
			{
				M.Tube(EMat::Rail, F.At(-W * 0.5, H + Y, 0.2), F.At(W * 0.5, H + Y, 0.2), 0.035, 6);
			}
			for (int32 k = 0; k < 3; ++k)
			{
				M.Tube(EMat::Rail, F.At(W * (k / 3.0 - 0.5), H, 0.2), F.At(W * (k / 3.0 - 0.5), H + 1.05, 0.2), 0.03, 6);
			}
			M.Tube(EMat::Steel, F.At(-W * 0.5, 5.4, 0.25), F.At(W * 0.5, 5.4, 0.25), 0.12, 10);
			if (bDoor)
			{
				M.Box(EMat::Dark, F, FVector(0, 1.4, 0.02), FVector(2.2, 2.8, 0.1));
				M.Box(EMat::Hazard, F, FVector(0, 2.95, 0.04), FVector(2.6, 0.24, 0.12));
			}
			else
			{
				M.Box(EMat::Steel, F, FVector(0, 3.6, 0.02), FVector(2.4, 1.6, 0.12));
				for (int32 k = 0; k < 6; ++k)
				{
					M.Box(EMat::Dark, F, FVector(0, 3.05 + k * 0.22, 0.09), FVector(2.2, 0.1, 0.04));
				}
			}
		}
	}

	/** Porche « 12 » : avancée en béton, grande grille, cadre jaune et noir, numéro peint, lampe. */
	void RadomePorch(FRadomeBuilder& M, const FBSRadomeDecorConfig& C)
	{
		const double Front = C.DomeCenterZ + C.BaseRadius() + 0.4;
		FRadomeFrame F;
		F.O = FVector(0, 0, Front);
		const double H = C.BaseHeight + 0.6;
		constexpr double W = 16.0, D = 3.0, DoorW = 7.0, DoorH = 4.6;
		// façade percée : la porte est en retrait de 60 cm (ombre franche sous le soleil rasant)
		const double SideW = (W - DoorW) * 0.5;
		for (const double S : {-1.0, 1.0})
		{
			M.BevelBox(EMat::Concrete, F, FVector(S * (DoorW + SideW) * 0.5, H * 0.5, -D * 0.5), FVector(SideW, H, D), 0.05, 0.55);
			for (const double X : {DoorW * 0.5 + 1.1, W * 0.5 - 0.45})   // contreforts
			{
				M.BevelBox(EMat::Concrete, F, FVector(S * X, H * 0.44, 0.12), FVector(0.55, H * 0.88, 0.5), 0.08, 0.45);
			}
			M.Box(EMat::Hazard, F, FVector(S * (DoorW * 0.5 + 0.35), DoorH * 0.5, 0.08), FVector(0.6, DoorH, 0.24));
			M.Tube(EMat::Steel, F.At(S * (W * 0.5 + 0.13), 0, -0.4), F.At(S * (W * 0.5 + 0.13), H, -0.4), 0.09, 10);   // descente d'eau, à l'angle
			for (const double Y : {0.6, H * 0.5, H - 0.7})
			{
				M.Box(EMat::DarkSteel, F, FVector(S * (W * 0.5 + 0.1), Y, -0.4), FVector(0.26, 0.08, 0.26));
			}
			// aile basse : ferme l'angle entre le porche et l'anneau du dôme
			M.BevelBox(EMat::Concrete, F, FVector(S * (W * 0.5 + 0.7), C.BaseHeight * 0.5, -2.7), FVector(1.8, C.BaseHeight, 2.2), 0.05, 0.42);
			for (const double Y : {0.5, 1.05})
			{
				M.Tube(EMat::Rail, F.At(S * W * 0.5, C.BaseHeight + Y, -1.75), F.At(S * (W * 0.5 + 1.6), C.BaseHeight + Y, -1.75), 0.03, 6);
			}
		}
		M.Box(EMat::Concrete, F, FVector(0, (H + DoorH) * 0.5, -D * 0.5), FVector(DoorW, H - DoorH, D), 0.55);
		M.BevelBox(EMat::Concrete, F, FVector(0, H + 0.25, -D * 0.5 + 0.3), FVector(W + 0.6, 0.5, D + 0.6), 0.08, 0.35);
		M.Box(EMat::Hazard, F, FVector(0, DoorH + 0.2, 0.08), FVector(DoorW + 1.3, 0.4, 0.24));
		M.Box(EMat::Dark, F, FVector(0, DoorH * 0.5, -0.75), FVector(DoorW, DoorH, 0.1));
		for (int32 i = 0; i < 18; ++i)
		{
			M.Box(EMat::Steel, F, FVector(DoorW * ((i + 0.5) / 18.0 - 0.5), DoorH * 0.5, -0.5), FVector(0.1, DoorH, 0.1));
		}
		for (int32 k = 0; k < 6; ++k)
		{
			M.Box(EMat::Steel, F, FVector(0, DoorH * (k + 0.5) / 6.0, -0.44), FVector(DoorW, 0.08, 0.06));
		}
		M.Box(EMat::Hazard, F, FVector(0, 0.03, 0.4), FVector(DoorW, 0.06, 0.7));
		for (const double Z : {-D + 0.4, 0.45})   // garde-corps du toit
		{
			for (const double Y : {0.55, 1.05})
			{
				M.Tube(EMat::Rail, F.At(-W * 0.5, H + 0.5 + Y, Z), F.At(W * 0.5, H + 0.5 + Y, Z), 0.03, 6);
			}
			for (int32 k = 0; k <= 8; ++k)
			{
				M.Tube(EMat::Rail, F.At(W * (k / 8.0 - 0.5), H + 0.5, Z), F.At(W * (k / 8.0 - 0.5), H + 1.55, Z), 0.028, 6);
			}
		}
		// numéro « 12 » peint au pochoir, 2 m de haut
		const FRadomeFrame Num = F.Moved(DoorW * 0.5 + 2.55, 2.1, 0.02);
		M.Ribbon(EMat::Paint, Num, {FVector2D(-0.62, 0.17), FVector2D(-0.62, 1.95)}, 0.34);
		M.Ribbon(EMat::Paint, Num, {FVector2D(-0.7, 1.82), FVector2D(-1.02, 1.55)}, 0.3);
		std::vector<FVector2D> Two;
		for (int32 k = 0; k <= 10; ++k)
		{
			const double A = DecorRad(170.0 - 205.0 * k / 10.0);
			Two.push_back(FVector2D(0.42 + 0.47 * std::cos(A), 1.44 + 0.47 * std::sin(A)));
		}
		Two.push_back(FVector2D(0.0, 0.24));
		M.Ribbon(EMat::Paint, Num, Two, 0.32);
		M.Ribbon(EMat::Paint, Num, {FVector2D(-0.06, 0.17), FVector2D(0.92, 0.17)}, 0.34);
		RadomeLamp(M, F, 0, DoorH + 0.8, 0);
		RadomeLamp(M, F, -W * 0.5 + 2.4, DoorH + 0.2, 0);
	}

	/** Étages et échafaudage visibles par la brèche, quand le module Blender manque. */
	void RadomeFloors(FRadomeBuilder& M, const FBSRadomeDecorConfig& C)
	{
		const double Az = DecorRad(C.BreachAzimuth);
		constexpr int32 Arc = 10;
		for (const double Y : {9.0, 16.0, 23.0})
		{
			const double Dy = Y - C.DomeCenterY;
			const double R = std::sqrt(std::max(static_cast<double>(C.DomeRadius) * C.DomeRadius - Dy * Dy, 1.0)) - 3.0;
			for (int32 i = 0; i < Arc; ++i)
			{
				auto At = [&](int32 k, double Radius)
				{
					const double A = Az + DecorRad(-45.0 + 90.0 * k / Arc);
					return FVector(std::cos(A) * Radius, Y, C.DomeCenterZ + std::sin(A) * Radius);
				};
				const FVector O0 = At(i, R), O1 = At(i + 1, R), I0 = At(i, R - 3.0), I1 = At(i + 1, R - 3.0);
				const FVector T(0, 0.3, 0);
				M.Quad(EMat::Steel, O0, O1, I1, I0, DecorUp);
				M.Quad(EMat::Steel, O0 - T, O1 - T, I1 - T, I0 - T, -DecorUp);
				M.Quad(EMat::Steel, O0, O1, O1 - T, O0 - T, O0 - I0);
				M.Tube(EMat::Rail, O0 + DecorUp * 1.1, O1 + DecorUp * 1.1, 0.035, 6);
				M.Tube(EMat::Rail, O0, O0 + DecorUp * 1.1, 0.03, 6);
				M.Beam(EMat::Steel, O0, FVector(O0.X, 0, O0.Z), 0.25);
			}
		}
	}

	// --- Périphérie ---------------------------------------------------------------------------------------------------

	bool RadomeNearAnnex(const FBSRadomeDecorConfig& C, double X, double Z)
	{
		for (const FBSRadomeAnnex& A : C.Annexes)
		{
			const FVector2D D = BSRadomeSpace::Dir(A.AngleDeg) * A.Distance;
			if (std::hypot(X - D.X, Z - D.Y) < std::max(A.Size.X, A.Size.Z) * 0.75 + 2.0)
			{
				return true;
			}
		}
		return false;
	}

	void RadomeAnnexes(FRadomeBuilder& M, const FBSRadomeDecorConfig& C, bool bModules)
	{
		const TCHAR* const Names[2] = {TEXT("annexe_gauche"), TEXT("annexe_droite")};
		const FVector Nominal[2] = {FVector(14, 7, 10), FVector(12, 6, 10)};
		for (int32 i = 0; i < C.Annexes.Num(); ++i)
		{
			const FBSRadomeAnnex& A = C.Annexes[i];
			const FVector2D D = BSRadomeSpace::Dir(A.AngleDeg) * A.Distance;
			// façade (+Z) tournée vers le centre de la piste
			const FRadomeFrame F = FRadomeFrame::Yawed(FVector(D.X, 0, D.Y), -DecorRad(A.AngleDeg) - DecorPi * 0.5);
			const FVector S = A.Size;
			if (bModules && i < 2)
			{
				FRadomeFrame P = F;
				P.X = F.X * (S.X / Nominal[i].X);
				P.Y = F.Y * (S.Y / Nominal[i].Y);
				P.Z = F.Z * (S.Z / Nominal[i].Z);
				M.Place(Names[i], P);
				M.Light(EBSRadomeLightKind::Lamp, F.At(0, 3.0, S.Z * 0.5 + 0.6), RadomeRgb(1.f, 0.86f, 0.62f), 0.8f, 6.f);
				continue;
			}
			const double Fz = S.Z * 0.5;
			M.BevelBox(EMat::Concrete, F, FVector(0, S.Y * 0.5, 0), S, 0.05, 0.5);
			M.BevelBox(EMat::Concrete, F, FVector(0, S.Y + 0.3, 0), FVector(S.X + 0.3, 0.6, S.Z + 0.3), 0.06, 0.35);
			M.Box(EMat::Dark, F, FVector(-S.X * 0.2, 1.3, Fz + 0.03), FVector(2.0, 2.6, 0.1));
			M.Box(EMat::Hazard, F, FVector(-S.X * 0.2, 2.75, Fz + 0.05), FVector(2.4, 0.2, 0.1));
			M.Box(EMat::Steel, F, FVector(S.X * 0.22, 1.6, Fz + 0.03), FVector(3.2, 2.0, 0.1));
			for (int32 k = 0; k < 3; ++k)
			{
				M.Box(EMat::Dark, F, FVector(-S.X * 0.4 + k * 1.4, S.Y * 0.7, Fz + 0.02), FVector(0.9, 0.7, 0.08));
				M.BevelBox(EMat::Metal, F, FVector(-S.X * 0.3 + k * S.X * 0.25, S.Y + 1.0, -S.Z * 0.2), FVector(1.8, 0.9, 1.4), 0.06);
			}
			M.Tube(EMat::Steel, F.At(-S.X * 0.5, S.Y * 0.55, Fz + 0.35), F.At(S.X * 0.5, S.Y * 0.55, Fz + 0.35), 0.12, 10);
			const double Lx = S.X * 0.45;   // échelle
			for (const double Side : {-0.3, 0.3})
			{
				M.Tube(EMat::Rail, F.At(Lx + Side, 0, Fz + 0.35), F.At(Lx + Side, S.Y + 1.4, Fz + 0.35), 0.03, 6);
			}
			for (double Y = 0.3; Y < S.Y + 0.6; Y += 0.4)
			{
				M.Tube(EMat::Rail, F.At(Lx - 0.3, Y, Fz + 0.35), F.At(Lx + 0.3, Y, Fz + 0.35), 0.02, 6);
			}
			RadomeLamp(M, F, -S.X * 0.2, 2.9, Fz + 0.1);
			if (i != 0)
			{
				for (int32 k = 0; k < 6; ++k)
				{
					RadomeDrum(M, EMat::Barrel, F.Moved(-S.X * 0.1 + (k % 3) * 0.75, 0, Fz + 1.4 + (k / 3) * 0.75), 0.3, 0.9, 0.4 + 0.08 * k);
				}
				continue;
			}
			// mât d'antennes en treillis sur l'annexe de gauche
			const FRadomeFrame Mast = F.Moved(-S.X * 0.3, S.Y + 0.6, 0);
			const double H = C.MastHeight, W = 0.7;
			const double Cx[4] = {-W, W, W, -W}, Cz[4] = {-W, -W, W, W};
			for (int32 c = 0; c < 4; ++c)
			{
				const int32 n = (c + 1) % 4;
				M.Tube(EMat::Steel, Mast.At(Cx[c], 0, Cz[c]), Mast.At(Cx[c] * 0.35, H, Cz[c] * 0.35), 0.05, 6);
				for (int32 k = 0; k < 6; ++k)
				{
					const double S0 = 1.0 - 0.65 * k / 6.0, S1 = 1.0 - 0.65 * (k + 1) / 6.0;
					M.Beam(EMat::Steel, Mast.At(Cx[c] * S0, H * k / 6.0, Cz[c] * S0), Mast.At(Cx[n] * S1, H * (k + 1) / 6.0, Cz[n] * S1), 0.05);
				}
			}
			M.Tube(EMat::Steel, Mast.At(0, H, 0), Mast.At(0, H + 3.0, 0), 0.04, 6);
		}
	}

	void RadomeGate(FRadomeBuilder& M, const FBSRadomeLayout& L)
	{
		const FVector2D D = BSRadomeSpace::Dir(L.GateAngle);
		const FRadomeFrame F = FRadomeFrame::Yawed(FVector(D.X, 0, D.Y) * (L.PlayRadius + 2.5), -DecorRad(L.GateAngle) + DecorPi * 0.5);
		for (const double S : {-1.0, 1.0})
		{
			const FRadomeFrame P = F.Moved(S * (L.GateWidth * 0.5 + 0.6), 0, 0);
			M.BevelBox(EMat::Concrete, P, FVector(0, L.GateHeight * 0.35, 0), FVector(1.2, L.GateHeight * 0.7, 1.2), 0.08, 0.45);
			M.Box(EMat::Hazard, P, FVector(0, L.GateHeight * 0.7 + 0.4, 0), FVector(0.9, 0.8, 0.9));
		}
	}

	void RadomeFloodlights(FRadomeBuilder& M, const FBSRadomeLayout& L)
	{
		const FBSRadomeDecorConfig& C = L.Decor;
		for (const float Angle : C.FloodAngles)
		{
			// +Z local vers l'extérieur ; mât derrière le muret, tête tournée vers la piste
			const FVector2D D = BSRadomeSpace::Dir(Angle);
			const FRadomeFrame F = FRadomeFrame::Yawed(FVector(D.X, 0, D.Y) * (L.PlayRadius + C.FloodOffset), -DecorRad(Angle) + DecorPi * 0.5);
			const double H = C.FloodHeight;
			M.BevelBox(EMat::Concrete, F, FVector(0, 0.2, 0), FVector(0.7, 0.4, 0.7), 0.06, 0.45);
			M.Lathe(EMat::DarkSteel, F, {{0.11, 0.38}, {0.11, 0.5}, {0.075, 0.55}, {0.06, H}, {0.0, H}}, 12);
			M.Beam(EMat::DarkSteel, F.At(0, H - 0.05, 0), F.At(0, H + 0.02, -0.38), 0.07);
			const FRadomeFrame Head = F.Moved(0, H, -0.45).Pitched(-0.38);
			M.BevelBox(EMat::DarkSteel, Head, FVector(0, 0.05, 0), FVector(1.1, 0.26, 0.44), 0.05);
			for (int32 k = 0; k < 5; ++k)   // ailettes de refroidissement
			{
				M.Box(EMat::DarkSteel, Head, FVector(-0.4 + 0.2 * k, 0.23, 0), FVector(0.03, 0.12, 0.36));
			}
			for (const double S : {-0.27, 0.27})   // deux optiques sous la tête
			{
				M.Box(EMat::Lamp, Head, FVector(S, -0.095, 0), FVector(0.44, 0.04, 0.32));
			}
			M.Light(EBSRadomeLightKind::Accent, F.At(0, H - C.FloodLightDrop, -C.FloodLightInward), L.Look.AccentColor, L.Look.AccentEnergy, L.Look.AccentRange);
		}
	}

	/** Rochers, touffes et neige semés hors de la piste (`_build_nature_modules`), même suite de hachages que Godot. */
	void RadomeNature(FRadomeBuilder& M, const FBSRadomeLayout& L, bool bModules)
	{
		const FBSRadomeDecorConfig& C = L.Decor;
		const double Wall = L.PlayRadius + 1.4, Outer = C.NatureOuter;
		const double DomeKeep = C.BaseRadius() + 1.5;
		struct FGroup { const TCHAR* Prefix; int32 PrefixLen; int32 Count; int32 Variants; };
		const FGroup Groups[3] = {{TEXT("rocher_"), 7, C.Rocks, 8}, {TEXT("touffe_"), 7, C.Tufts, 3}, {TEXT("neige_"), 6, C.Snow, 3}};
		const TArray<FVector> Ico = FBSRadomeDecor::Geodesic(2);
		using BSRadomeSpace::Hash;
		int32 Seed = 0;
		for (int32 g = 0; g < 3; ++g)
		{
			const FGroup& G = Groups[g];
			int32 Placed = 0;
			for (int32 Try = 0; Placed < G.Count && Try < G.Count * 6; ++Try)
			{
				++Seed;
				const double H1 = Hash(Seed * 1.17 + G.PrefixLen), H2 = Hash(Seed * 2.31 + 0.5), H3 = Hash(Seed * 3.77 + 0.25);
				double Dist = Wall + (H3 < 0.5 ? 2.5 * H2 : 2.5 + (Outer - Wall) * H2 * H2);
				double Ang = H3 > 0.75 ? DecorRad(20.0 + 140.0 * H1) : DecorTau * H1;
				double X = std::cos(Ang) * Dist, Z = std::sin(Ang) * Dist;
				if (std::hypot(X, Z - C.DomeCenterZ) < DomeKeep || RadomeNearAnnex(C, X, Z))
				{
					continue;
				}
				const int32 Variant = static_cast<int32>(Hash(Seed * 5.3) * G.Variants) % G.Variants;
				const bool bBoulder = g == 0 && Placed < C.Boulders;
				if (bBoulder)   // gros blocs du premier plan, arc sud du muret
				{
					Ang = DecorRad(55.0 + 70.0 * H1);
					Dist = Wall + 1.0 + 4.0 * H2;
					X = std::cos(Ang) * Dist;
					Z = std::sin(Ang) * Dist;
					if (RadomeNearAnnex(C, X, Z))
					{
						continue;
					}
				}
				const double Hs = Hash(Seed * 7.1);
				double Scale = bBoulder ? 1.6 + 1.4 * Hs : 0.6 + 1.6 * Hs * Hs;
				if (g == 1) { Scale = 0.45 + 0.5 * Hs; }
				if (g == 2) { Scale = 0.3 + 0.45 * Hs; }
				// rien ne traverse le muret : la pièce recule de sa propre largeur (rayon au sol des modules à l'échelle 1)
				const double Reach = (g == 0 ? 2.4 : (g == 1 ? 0.45 : 2.55)) * Scale;
				const double Keep = L.PlayRadius + L.WallThickness + 0.1 + Reach;
				if (std::hypot(X, Z) < Keep)
				{
					X = std::cos(Ang) * Keep;
					Z = std::sin(Ang) * Keep;
					if (std::hypot(X, Z - C.DomeCenterZ) < DomeKeep || RadomeNearAnnex(C, X, Z))
					{
						continue;
					}
				}
				FRadomeFrame F = FRadomeFrame::Yawed(FVector(X, 0, Z), DecorTau * Hash(Seed * 9.7));
				++Placed;
				F.X = F.X * Scale;
				F.Y = F.Y * Scale;
				F.Z = F.Z * Scale;
				if (bModules)
				{
					const FString Module = FString(G.Prefix) + FString::FromInt(Variant + 1);
					M.Place(*Module, F);
				}
				else if (g == 0)   // sans modules : rochers bosselés seulement
				{
					auto Bump = [&](const FVector& V)
					{
						const double B = 0.75 + 0.45 * Hash(V.X * 13.0 + V.Y * 7.0 + V.Z * 3.0 + Seed);
						return F.At(V.X * B * 1.3, std::max(V.Y, -0.3) * B * 0.7, V.Z * B);
					};
					for (int32 t = 0; t + 2 < Ico.Num(); t += 3)
					{
						M.Tri(EMat::Rock, Bump(Ico[t]), Bump(Ico[t + 1]), Bump(Ico[t + 2]), Ico[t] + Ico[t + 1] + Ico[t + 2], Hash(Seed * 0.7));
					}
				}
			}
		}
	}

	/** Chaîne de montagnes enneigées en anneau lointain, quand le module manque : grille polaire, crêtes par sinus. */
	void RadomeMountains(FRadomeBuilder& M, const FBSRadomeDecorConfig& C)
	{
		const int32 Cols = C.MountainPeaks * 4;
		constexpr int32 Rows = 10;
		std::vector<FVector> P(static_cast<size_t>(Cols + 1) * (Rows + 1));
		auto At = [&P, Cols](int32 j, int32 i) -> FVector& { return P[static_cast<size_t>(j) * (Cols + 1) + ((i + Cols) % Cols)]; };
		for (int32 j = 0; j <= Rows; ++j)
		{
			const double V = static_cast<double>(j) / Rows;
			for (int32 i = 0; i < Cols; ++i)
			{
				const double A = DecorTau * i / Cols;
				const double Ridge = 0.55 + 0.25 * std::sin(A * 3.0 + 1.3) + 0.2 * std::sin(A * 7.0 + 0.4) + 0.15 * std::sin(A * 17.0);
				const double Peak = std::pow(BSRadomeSpace::Hash(std::floor(i / 4.0) * 1.7 + 0.3), 2.0);
				const double H = (55.0 + 110.0 * Ridge + 90.0 * Peak) * std::pow(std::max(std::sin(V * DecorPi), 0.0), 0.8)
					* (0.85 + 0.3 * BSRadomeSpace::Hash(i * 0.37 + j * 3.1));
				const double R = C.MountainInner + 380.0 * V + 25.0 * std::sin(A * 5.0 + V * 3.0);
				At(j, i) = FVector(std::cos(A) * R, H - 2.0, std::sin(A) * R);
			}
		}
		for (int32 j = 0; j < Rows; ++j)
		{
			for (int32 i = 0; i < Cols; ++i)
			{
				M.Quad(EMat::Mountain, At(j, i), At(j, i + 1), At(j + 1, i + 1), At(j + 1, i), DecorUp);
			}
		}
	}

	/** Voûte du ciel peint (rayon 6 km, faces vers l'intérieur). */
	void RadomeSky(FRadomeBuilder& M)
	{
		constexpr int32 Cols = 48, Rows = 24;
		constexpr double R = 6000.0;
		auto Dir = [](int32 j, int32 i)
		{
			const double El = -DecorPi * 0.5 + DecorPi * j / Rows, Az = DecorTau * i / Cols;
			return FVector(std::cos(El) * std::cos(Az), std::sin(El), std::cos(El) * std::sin(Az));
		};
		for (int32 j = 0; j < Rows; ++j)
		{
			for (int32 i = 0; i < Cols; ++i)
			{
				const FVector A = Dir(j, i), B = Dir(j, i + 1), D = Dir(j + 1, i + 1), E = Dir(j + 1, i);
				M.Quad(EMat::Sky, A * R, B * R, D * R, E * R, -(A + B + D + E));
			}
		}
	}

	void RadomeDomeLights(FRadomeBuilder& M, const FBSRadomeDecorConfig& C)
	{
		const double Az = DecorRad(C.BreachAzimuth);
		auto P = [&](double A, double R, double Y) { return FVector(std::cos(A) * R, Y, C.DomeCenterZ + std::sin(A) * R); };
		M.Light(EBSRadomeLightKind::Dome, P(Az, C.DomeRadius * 0.55, 12.0), RadomeRgb(1.f, 0.82f, 0.6f), 4.f, 30.f);
		for (int32 k = 0; k < 3; ++k)
		{
			M.Light(EBSRadomeLightKind::Dome, P(Az + DecorRad(-25.0 + 25.0 * k), C.DomeRadius * 0.7, 9.5 + 7.0 * k), RadomeRgb(1.f, 0.8f, 0.55f), 2.5f, 12.f);
		}
	}
}

// --- API ------------------------------------------------------------------------------------------------------------

TArray<FVector> FBSRadomeDecor::Geodesic(int32 Frequency)
{
	const double T = (1.0 + std::sqrt(5.0)) / 2.0;
	const FVector V[12] = {FVector(-1, T, 0), FVector(1, T, 0), FVector(-1, -T, 0), FVector(1, -T, 0), FVector(0, -1, T), FVector(0, 1, T),
		FVector(0, -1, -T), FVector(0, 1, -T), FVector(T, 0, -1), FVector(T, 0, 1), FVector(-T, 0, -1), FVector(-T, 0, 1)};
	const int32 F[20][3] = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
		{3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
	const int32 N = Frequency < 1 ? 1 : Frequency;
	TArray<FVector> Out;
	for (const auto& Face : F)
	{
		const FVector A = V[Face[0]], B = V[Face[1]], C = V[Face[2]];
		auto P = [&](int32 i, int32 j)
		{
			return (A + (B - A) * (static_cast<double>(i) / N) + (C - A) * (static_cast<double>(j) / N)).GetSafeNormal();
		};
		for (int32 i = 0; i < N; ++i)
		{
			for (int32 j = 0; j < N - i; ++j)
			{
				Out.Add(P(i, j));
				Out.Add(P(i + 1, j));
				Out.Add(P(i, j + 1));
				if (j < N - i - 1)
				{
					Out.Add(P(i + 1, j));
					Out.Add(P(i + 1, j + 1));
					Out.Add(P(i, j + 1));
				}
			}
		}
	}
	return Out;
}

double FBSRadomeDecor::BreachMargin(const FBSRadomeDecorConfig& C, const FVector& N)
{
	using namespace BSRadomeDecorImpl;
	if (!C.bBreach)
	{
		return -1.0;
	}
	const double Da = std::fabs(WrapDeg(DecorDeg(std::atan2(N.Z, N.X)) - C.BreachAzimuth));
	const double El = DecorDeg(std::asin(N.Y < -1.0 ? -1.0 : (N.Y > 1.0 ? 1.0 : N.Y)));
	const double Span = std::max(static_cast<double>(C.BreachMaxEl) - C.BreachMinEl, 1.0);
	const double Reach = C.BreachHalfWidth * (1.0 - 0.35 * (El - C.BreachMinEl) / Span)
		* (0.9 + 0.2 * BSRadomeSpace::Hash(N.X * 31.0 + N.Y * 17.0 + N.Z * 7.0));
	const double Margin = std::min(std::min(Reach - Da, El - C.BreachMinEl), C.BreachMaxEl - El);
	return Margin > 0.0 ? Margin : -1.0;
}

bool FBSRadomeDecor::IsPanelMissing(const FBSRadomeDecorConfig& C, const FVector& N)
{
	return BreachMargin(C, N) > 0.0;
}

void FBSRadomeDecor::Build(const FBSRadomeLayout& Layout, const FBSRadomeModules& Modules, FBSRadomeDecor& Out)
{
	using namespace BSRadomeDecorImpl;
	Out = FBSRadomeDecor();
	FRadomeBuilder M(Out);
	RadomeGround(M, Layout);
	RadomeWall(M, Layout);
	for (int32 i = 0; i < Layout.Barriers.Num(); ++i)
	{
		RadomeJersey(M, Layout.Barriers[i], i);
	}
	for (int32 i = 0; i < Layout.Islands.Num(); ++i)
	{
		RadomeIsland(M, Layout.Islands[i], Modules.bIslands);
		RadomeDebris(M, Layout.Islands[i], i, Layout.IslandDebris);
	}
	RadomeBrokenTrack(M, Layout);
	RadomeSlabs(M, Layout);
	RadomeSky(M);
	const FBSRadomeDecorConfig& C = Layout.Decor;
	if (!C.bEnabled)
	{
		return;   // seulement le blocage : piste, muret, obstacles
	}
	RadomeDome(M, C);
	if (C.bBreach)
	{
		if (Modules.bBreach)
		{
			// antenne radar, étages, escaliers : +Z du module vers l'azimut de la brèche
			M.Place(TEXT("breche"), FRadomeFrame::Yawed(FVector(0, 0, C.DomeCenterZ), -DecorRad(C.BreachAzimuth) + DecorPi * 0.5));
		}
		else
		{
			RadomeFloors(M, C);
		}
		RadomeTarp(M, C);
		RadomeDomeLights(M, C);
	}
	RadomeSocle(M, C, Modules.bSocle);
	RadomePorch(M, C);
	RadomeAnnexes(M, C, Modules.bAnnexes);
	RadomeGate(M, Layout);
	RadomeFloodlights(M, Layout);
	RadomeNature(M, Layout, Modules.bNature);
	if (Modules.bMountains)
	{
		FRadomeFrame F;
		F.X = F.X * C.MountainScaleXZ;
		F.Y = F.Y * C.MountainScaleY;
		F.Z = F.Z * C.MountainScaleXZ;
		M.Place(TEXT("montagnes"), F);
	}
	else
	{
		RadomeMountains(M, C);
	}
}

TArray<FBSRadomeCollisionBox> FBSRadomeDecor::Collisions(const FBSRadomeLayout& L)
{
	using namespace BSRadomeDecorImpl;
	TArray<FBSRadomeCollisionBox> Out;
	// Taille Godot (x, hauteur, z) → demi-tailles Unreal (z, x, hauteur) ; lacet Unreal = −lacet Godot
	auto Add = [&Out](const TCHAR* Name, const FVector& Center, const FVector& Size, double YawRad)
	{
		FBSRadomeCollisionBox& B = Out.AddDefaulted_GetRef();
		B.Name = Name;
		B.Center = BSRadomeSpace::ToUnreal(Center);
		B.HalfExtent = FVector(Size.Z, Size.X, Size.Y) * 50.0;
		B.YawDeg = static_cast<float>(WrapDeg(-DecorDeg(YawRad)));
	};
	Add(TEXT("Sol"), FVector(0, -0.5, 0), FVector(200, 1, 200), 0.0);
	const double Mid = L.PlayRadius + L.WallThickness * 0.5;
	for (int32 i = 0; i < L.WallSegments; ++i)
	{
		const double A = 360.0 * i / L.WallSegments;
		const FVector2D D = BSRadomeSpace::Dir(A);
		Add(TEXT("Muret"), FVector(D.X * Mid, L.WallBlockHeight * 0.5, D.Y * Mid),
			FVector(L.WallSegmentLength(), L.WallBlockHeight, L.WallThickness), -DecorRad(A) + DecorPi * 0.5);
	}
	for (const FBSRadomeBarrier& B : L.Barriers)
	{
		Add(TEXT("Bloc"), FVector(B.Pos.X, B.Size.Y * 0.5, B.Pos.Y), B.Size, B.RotRad);
	}
	for (const FBSRadomeIsland& I : L.Islands)
	{
		Add(TEXT("Ilot"), FVector(I.Pos.X, I.Size.Y * 0.5, I.Pos.Y), I.Size, I.RotRad);
	}
	return Out;
}

const TArray<FBSRadomeModulePiece>& FBSRadomeDecor::ModulePieces()
{
	using enum EBSRadomeMat;
	static const TArray<FBSRadomeModulePiece> Pieces = {
		{TEXT("socle_a"), TEXT("socle_acier"), Steel}, {TEXT("socle_a"), TEXT("socle_beton"), Concrete},
		{TEXT("socle_a"), TEXT("socle_garde_corps"), Rail}, {TEXT("socle_a"), TEXT("socle_lampe"), Lamp},
		{TEXT("socle_a"), TEXT("socle_signal"), Hazard}, {TEXT("socle_a"), TEXT("socle_sombre"), Dark},
		{TEXT("socle_b"), TEXT("socle_acier"), Steel}, {TEXT("socle_b"), TEXT("socle_beton"), Concrete},
		{TEXT("socle_b"), TEXT("socle_garde_corps"), Rail}, {TEXT("socle_b"), TEXT("socle_signal"), Hazard},
		{TEXT("socle_b"), TEXT("socle_sombre"), Dark},
		{TEXT("annexe_gauche"), TEXT("annexe_acier"), Steel}, {TEXT("annexe_gauche"), TEXT("annexe_beton"), Concrete},
		{TEXT("annexe_gauche"), TEXT("annexe_garde_corps"), Rail}, {TEXT("annexe_gauche"), TEXT("annexe_lampe"), Lamp},
		{TEXT("annexe_gauche"), TEXT("annexe_parabole"), Dish}, {TEXT("annexe_gauche"), TEXT("annexe_signal"), Hazard},
		{TEXT("annexe_gauche"), TEXT("annexe_sombre"), Dark},
		{TEXT("annexe_droite"), TEXT("annexe_acier"), Steel}, {TEXT("annexe_droite"), TEXT("annexe_beton"), Concrete},
		{TEXT("annexe_droite"), TEXT("annexe_fut"), Barrel}, {TEXT("annexe_droite"), TEXT("annexe_garde_corps"), Rail},
		{TEXT("annexe_droite"), TEXT("annexe_lampe"), Lamp}, {TEXT("annexe_droite"), TEXT("annexe_sombre"), Dark},
		{TEXT("breche"), TEXT("breche_acier"), Steel}, {TEXT("breche"), TEXT("breche_beton"), Concrete},
		{TEXT("breche"), TEXT("breche_garde_corps"), Rail}, {TEXT("breche"), TEXT("breche_parabole"), Dish},
		{TEXT("montagnes"), TEXT("montagnes"), Mountain},
		{TEXT("rocher_1"), TEXT("rocher_1"), Rock}, {TEXT("rocher_2"), TEXT("rocher_2"), Rock}, {TEXT("rocher_3"), TEXT("rocher_3"), Rock},
		{TEXT("rocher_4"), TEXT("rocher_4"), Rock}, {TEXT("rocher_5"), TEXT("rocher_5"), Rock}, {TEXT("rocher_6"), TEXT("rocher_6"), Rock},
		{TEXT("rocher_7"), TEXT("rocher_7"), Rock}, {TEXT("rocher_8"), TEXT("rocher_8"), Rock},
		{TEXT("touffe_1"), TEXT("touffe_1"), Grass}, {TEXT("touffe_2"), TEXT("touffe_2"), Grass}, {TEXT("touffe_3"), TEXT("touffe_3"), Grass},
		{TEXT("neige_1"), TEXT("neige_1"), Snow}, {TEXT("neige_2"), TEXT("neige_2"), Snow}, {TEXT("neige_3"), TEXT("neige_3"), Snow},
		{TEXT("caisses"), TEXT("caisses_acier"), DarkSteel}, {TEXT("caisses"), TEXT("caisses_metal"), Metal}, {TEXT("caisses"), TEXT("caisses_rouille"), Steel},
		{TEXT("poutrelles"), TEXT("poutrelles_acier"), DarkSteel}, {TEXT("poutrelles"), TEXT("poutrelles_metal"), Metal},
		{TEXT("poutrelles"), TEXT("poutrelles_rouille"), Steel}, {TEXT("poutrelles"), TEXT("poutrelles_scorie"), Dark}};
	return Pieces;
}

const TCHAR* FBSRadomeDecor::MaterialName(EBSRadomeMat Mat)
{
	static const TCHAR* const Names[static_cast<int32>(EBSRadomeMat::Count)] = {
		TEXT("Piste"), TEXT("Caniveau"), TEXT("Toundra"), TEXT("Lac"), TEXT("Beton"), TEXT("Panneau"), TEXT("Rouille"), TEXT("Acier"),
		TEXT("Metal"), TEXT("GardeCorps"), TEXT("Sombre"), TEXT("Danger"), TEXT("Lampe"), TEXT("Bache"), TEXT("Fut"), TEXT("Parabole"),
		TEXT("Roche"), TEXT("Neige"), TEXT("Herbe"), TEXT("Montagne"), TEXT("Peinture"), TEXT("Dalle"), TEXT("Bronze"), TEXT("Ciel")};
	return Names[static_cast<int32>(Mat)];
}

bool FBSRadomeDecor::CastsShadow(EBSRadomeMat Mat)
{
	switch (Mat)
	{
	case EBSRadomeMat::Track:
	case EBSRadomeMat::Drain:
	case EBSRadomeMat::Tundra:
	case EBSRadomeMat::Lake:
	case EBSRadomeMat::Snow:
	case EBSRadomeMat::Grass:
	case EBSRadomeMat::Mountain:
	case EBSRadomeMat::Paint:
	case EBSRadomeMat::Slab:
	case EBSRadomeMat::SlabInlay:
	case EBSRadomeMat::Sky:
		return false;
	default:
		return true;
	}
}
