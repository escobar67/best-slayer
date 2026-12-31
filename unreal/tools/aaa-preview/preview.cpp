// Aperçu cloud des effets AAA : joue les vraies règles de Vfx/BSAaa* et dessine avec les VRAIES formules des matériaux
// (formulas.h, extrait des scripts Python). Rendu logiciel approché, ce n'est PAS une capture Unreal. Lancé par preview.sh.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "hlsl.h"
#include "BSVfxTestData.h"
#include "Enemies/BSEnemyFx.h"
#include "Enemies/BSEnemySpecialBrains.h"
#include "Enemies/BSLateAttack.h"
#include "Vfx/BSVfxDanger.h"
#include "Vfx/BSAaaAir.h"
#include "Vfx/BSAaaExtra.h"
#include "Vfx/BSDemainFx.h"
#include "Vfx/BSAaaHero.h"
#include "Vfx/BSAaaHit.h"
#include "Vfx/BSAaaLaser.h"
#include "Vfx/BSAaaZone.h"
#include "Vfx/BSVfxRecipes.h"

namespace
{
#ifndef BS_LINES
#define BS_LINES 540
#endif
	const int H = BS_LINES, W = H * 16 / 9; // BS_LINES=1080 : la vraie épaisseur d'un contour
	const float Pi = 3.14159265f;
	struct Px { float R = 0, G = 0, B = 0; };
	Px operator+(Px A, Px B) { return {A.R + B.R, A.G + B.G, A.B + B.B}; }
	Px operator*(Px A, float K) { return {A.R * K, A.G * K, A.B * K}; }
	Px Mix(Px A, Px B, float K) { return A * (1 - K) + B * K; }
	Px Of(Hlsl::float3 C) { return {C.x, C.y, C.z}; }
	Hlsl::float3 F3(const FLinearColor& C) { return Hlsl::float3(C.R, C.G, C.B); }
	Hlsl::float3 F3(const FVector& V) { return Hlsl::float3(V.X, V.Y, V.Z); }
	float Sat(float X) { return X < 0 ? 0 : X > 1 ? 1 : X; }
	float Rnd(float X, float Y) { const float S = std::sin(X * 12.9898f + Y * 78.233f) * 43758.5453f; return S - std::floor(S); }

	std::vector<Px> Img, Copy;
	std::vector<float> Depth, Own;
	std::vector<float> AllyOwn, FoeOwn;
	FBSAaaView View;
	float Focal = 500.f, TimeS = 0.f;
	std::vector<FBSVfxLight> Lights;
	struct FTex { int Size = 0; std::vector<unsigned char> Data; };
	std::vector<FTex> Sheets;

	/** Vraie arène en fond (BS_FOND, écrit par arena/foule/foule.py > backdrop) : la mêlée se juge avec ses 30 ennemis. */
	struct FBack
	{
		int Head[3] = {};
		float Cam[12] = {};                         // œil, sens du regard, pieds du héros, sens du héros
		std::vector<float> Foes;                    // pieds (cm), puis 1 pour un Élite
		std::vector<float> Pixels;                  // rouge, vert, bleu, profondeur, sol libre
		FVector At(int I) const { return FVector(Cam[I], Cam[I + 1], Cam[I + 2]); }
		bool Load(const char* Path)
		{
			FILE* F = std::fopen(Path, "rb");
			if (!F) { return false; }
			bool bOk = std::fread(Head, 4, 3, F) == 3 && Head[0] == W && Head[1] == H && std::fread(Cam, 4, 12, F) == 12;
			if (bOk)
			{
				Foes.resize(Head[2] * 4);
				Pixels.resize(W * H * 5);
				bOk = std::fread(Foes.data(), 4, Foes.size(), F) == Foes.size() && std::fread(Pixels.data(), 4, Pixels.size(), F) == Pixels.size();
			}
			std::fclose(F);
			return bOk;
		}
	};
	FBack Back;
	Px SlabTint{1, 1, 1}; // lumière du lieu : son sol à l'écran, rapporté à la pierre des dalles
	float SlabSun = 1.f; // soleil du lieu sur la pierre levée
	bool bBack = false;

	/** Hauteur du sol du fond, par cases de 50 cm, relue dans sa profondeur ; sans fond : 0. */
	std::map<std::pair<int, int>, std::pair<float, int>> Heights;
	Px FloorTone{};
	float FloorMid = 0.f;
	float FloorAt(const FVector& P)
	{
		const auto It = Heights.find({(int)std::floor(P.X / 50), (int)std::floor(P.Y / 50)});
		return It != Heights.end() ? It->second.first / It->second.second : FloorMid;
	}
	void ReadFloor()
	{
		std::vector<float> All;
		std::vector<Px> Tones;
		const FBSAaaView Eye = FBSAaaView::LookAt(Back.At(0), Back.At(0) + Back.At(3) * 100.0);
		const float Wide = (W * 0.5f) / std::tan(51.f * Pi / 180.f);
		for (int Y = 0; Y < H; ++Y)
		{
			for (int X = 0; X < W; ++X)
			{
				const float* Q = &Back.Pixels[(Y * W + X) * 5];
				if (Q[4] < 0.5f || Q[3] > 4000.f) { continue; }
				const FVector P = Eye.At + (Eye.Fwd + Eye.Right * ((X + 0.5 - W * 0.5) / Wide) - Eye.Up * ((Y + 0.5 - H * 0.5) / Wide)) * Q[3];
				auto& Cell = Heights[{(int)std::floor(P.X / 50), (int)std::floor(P.Y / 50)}];
				Cell.first += (float)P.Z; Cell.second += 1;
				All.push_back((float)P.Z);
				if (Q[3] < 1500.f) { Tones.push_back({Q[0], Q[1], Q[2]}); }
			}
		}
		if (All.empty()) { return; }
		std::nth_element(All.begin(), All.begin() + All.size() / 2, All.end());
		FloorMid = All[All.size() / 2];
		std::nth_element(Tones.begin(), Tones.begin() + Tones.size() / 2, Tones.end(), [](const Px& A, const Px& B) { return A.G < B.G; });
		FloorTone = Tones[Tones.size() / 2];
		std::printf("sol du fond : médiane %.1f cm\n", FloorMid);
	}

	/** Sommet : couleur, puis huit valeurs libres. */
	struct V { FVector P; float A[12] = {}; };
	/** Rend la couleur du pixel ; Px reçoit le fond déjà dessiné. */
	using FShade = std::function<Px(const float*, const FVector&, const FVector&, float, float, Px)>;

	void Tri(const V& A, const V& B, const V& C, bool bWrite, const FShade& Shade, std::vector<float>* Mask = nullptr)
	{
		const V* In[3] = {&A, &B, &C};
		float Z[3], X[3], Y[3];
		for (int I = 0; I < 3; ++I)
		{
			const FVector D = In[I]->P - View.At;
			Z[I] = static_cast<float>(FVector::DotProduct(D, View.Fwd));
			if (Z[I] < 12.f) { return; }
			X[I] = W * 0.5f + Focal * static_cast<float>(FVector::DotProduct(D, View.Right)) / Z[I];
			Y[I] = H * 0.5f - Focal * static_cast<float>(FVector::DotProduct(D, View.Up)) / Z[I];
		}
		const float Area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
		if (std::fabs(Area) < 1e-6f) { return; }
		const int X0 = std::max(0, (int)std::floor(std::min({X[0], X[1], X[2]}))), X1 = std::min(W - 1, (int)std::ceil(std::max({X[0], X[1], X[2]})));
		const int Y0 = std::max(0, (int)std::floor(std::min({Y[0], Y[1], Y[2]}))), Y1 = std::min(H - 1, (int)std::ceil(std::max({Y[0], Y[1], Y[2]})));
		FVector N = FVector::CrossProduct(In[1]->P - In[0]->P, In[2]->P - In[0]->P).GetSafeNormal();
		if (FVector::DotProduct(N, View.At - In[0]->P) < 0) { N = N * -1.0; }
		for (int Yy = Y0; Yy <= Y1; ++Yy)
		{
			for (int Xx = X0; Xx <= X1; ++Xx)
			{
				float Cover = 0, W0 = 0, W1 = 0, W2 = 0;
				for (int S = 0; S < 4; ++S)
				{
					const float Sx = Xx + 0.25f + 0.5f * (S & 1), Sy = Yy + 0.25f + 0.5f * (S >> 1);
					const float B1 = ((Sx - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Sy - Y[0])) / Area;
					const float B2 = ((X[1] - X[0]) * (Sy - Y[0]) - (Sx - X[0]) * (Y[1] - Y[0])) / Area;
					const float B0 = 1 - B1 - B2;
					if (B0 >= 0 && B1 >= 0 && B2 >= 0) { Cover += 0.25f; W0 += B0; W1 += B1; W2 += B2; }
				}
				if (Cover <= 0) { continue; }
				const float K = 0.25f / Cover;
				const float Dz = 1 / (K * (W0 / Z[0] + W1 / Z[1] + W2 / Z[2]));
				const int At = Yy * W + Xx;
				const float P0 = K * W0 / Z[0] * Dz, P1 = K * W1 / Z[1] * Dz, P2 = K * W2 / Z[2] * Dz;
				if (Mask && Cover >= 0.25f) { (*Mask)[At] = std::min((*Mask)[At], Dz); }
				if (Dz > Depth[At]) { continue; }
				float Attr[12];
				for (int I = 0; I < 12; ++I) { Attr[I] = P0 * In[0]->A[I] + P1 * In[1]->A[I] + P2 * In[2]->A[I]; }
				const FVector P = In[0]->P * P0 + In[1]->P * P1 + In[2]->P * P2;
				const Px O = Shade(Attr, P, N, Dz, Depth[At] - Dz, Img[At]);
				Img[At] = Mix(Img[At], O, Cover);
				if (bWrite && Cover > 0.2f) { Depth[At] = Dz; }
			}
		}
	}

	/** Ce que les lampes des effets ajoutent à une surface. */
	Px Lamps(const FVector& P, const FVector& N, Px Base)
	{
		Px O{};
		for (const FBSVfxLight& L : Lights)
		{
			const FVector To = L.At - P;
			const float D = (float)To.Size(), E = L.Now();
			if (E <= 0 || D > L.RangeCm || D < 0.1f) { continue; }
			const float Fall = (1 - D / L.RangeCm) * (1 - D / L.RangeCm) * (0.25f + 0.75f * Sat((float)FVector::DotProduct(N, To / D))) * E * 1.4f;
			O = O + Px{Base.R * L.Color.R * Fall, Base.G * L.Color.G * Fall, Base.B * L.Color.B * Fall};
		}
		return O;
	}
	Px Lit(const FVector& P, const FVector& N, Px Base)
	{
		const FVector Sun = FVector(-0.35, -0.5, 0.8).GetSafeNormal();
		return Base * (0.35f + 0.9f * Sat((float)FVector::DotProduct(N, Sun))) + Lamps(P, N, Base);
	}
	const FShade LitShade = [](const float* A, const FVector& P, const FVector& N, float, float, Px) { return Lit(P, N, Px{A[0], A[1], A[2]}); };

	/** Volume de révolution : corps nus à l'échelle du jeu. Extra : surcouche additive (liseré, aura). */
	void Body(const FVector& Feet, const std::vector<std::pair<float, float>>& Profile, const FLinearColor& Tone, const std::function<Px(const FVector&, float)>& Extra = {},
		std::vector<float>* Mask = nullptr, const FVector& Axis = FVector(0, 0, 1))
	{
		const FVector U = std::fabs(Axis.Z) > 0.9 ? FVector(1, 0, 0) : FVector::CrossProduct(FVector(0, 0, 1), Axis).GetSafeNormal();
		const FVector R = FVector::CrossProduct(Axis, U);
		constexpr int Sides = 28;
		const auto At = [&](int I, int S)
		{
			V O;
			const float An = 2 * Pi * S / Sides;
			const FVector N = U * std::cos(An) + R * std::sin(An);
			const auto [Radius, Height] = Profile[I];
			O.P = Feet + Axis * Height + N * Radius;
			const int J = std::min<int>(I + 1, (int)Profile.size() - 1), Q = std::max(I - 1, 0);
			const FVector Slope = (N * (Profile[J].second - Profile[Q].second) - Axis * (Profile[J].first - Profile[Q].first)).GetSafeNormal();
			O.A[0] = Tone.R; O.A[1] = Tone.G; O.A[2] = Tone.B;
			O.A[4] = (float)Slope.X; O.A[5] = (float)Slope.Y; O.A[6] = (float)Slope.Z;
			return O;
		};
		const FShade Shade = [&](const float* A, const FVector& P, const FVector&, float, float, Px)
		{
			const FVector N = FVector(A[4], A[5], A[6]).GetSafeNormal();
			Px O = Lit(P, N, Px{A[0], A[1], A[2]});
			if (Extra) { O = O + Extra(P, std::fabs((float)FVector::DotProduct(N, (View.At - P).GetSafeNormal()))); }
			return O;
		};
		for (int I = 0; I + 1 < (int)Profile.size(); ++I)
		{
			for (int S = 0; S < Sides; ++S)
			{
				const V A = At(I, S), B = At(I, S + 1), C = At(I + 1, S + 1), D = At(I + 1, S);
				Tri(A, B, C, true, Shade, Mask);
				Tri(A, C, D, true, Shade, Mask);
			}
		}
	}
	using FProfile = std::vector<std::pair<float, float>>;
	const FProfile HeroShape = {{0, 0}, {20, 1}, {15, 40}, {21, 88}, {19, 100}, {27, 135}, {24, 150}, {8, 154}, {12, 162}, {13, 174}, {8, 185}, {0, 186}};
	const FProfile EnemyShape = {{0, 0}, {24, 1}, {20, 45}, {30, 95}, {36, 130}, {26, 152}, {10, 156}, {15, 170}, {13, 186}, {0, 192}};
	const FProfile BigShape = {{0, 0}, {120, 5}, {150, 90}, {170, 200}, {140, 300}, {70, 350}, {90, 400}, {60, 450}, {0, 460}};

	void Box(const FVector& C, float Sx, float Sy, float Z0, float Z1, const FLinearColor& Col)
	{
		V P[8];
		for (int I = 0; I < 8; ++I)
		{
			P[I].P = FVector(C.X + ((I & 1) ? Sx : -Sx), C.Y + ((I & 2) ? Sy : -Sy), C.Z + ((I & 4) ? Z1 : Z0));
			P[I].A[0] = Col.R; P[I].A[1] = Col.G; P[I].A[2] = Col.B;
		}
		const int F[6][4] = {{0, 1, 3, 2}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5}};
		for (const auto& Q : F) { Tri(P[Q[0]], P[Q[1]], P[Q[2]], true, LitShade); Tri(P[Q[0]], P[Q[2]], P[Q[3]], true, LitShade); }
	}

	// --- Bruit des matériaux communs (setup_vfx_materials.py : GLOW, DUST) ---
	float Value(float X, float Y)
	{
		const float Ix = std::floor(X), Iy = std::floor(Y);
		float Fx = X - Ix, Fy = Y - Iy;
		Fx = Fx * Fx * (3 - 2 * Fx); Fy = Fy * Fy * (3 - 2 * Fy);
		const float A = Rnd(Ix, Iy), B = Rnd(Ix + 1, Iy), C = Rnd(Ix, Iy + 1), D = Rnd(Ix + 1, Iy + 1);
		return (A + (B - A) * Fx) * (1 - Fy) + (C + (D - C) * Fx) * Fy;
	}
	float Fbm(float X, float Y) { return 0.65f * Value(X, Y) + 0.35f * Value(X * 2.3f + 5.1f, Y * 2.3f + 1.7f); }
	float Smooth(float A, float B, float X) { const float T = Sat((X - A) / (B - A)); return T * T * (3 - 2 * T); }

	/** Mode : 0 volumes, 1 poussière, 2 lumière, 3 pierre brisée (M_VfxSlab). */
	void DrawMesh(const FBSVfxMesh& M, int Mode)
	{
		const FShade Slab = [](const float* A, const FVector& P, const FVector& N, float, float, Px)
		{
			// Le matériau relit la couleur en 8 bits, en racine carrée
			const auto Code = [&](int I) { return std::floor(std::sqrt(Sat(A[I])) * 255.f + 0.5f) / 255.f; };
			const Hlsl::float3 C(Code(0), Code(1), Code(2));
			const Hlsl::float2 UV(A[4], A[5]);
			const Px L = Lit(P, N, Of(Hlsl::SLAB_BASE(C, A[3], UV))) * SlabSun;
			return Px{L.R * SlabTint.R, L.G * SlabTint.G, L.B * SlabTint.B} + Of(Hlsl::SLAB_GLOW(C, A[3], UV, 5.5f));
		};
		const FShade Glow = [](const float* A, const FVector&, const FVector&, float, float Gap, Px Back)
		{
			float K = 1;
			if (A[5] >= 0)
			{
				const float Cell = std::floor(A[5] / 10), Vv = A[5] - Cell * 10, N = Fbm(A[4] * 1.7f + Cell * 7.3f, Vv * 5.f - TimeS * 3.2f + Cell * 3.1f);
				K = Smooth(0.f, 0.4f, (1 - std::fabs(A[4])) + (N - 0.5f) * 1.1f) * (0.35f + 1.1f * Smooth(0.25f, 0.75f, N));
			}
			return Back + Px{A[0], A[1], A[2]} * (A[3] * 8.f * K * Sat(Gap / 12.f));
		};
		const FShade Dust = [](const float* A, const FVector& P, const FVector&, float, float Gap, Px Back)
		{
			const float Cell = std::floor(A[5] / 10), Pu = A[4] * 2 - 1, Pv = (A[5] - Cell * 10) * 2 - 1;
			const float N = Fbm(Pu * 1.6f + Cell * 5.7f, Pv * 1.6f + Cell * 2.9f + TimeS * 0.25f), R = std::sqrt(Pu * Pu + Pv * Pv);
			const float K = Smooth(0.f, 0.75f, 1 - R + (N - 0.5f) * 0.9f) * (1.f - Smooth(0.8f, 1.f, R)) * (0.55f + 0.7f * N);
			return Mix(Back, Lit(P, FVector(0, 0, 1), Px{A[0], A[1], A[2]}), Sat(A[3] * K * Sat(Gap / 45.f)));
		};
		for (int I = 0; I + 2 < M.Triangles.Num(); I += 3)
		{
			V T[3];
			for (int K = 0; K < 3; ++K)
			{
				const int J = M.Triangles[I + K];
				T[K].P = M.Vertices[J];
				const FLinearColor& C = M.Colors[J];
				T[K].A[0] = C.R; T[K].A[1] = C.G; T[K].A[2] = C.B; T[K].A[3] = C.A;
				T[K].A[4] = (float)M.UVs[J].X; T[K].A[5] = (float)M.UVs[J].Y;
			}
			Tri(T[0], T[1], T[2], Mode == 0 || Mode == 3, Mode == 0 ? LitShade : Mode == 3 ? Slab : Mode == 1 ? Dust : Glow);
		}
	}

	void DrawQuads(const FBSAaaQuads& Q, const FShade& Shade)
	{
		for (int I = 0; I + 2 < Q.Triangles.Num(); I += 3)
		{
			V T[3];
			for (int K = 0; K < 3; ++K)
			{
				const int J = Q.Triangles[I + K];
				T[K].P = Q.Vertices[J];
				const FLinearColor& C = Q.Colors[J];
				const float A[12] = {C.R, C.G, C.B, C.A, (float)Q.UV0[J].X, (float)Q.UV0[J].Y, (float)Q.UV1[J].X, (float)Q.UV1[J].Y,
					(float)Q.UV2[J].X, (float)Q.UV2[J].Y, (float)Q.UV3[J].X, (float)Q.UV3[J].Y};
				std::copy(A, A + 12, T[K].A);
			}
			Tri(T[0], T[1], T[2], false, Shade);
		}
	}

	void Read(const FTex& T, Hlsl::float2 UV, Hlsl::float3& Rgb, float& A)
	{
		const float X = UV.x * T.Size - 0.5f, Y = UV.y * T.Size - 0.5f;
		const int Ix = (int)std::floor(X), Iy = (int)std::floor(Y);
		float O[4] = {};
		for (int K = 0; K < 4; ++K)
		{
			const int Px0 = std::clamp(Ix + (K & 1), 0, T.Size - 1), Py0 = std::clamp(Iy + (K >> 1), 0, T.Size - 1);
			const float Wt = ((K & 1) ? X - Ix : 1 - (X - Ix)) * ((K >> 1) ? Y - Iy : 1 - (Y - Iy));
			for (int C = 0; C < 4; ++C) { O[C] += Wt * T.Data[(Py0 * T.Size + Px0) * 4 + C] / 255.f; }
		}
		Rgb = Hlsl::float3(O[0], O[1], O[2]);
		A = O[3];
	}

	constexpr float SunFloor = 0.75f; // rend le gris de la vraie Cour de jour à l'écran : 85, 85, 87 (unreal/tools/arena/cour/preview_hlsl.py)
	struct FScene
	{
		FBSVfxSim Sim;
		FBSAaaFlip Flip;
		FBSAaaAir Air;
		FBSAaaLaser Laser;
		std::vector<FBSAaaZoneMark> Zones;
		std::function<void(FBSVfxMesh&, FBSVfxMesh&)> Extra; // lumière, volumes
		std::function<void()> Actors;
		bool bHero = true, bLens = false, bBeam = false, bTeams = false;
		bool bPale = false;  // sol bleuté clair, le pire cas pour une zone bleue
		bool bSoot = true;   // les pièges de l'arène n'ont pas de décalque
		float Day = 0.f; // arène au soleil : zones au profil du jour
		float FogK = 1.f; // contour sous la Brume
		FBSGroundCrowd Crowd;
		FBSCombatScars Scars;
		FLinearColor HeroColor;
	};

	const FBSVfxConfig* Fx = nullptr;
	/** Pierre du lieu (vfx.json > broken_ground) ; BS_LIEU : fonderie, cour_nuit, cour_jour ou radome. */
	FBSGroundStone StoneOf(const FScene& S)
	{
		const char* Place = std::getenv("BS_LIEU");
		return Fx->GroundStone(Place ? Place : S.Day > 0.f ? "cour_jour" : "fonderie");
	}

	/** Une image de plus pour les zones, sans la dessiner : leur ordre de chute se lit à la vitesse de leur jauge. */
	void Follow(FScene& S)
	{
		FBSVfxMesh Lost, Rock;
		S.Crowd.Open(bBack ? Back.At(6) : FVector::ZeroVector);
		BSBrokenGround::UseCrowd(&S.Crowd);
		for (const FBSAaaZoneMark& Z : S.Zones) { BSAaaZone::Break(Z, TimeS, nullptr, View.At, 4.f, Lost); }
		if (S.Extra) { S.Extra(Lost, Rock); }
		BSBrokenGround::UseCrowd(nullptr);
	}

	void Render(FScene& S, const char* Path)
	{
		if (const char* Place = std::getenv("BS_LIEU"); Place && std::string(Place) == "cour_jour") { S.Day = 1.f; }
		Img.assign(W * H, Px{});
		Depth.assign(W * H, 1.0e6f);
		Own.assign(W * H, 1.0e9f);
		AllyOwn.assign(W * H, 1.0e9f);
		FoeOwn.assign(W * H, 1.0e9f);
		Lights.clear();
		TArray<FBSVfxLight> Held;
		S.Sim.ZoneLights(Held);
		S.Laser.Lights(Held);
		for (const FBSVfxLight& L : S.Sim.GetLights()) { Lights.push_back(L); }
		for (FBSVfxLight L : Held) { L.Age = 0.0001f; L.Rise = 0.f; Lights.push_back(L); }
		// Sol : dalles de 2 m, puis les décalques avec la formule du matériau
		for (int Y = 0; Y < H; ++Y)
		{
			for (int X = 0; X < W; ++X)
			{
				const FVector Ray = View.Fwd + View.Right * ((X + 0.5 - W * 0.5) / Focal) - View.Up * ((Y + 0.5 - H * 0.5) / Focal);
				Px& O = Img[Y * W + X];
				const float* Real = bBack ? &Back.Pixels[(Y * W + X) * 5] : nullptr;
				const float Far = Real ? Real[3] : Ray.Z < -0.001 ? (float)(-View.At.Z / Ray.Z) : 1.0e6f;
				const FVector P = View.At + Ray * Far;
				const Px Fog{0.012f, 0.014f, 0.020f};
				if (Real && (Real[4] < 0.5f || Far > 6000.f))
				{
					// Décor et corps déjà éclairés par leur arène : les lampes des effets s'y ajoutent
					O = Px{Real[0], Real[1], Real[2]};
					Depth[Y * W + X] = Far;
					if (Far < 6000.f) { O = O + Lamps(P, View.Fwd * -1.0, O); }
					continue;
				}
				if (Far > 6000.f) { O = Fog; continue; }
				Depth[Y * W + X] = Far;
				const float Tx = (float)P.X / 200.f, Ty = (float)P.Y / 200.f;
				const float Joint = std::min({Tx - std::floor(Tx), Ty - std::floor(Ty), 1 - Tx + std::floor(Tx), 1 - Ty + std::floor(Ty)});
				const float Tone = (0.05f + 0.022f * Rnd(std::floor(Tx), std::floor(Ty)) + 0.02f * (Fbm((float)P.X * 0.03f, (float)P.Y * 0.03f) - 0.5f)) * (Joint < 0.012f ? 0.45f : 1.f);
				Px Base{Tone, Tone * 0.97f, Tone * 0.95f};
				if (Real) { Base = Px{Real[0], Real[1], Real[2]}; }
				if (S.Day > 0.f) { Base = S.bPale ? Px{Tone * 1.9f, Tone * 2.5f, Tone * 3.5f} : Px{Tone * SunFloor, Tone * SunFloor, Tone * SunFloor * 1.03f}; }
				Px Em{};
				// Entailles de combat : sous les zones, comme leur ordre de tri dans Unreal
				for (const FBSScar& K : S.Scars.Get())
				{
					const FBSScarConfig& C = S.Scars.Config;
					const FVector D = P - K.Start;
					const double Along = FVector::DotProduct(D, K.Along);
					if (Along < 0 || Along > K.LengthCm || (D - K.Along * Along).Size() > K.CutCm + 25.0) { continue; }
					const FLinearColor Q = StoneOf(S).Stone;
					const Hlsl::float3 Pp = F3(P - View.At), From = F3(K.Start - View.At), Axis = F3(K.Along), Upw = F3(K.Up);
					const float Op = Hlsl::SCAR_COVER(Pp, From, Axis, Upw, K.LengthCm * .01f, K.CutCm * .01f, K.Reach(), K.Seed, K.Char, K.Now());
					Px Tint = Of(Hlsl::SCAR_COLOR(Pp, From, Axis, Upw, K.LengthCm * .01f, K.CutCm * .01f, K.Reach(), K.Seed, K.Char, F3(Q * C.Fresh), F3(Q * C.Deep)));
					if (Real) { Tint = Px{Tint.R * SlabTint.R, Tint.G * SlabTint.G, Tint.B * SlabTint.B} * SlabSun; }
					Base = Mix(Base, Tint, Op);
				}
				for (const FBSAaaZoneMark& Z : S.bSoot ? S.Zones : std::vector<FBSAaaZoneMark>())
				{
					const FVector D = P - Z.Center, Side(-Z.Dir.Y, Z.Dir.X, 0);
					const float Pad = BSAaaZone::PadCm;
					const float U = (float)FVector::DotProduct(D, Z.Dir) / (Z.HalfAlong + Pad) * 0.5f + 0.5f, Vv = (float)FVector::DotProduct(D, Side) / (Z.HalfAcross + Pad) * 0.5f + 0.5f;
					if (U < 0 || U > 1 || Vv < 0 || Vv > 1) { continue; }
					const Hlsl::float2 UV(U, Vv);
					const Hlsl::float3 Size(Z.HalfAlong * 0.01f, Z.HalfAcross * 0.01f, Z.InnerCm * 0.01f), Where = F3(P);
					const float Seed = (Z.Seed % 1000) / 1000.f, Pulse = Z.Release > 0 || Z.bPersistent ? 0.f : BSAaaZone::Pulse(Z.Progress, TimeS), Pattern = (float)BSAaaZone::PatternOf(Z.Color);
					const float Op = Hlsl::ZONE_COVER(Where, UV, Size, TimeS, Z.Progress, Seed, (float)Z.Shape, Pad * 0.01f, Pattern, Z.Release, Pulse, Z.Flash, 1.f, S.Day, F3(Z.Color));
					const Px Light = Of(Hlsl::ZONE_LIGHT(Where, UV, Size, TimeS, Z.Progress, Seed, (float)Z.Shape, Pad * 0.01f, Pattern, Z.Release, Pulse, Z.Flash, 1.f, S.Day, F3(Z.Color), 6.f));
					Base = Mix(Base, Of(Hlsl::ZONE_PAINT(F3(Z.Color), S.Day)), Op);
					Em = Em * (1 - Op) + Light * Op;
				}
				if (Real) { O = Base + Lamps(P, FVector(0, 0, 1), Base) + Em; continue; }
				O = Mix(Lit(P, FVector(0, 0, 1), Base) * (1.f + 0.8f * S.Day) + Em, Fog, Smooth(1800.f, 6000.f, Far));
			}
		}
		if (S.bHero) { Body(FVector(0, 0, 0), HeroShape, FLinearColor(0.10f, 0.11f, 0.13f), {}, &Own); }
		if (S.Actors) { S.Actors(); }
		FBSVfxMesh Glow, Dust, Solid, Slabs;
		Glow.Stone = &Slabs;
		BSBrokenGround::UseStone(StoneOf(S));
		BSBrokenGround::UseCalm(std::getenv("BS_CALME") != nullptr);
		// La foule a déjà vécu quelques images : son partage est réglé. Celle du plan suit les zones pas à pas (Follow)
		FBSGroundCrowd Crowd = S.Crowd;
		BSBrokenGround::UseCrowd(&Crowd);
		for (int I = 0; I < 40; ++I)
		{
			Crowd.Open(bBack ? Back.At(6) : FVector::ZeroVector);
			FBSVfxMesh Lost;
			if (I < 39) { for (const FBSAaaZoneMark& Z : S.Zones) { BSAaaZone::Break(Z, TimeS, nullptr, View.At, 4.f, Lost); } }
		}
		S.Sim.Build(View.At, Glow, Dust, Solid);
		SlabSun = S.Day > 0.f ? 1.8f : 1.f;
		if (bBack)
		{
			const FLinearColor Q = StoneOf(S).Stone;
			SlabSun = 1.f;
			SlabTint = Px{FloorTone.R / (Q.R * 0.98f), FloorTone.G / (Q.G * 0.98f), FloorTone.B / (Q.B * 0.98f)};
		}
		for (const FBSAaaZoneMark& Z : S.Zones) { BSAaaZone::Break(Z, TimeS, FloorAt, View.At, 4.f, Glow); }
		S.Laser.Build(View, 4.f, Glow);
		if (S.Extra) { S.Extra(Glow, Solid); }
		BSBrokenGround::UseCrowd(nullptr);
		if (std::getenv("BS_COMPTE")) { std::printf("  dalles : %d sommets\n", Slabs.Vertices.Num()); }
		DrawMesh(Solid, 0);
		DrawMesh(Slabs, 3);
		// Onde d'air : elle relit l'image derrière elle
		FBSAaaQuads Air;
		S.Air.Build(View, Air);
		Copy = Img;
		DrawQuads(Air, [](const float* A, const FVector& P, const FVector&, float, float Gap, Px)
		{
			const FVector D = P - View.At;
			const float Z = (float)FVector::DotProduct(D, View.Fwd), Soft = Sat(Gap / 30.f);
			const int X = std::clamp((int)(W * 0.5f + Focal * (float)FVector::DotProduct(D, View.Right) / Z + A[6] * Soft * W), 0, W - 1);
			const int Y = std::clamp((int)(H * 0.5f - Focal * (float)FVector::DotProduct(D, View.Up) / Z + A[7] * Soft * H), 0, H - 1);
			return Mix(Copy[Y * W + X], Px{A[0], A[1], A[2]} * 0.6f, Sat(A[3] * Soft));
		});
		DrawMesh(Dust, 1);
		TArray<FBSAaaQuads> Flips;
		const FVector Feet(0, 0, 0);
		S.Flip.FoeBlows = S.Sim.GetFoeBlows();
		S.Flip.Build(View, S.bHero ? &Feet : nullptr, Flips);
		for (int Pass = 0; Pass < 2; ++Pass)
		{
			for (int I = 0; I < Flips.Num(); ++I)
			{
				const bool bAdd = S.Flip.Config.Sheets[I].bAdd;
				if (bAdd != (Pass == 1)) { continue; }
				const FTex& T = Sheets[I];
				const FBSAaaFlipConfig& C = S.Flip.Config;
				DrawQuads(Flips[I], [&T, &C, bAdd](const float* A, const FVector& P, const FVector&, float, float Gap, Px Back)
				{
					const Hlsl::float2 UV(A[4], A[5]), Look(A[8], A[9]), Fade(A[10], A[11]);
					Hlsl::float3 S0, S1;
					float A0, A1;
					Read(T, Hlsl::FLIP_CELL(UV, A[6], 0.f), S0, A0);
					Read(T, Hlsl::FLIP_CELL(UV, A[6], 1.f), S1, A1);
					const Hlsl::float3 Tint(A[0], A[1], A[2]);
					if (bAdd) { return Back + Of(Hlsl::FLIP_ADD(S0, A0, S1, A1, UV, A[6], Look, Fade, Tint, A[3], C.Gain, Sat(Gap / 25.f))); }
					const float Soft = Sat(Gap / 60.f), Op = Hlsl::FLIP_MIX_ALPHA(S0, A0, S1, A1, UV, A[6], Look, Fade, Tint, A[3], C.MixGlow, Soft);
					const Px Col = Of(Hlsl::FLIP_MIX_COLOR(S0, A0, S1, A1, UV, A[6], Look, Fade, Tint, A[3], C.MixGlow, Soft));
					return Mix(Back, Lit(P, FVector(0, 0, 1), Col) + Of(Hlsl::FLIP_MIX_GLOW(S0, A0, S1, A1, UV, A[6], Look, Fade, Tint, A[3], C.MixGlow, Soft, A[7], F3(C.Underglow))), Op);
				});
			}
		}
		if (const FBSAaaLaserPose& Pose = S.Laser.GetPose(); Pose.bShown && Pose.bFiring)
		{
			const FVector X = Pose.Dir, Y = FVector::CrossProduct(FVector(0, 0, 1), X).GetSafeNormal(), Z = FVector::CrossProduct(X, Y);
			for (const FBSAaaBeamLayer& L : S.Laser.Config.Layers)
			{
				const float Radius = S.Laser.LayerRadius(L), Force = S.Laser.LayerIntensity(L), Len = Pose.LengthCm * 0.01f;
				if (Radius <= 0.5f) { continue; }
				const auto At = [&](int R, int Side)
				{
					V O;
					const float T = R / 56.f, Around = Side / 40.f;
					const FVector N = Y * std::cos(2 * Pi * Around) + Z * std::sin(2 * Pi * Around);
					const Hlsl::float2 UV(Around, T * T);
					const Hlsl::float3 Push = Hlsl::BEAM_SWELL(UV, TimeS, Len, F3(N), Radius, L.Wobble);
					O.P = Pose.Mouth + X * (Pose.LengthCm * T * T) + N * Radius + FVector(Push.x, Push.y, Push.z);
					const float A[9] = {0, 0, 0, 0, Around, T * T, (float)N.X, (float)N.Y, (float)N.Z};
					std::copy(A, A + 9, O.A);
					return O;
				};
				const FShade Shade = [&](const float* A, const FVector& P, const FVector&, float Dz, float, Px Back)
				{
					const float Facing = std::fabs((float)FVector::DotProduct(FVector(A[6], A[7], A[8]).GetSafeNormal(), (View.At - P).GetSafeNormal()));
					return Back + Of(Hlsl::BEAM_LOOK(Hlsl::float2(A[4], A[5]), TimeS, Len, F3(L.Tint), Facing, Dz, L.EdgePower, L.Streaks, L.Rings, L.Erosion, L.WispStretch, L.WispSpeed, Force, 1.f));
				};
				for (int R = 0; R < 56; ++R)
				{
					for (int Side = 0; Side < 40; ++Side)
					{
						const V A = At(R, Side), B = At(R, Side + 1), C = At(R + 1, Side + 1), D = At(R + 1, Side);
						// Une seule face : Unreal ne dessine pas l'intérieur du tube
						if (FVector::DotProduct(Y * std::cos(2 * Pi * (Side + .5) / 40) + Z * std::sin(2 * Pi * (Side + .5) / 40), View.At - A.P) <= 0) { continue; }
						Tri(A, B, C, false, Shade);
						Tri(A, C, D, false, Shade);
					}
				}
			}
		}
		DrawMesh(Glow, 2);
		if (S.bLens)
		{
			Copy = Img;
			const auto Id = [](int X, int Y) { return X >= 0 && Y >= 0 && X < W && Y < H && Own[Y * W + X] < 1.0e8f ? 201.f : 0.f; };
			for (int Y = 0; Y < H; ++Y)
			{
				for (int X = 0; X < W; ++X)
				{
					const int I = Y * W + X;
					const Px& C = Copy[I];
					Img[I] = Of(Hlsl::LENS_LOOK(Hlsl::float3(C.R, C.G, C.B), Depth[I], Own[I], Id(X, Y), Id(X + 1, Y), Id(X - 1, Y), Id(X, Y + 1), Id(X, Y - 1),
						Id(X + 2, Y), Id(X - 2, Y), Id(X, Y + 2), Id(X, Y - 2), F3(S.HeroColor), 201.f, .35f, .04f, .45f, 3.f, 12.f, 1.f));
				}
			}
		}
		if (S.bTeams)
		{
			// Débordement : allié en acier fin, adversaire en ambre épais, coupé par ce qui passe devant
			Copy = Img;
			const auto Seen = [](int X, int Y) {
				if (X < 0 || Y < 0 || X >= W || Y >= H) { return 0.f; }
				const int J = Y * W + X;
				const bool bFoe = FoeOwn[J] < AllyOwn[J];
				return Hlsl::TEAM_SEEN(std::min(AllyOwn[J], FoeOwn[J]) < 1.0e8f ? (bFoe ? 203.f : 202.f) : 0.f, std::min(AllyOwn[J], FoeOwn[J]), Depth[J], 12.f);
			};
			// Le pas du matériau (setup_aaa_materials.py > team_outline), lu au pixel voisin
			const int Fine = (int)std::floor(.5f + std::max(1.5f * H / 1080.f, 1.f)), Bold = (int)std::floor(.5f + std::max(3.2f * H / 1080.f, 2.f));
			for (int Y = 0; Y < H; ++Y)
			{
				for (int X = 0; X < W; ++X)
				{
					const Px& C = Copy[Y * W + X];
					Img[Y * W + X] = Of(Hlsl::TEAM_LOOK(Hlsl::float3(C.R, C.G, C.B), Seen(X, Y), Seen(X + Fine, Y), Seen(X - Fine, Y), Seen(X, Y + Fine), Seen(X, Y - Fine),
						Seen(X + Bold, Y), Seen(X - Bold, Y), Seen(X, Y + Bold), Seen(X, Y - Bold), Hlsl::float3(.503f, .631f, .791f), Hlsl::float3(.913f, .292f, .413f), 202.f, 203.f, .6f * S.FogK, .9f * S.FogK, 1.f));
				}
			}
		}
		if (FILE* F = std::fopen(Path, "wb")) { std::fwrite(Img.data(), sizeof(Px), Img.size(), F); std::fclose(F); }
	}
}

int main(int Argc, char** Argv)
{
	using FJson = FBSFlatJson;
	const std::string Out = Argv[1], Only = Argc > 2 ? Argv[2] : "", Textures = Argv[5];
	FJson Aaa, Feedback, Bosses, Enemies;
	FBSVfxSources Src;
	FBSVfxConfig C;
	TArray<FString> E;
	FBSAaaFlipConfig FlipCfg;
	FBSAaaHitConfig HitCfg;
	FBSAaaLaserConfig BeamCfg;
	FBSAaaAir AirCfg;
	if (!BSVfxTestData::Load(TEXT("vfx_aaa.json"), Aaa) || !BSVfxTestData::Load(TEXT("feedback.json"), Feedback) || !BSVfxTestData::Load(TEXT("bosses.json"), Bosses)
		|| !BSVfxTestData::Load(TEXT("enemies.json"), Enemies) || !BSVfxTestData::LoadAll(Src) || !C.Load(Src, E) || !FlipCfg.Load(Feedback, Aaa, E)
		|| !HitCfg.Load(Feedback, Enemies, E) || !BeamCfg.Load(Bosses, E) || !AirCfg.Load(Aaa, E))
	{
		std::printf("données illisibles\n");
		return 1;
	}
	for (const FBSAaaSheet& Sheet : FlipCfg.Sheets)
	{
		FTex T;
		if (FILE* F = std::fopen((Textures + "/" + std::string(*Sheet.Name) + ".rgba").c_str(), "rb"))
		{
			std::fseek(F, 0, SEEK_END);
			const long N = std::ftell(F);
			std::rewind(F);
			T.Size = (int)std::lround(std::sqrt(N / 4.0));
			T.Data.resize(N);
			if (std::fread(T.Data.data(), 1, N, F) != (size_t)N) { return 1; }
			std::fclose(F);
		}
		else { std::printf("planche %s absente\n", *Sheet.Name); return 1; }
		Sheets.push_back(T);
	}
	if (const char* Path = std::getenv("BS_FOND"))
	{
		bBack = Back.Load(Path);
		if (!bBack) { std::printf("fond %s illisible, ou pas en %d x %d\n", Path, W, H); return 1; }
		ReadFloor();
	}
	const FLinearColor Green(0.2f, 1.f, 0.05f), Red(0.9f, 0.1f, 0.05f), Violet(0.42f, 0.13f, 1.f), Teal(0.05f, 0.9f, 0.7f), Steel(0.10f, 0.10f, 0.11f), Flesh(0.13f, 0.09f, 0.07f), Toadskin(0.07f, 0.10f, 0.05f);
	const FVector Fw(1, 0, 0), Up(0, 0, 1), O(0, 0, 0);
	const float Dt = 1.f / 60.f;
	struct FShot
	{
		std::string Name;
		std::vector<float> Times;
		std::function<void(FScene&, float)> Each;
		FVector Eye = FVector(-560, 60, 330), Aim = FVector(250, 0, 90);
		float HalfFov = 40.f; // 51 : la caméra du jeu
	};
	const FVector HighEye(-760, 120, 620), HighAim(400, 0, 0);
	const FVector HitEye(-330, 300, 260), HitAim(215, 10, 105); // de trois quarts : le héros ne cache pas le coup
	const auto Zone = [](int Shape, const FVector& At, float Along, float Across, float Inner, const FLinearColor& Color, float Progress, float Release, int Seed)
	{
		FBSAaaZoneMark Z;
		Z.Shape = Shape; Z.Center = At; Z.HalfAlong = Along; Z.HalfAcross = Across; Z.InnerCm = Inner; Z.Color = Color; Z.Progress = Progress; Z.Release = Release; Z.Seed = Seed;
		return Z;
	};
	const auto Slab = [&](const FVector& At, FVector& P, FVector& N) { P = FVector(At.X, At.Y, bBack ? FloorAt(At) : 0.f); N = FVector(0, 0, 1); return true; };
	/** Trois coups à 0,1, 0,5 et 0,95 s, lame tenue devant le héros. */
	FBSAaaAura Aura;
	FBSBladeHeat Blade;
	const auto BladeShot = [&](FScene& S, float T, float Calm)
	{
		S.HeroColor = Teal;
		if (T <= Dt * 1.01f) { Aura.Load(Aaa, Feedback, TEXT("fantassin"), E); Blade = FBSBladeHeat(); Blade.Look = C.BladeHeat; }
		const float Beats[] = {.1f, .5f, .95f};
		for (int I = 0; I < 3; ++I) { if (std::fabs(T - Beats[I]) < Dt * .5f) { Blade.Strike(I, I == 2); } }
		Aura.Step(Dt);
		Blade.Tick(Dt, 0.f, Calm);
		const FVector Guard(20, 34, 105), Axis = FVector(.5, .35, .8).GetSafeNormal();
		if (Blade.TakeEmber()) { BSAaaRecipes::BladeEmbers(S.Sim, C, Guard + Axis * 95.0); }
		S.Actors = [&, T, Guard, Axis] {
			const float Go = T * Aura.GlintSpeed;
			const FBSBladeFill Fill = Blade.Fill(Aura.GlintFromCm + (Aura.GlintToCm - Aura.GlintFromCm) * (Go - std::floor(Go)), Aura);
			const FLinearColor Warm = Blade.Warm(Aura.Color);
			const float Grow = Aura.WidthCm * Blade.WidthMult();
			const auto Look = [&, Fill, Warm, Guard, Axis, T](const FVector& P, float Facing) {
				return Of(Hlsl::AURA_LOOK(F3(P - View.At), F3(Guard - View.At), F3(Axis), F3(Warm), F3(Blade.Core(Aura.Core)), T, Facing, Aura.Speed, Aura.Density, Aura.Energy, Fill.Force, Fill.WidthCm,
					Aura.Now() * Blade.AuraMult(), 16.f, 120.f, std::max(Aura.MaskFromCm, 0.f), std::max(Aura.MaskToCm, 1.f), Fill.AtCm)); };
			Body(Guard, {{0, 0}, {3.5f + Grow, 1}, {4.5f + Grow, 60}, {3 + Grow, 105}, {0, 120}}, FLinearColor(.25f, .27f, .3f), Look, nullptr, Axis); };
	};
	/** Trois derniers coups de combo en 2 s, une percée, puis une annonce posée par-dessus. */
	const auto ScarShot = [&](FScene& S, float T, const FVector& Hero, const FVector& Way)
	{
		const float Cuts[] = {.1f, 1.f, 1.9f};
		for (float At : Cuts) { if (std::fabs(T - At) < Dt * .5f) { S.Scars.Cut(TEXT("fantassin_finisher"), Hero + Way * 70.0, Way, 320.f, 12, Slab); } }
		if (std::fabs(T - 2.6f) < Dt * .5f) { S.Scars.Cut(TEXT("fantassin_thrust"), Hero + Way * 70.0, BSVfxMath::Yaw(Way, -40.f), 420.f, 12, Slab); }
		if (T > 6.4f) { S.Zones.clear(); S.Zones.push_back(Zone(0, Hero + Way * 320.0, 240, 240, 0, Red, std::min((T - 6.4f) / 1.f, 1.f), 0, 37)); }
	};
	// Mêlée dans la vraie arène : l'œil du fond, et ce qu'un ultime doit laisser voir
	const auto Watch = [&](FScene& S)
	{
		View = FBSAaaView::LookAt(Back.At(0), Back.At(0) + Back.At(3) * 100.0);
		S.bHero = false;
		S.Sim.Sight.Eye = View.At;
		S.Sim.Sight.Points.Reset();
		for (int I = 0; I + 3 < (int)Back.Foes.size(); I += 4) { S.Sim.Sight.Points.Add(FVector(Back.Foes[I], Back.Foes[I + 1], Back.Foes[I + 2] + 100)); }
	};
	// Une zone vit 0,9 s puis se consume, comme en jeu
	const auto Life = [&](FScene& S, float T, int Shape, const FVector& At, float Along, float Across, float Inner, const FLinearColor& Color, int Seed)
	{
		S.Zones.clear();
		if (T < .9f) { S.Zones.push_back(Zone(Shape, At, Along, Across, Inner, Color, T / .9f, 0, Seed)); }
		else if (T < .9f + BSAaaZone::ReleaseS) { S.Zones.push_back(Zone(Shape, At, Along, Across, Inner, Color, 1.f, (T - .9f) / BSAaaZone::ReleaseS + .001f, Seed)); }
	};
	// Pièges de l'arène (Data/arena_mue.json) : couleur, places et tailles du jeu ; K : 0 repos, jusqu'à 1 annonce, puis 1 + secondes depuis le coup
	const char* ChalkHex = std::getenv("BS_CRAIE");
	const FLinearColor Chalk = BSVfxMath::HexToLinear(FString(ChalkHex ? ChalkHex : "#D8C4A0"), Red);
	const float TrapRest = std::getenv("BS_REPOS") ? (float)std::atof(std::getenv("BS_REPOS")) : .69f;
	const float TrapGlow = std::getenv("BS_CHALEUR") ? (float)std::atof(std::getenv("BS_CHALEUR")) : .8f;
	const auto TrapAt = [&](double OutM, double SideM) { return Back.At(6) + Back.At(9) * (OutM * 100.0) + BSVfxMath::Yaw(Back.At(9), 90.f) * (SideM * 100.0); };
	const auto Traps = [&](FScene& S, float K)
	{
		S.Zones.clear();
		S.bSoot = false;
		if (const char* Mode = std::getenv("BS_DALTONIEN")) { BSVfxDanger::Set(FBSDangerPalette(), static_cast<EBSColorblindMode>(std::atoi(Mode))); }
		const auto Put = [&](FBSAaaZoneMark Z, bool bHolds, float Level)
		{
			Z.Share = Level <= 0.f ? TrapRest : FMath::Lerp(TrapRest, 1.f, FMath::Clamp(Level * 5.f, 0.f, 1.f));
			Z.bDormant = Level <= 0.f;
			Z.Glow = TrapGlow;
			Z.Progress = FMath::Clamp(Level, 0.f, 1.f);
			Z.bPersistent = bHolds && Level >= 1.f;
			Z.bBoil = Z.RimColor.A > 0.f;
			Z.Flash = bHolds ? 0.f : 1.f;
			S.Zones.push_back(Z);
		};
		FBSAaaZoneMark Hammer = Zone(0, TrapAt(6.23, -1.02), 240, 240, 0, Chalk, 0, 0, 17);
		if (K <= 1.f || K >= 2.f) { Put(Hammer, false, K >= 2.f ? 0.f : K); }
		else if (K - 1.f < BSAaaZone::ReleaseS) { Hammer.Release = (K - 1.f) / BSAaaZone::ReleaseS + .001f; Put(Hammer, false, 1.f); }
		FBSAaaZoneMark Pit = Zone(0, TrapAt(5.6, 4.3), 250, 250, 0, BSVfxRecipes::ZoneKindOf(C, TEXT("poison")).Color * .6f, 0, 0, 57);
		if (K > 0.f) { Pit.RimColor = Chalk; }
		else { Pit.Color = Chalk; }
		Put(Pit, true, K);
		const FVector Posts[3] = {TrapAt(11.5, -6.5), TrapAt(12.5, 7.3), TrapAt(24, 1)};
		for (int I = 0; I < 3; ++I)
		{
			const FVector A = Posts[I], B = Posts[(I + 1) % 3];
			FBSAaaZoneMark Z = Zone(3, (A + B) * .5, float((B - A).Size() * .5) + 95.f, 95, 0, Chalk, 0, 0, 97 + I);
			Z.Dir = (B - A).GetSafeNormal();
			Put(Z, true, I == 0 ? K : 0.f);
		}
	};
	// K : 0 à 1, l'annonce ; au-delà, la foudre passe. Tenue image par image, comme en jeu
	const auto Volts = [&](FScene& S, float T, float K)
	{
		const FVector Up(0, 0, 246);
		const bool bLive = K > 1.f;
		BSVfxRecipes::TrapArc(S.Sim, C, TrapAt(11.5, -6.5) + Up, TrapAt(12.5, 7.3) + Up, BSVfxRecipes::ZoneKindOf(C, TEXT("foudre")).Color, K, bLive,
			bLive && !std::getenv("BS_CALME") ? (int)(T / .085f) : 1);
	};
	FBSVfxSheet Slam;
	Slam.Take(Feedback, TEXT("wall_slam"), TEXT("wall_slam"));
	FBSAaaFlash Flash;
	FBSAaaSquash Squash;
	const FVector Foe(230, 0, 0), HitPoint = Foe + FVector(-40, 0, 115);
	// Corps touché : liseré du matériau et écrasement
	const auto Dummy = [&](FScene& S, const FVector& At, const FProfile& Shape, const FLinearColor& Tone, float Idle)
	{
		S.Actors = [&, At, Shape, Tone, Idle]
		{
			const FVector K = FBSAaaSquash::ScaleFor(Squash.Now());
			FProfile Now = Shape;
			for (auto& Q : Now) { Q.first *= (float)K.X; Q.second *= (float)K.Z; }
			const float Level = Flash.IsAlive() ? Flash.Now() : 0.f;
			const bool bHit = Level * Flash.Strength > Idle;
			const FLinearColor Ink = bHit ? Flash.Color() : FLinearColor(0.75f, 0.85f, 1.f);
			Body(At, Now, Tone, [=, &HitCfg](const FVector& P, float Facing)
				{ return Of(Hlsl::RIM_LOOK(F3(Ink), Facing, F3(P), F3(HitPoint), F3(FVector(-1, 0, 0)), std::max(Level * Flash.Strength, Idle),
					bHit ? Level * Flash.Emission : 0.f, bHit ? HitCfg.Sharpness : 3.2f, bHit ? HitCfg.ReachOf(180.f) : 0.f, HitCfg.FarOf(Level * Flash.Strength, Idle))); });
		};
	};
	const auto Struck = [&](const char* Effect, bool bCrit, bool bBig, const FProfile& Shape, const FLinearColor& Tone, BSAaaRecipes::EMatter Matter, BSAaaRecipes::EWeight Weight)
	{
		return [&, Effect, bCrit, bBig, Shape, Tone, Matter, Weight](FScene& S, float T)
		{
			if (T <= Dt * 1.01f)
			{
				const FVector At = Foe + FVector(-40, 0, 115);
				Flash = FBSAaaFlash::Hit(HitCfg, Teal, bCrit, 1.f, true, false);
				Squash = FBSAaaSquash();
				Squash.Hit(bBig ? HitCfg.SquashHeavy : HitCfg.SquashLight, HitCfg.SquashInS, HitCfg.SquashBackS);
				Dummy(S, Foe, Shape, Tone, 0.f);
				S.Flip.Play(Effect, At, Fw, Teal);
				BSAaaRecipes::Struck(S.Sim, C, Matter, Weight, At, Fw, Teal, 5);
			}
			Flash.Age += Dt; Squash.Age += Dt;
		};
	};
	const FVector Toad(1050, 0, 0), Mouth(900, 0, 190), JetDir = FVector(-1, -.12, -.14).GetSafeNormal();
	float Debt = 0.f;
	int32 Serial = 0;
	const auto Turns = [&](FScene& S, float T, double Out, double Size)
	{
		const FVector Mid = Back.At(6) + Back.At(9) * Out, Side(-Back.At(9).Y, Back.At(9).X, 0);
		const auto One = [&](int Shape, const FVector& At, float Along, float Across, float Lands, int Seed)
		{
			if (T >= Lands + BSAaaZone::ReleaseS) { return; }
			FBSAaaZoneMark Z = Zone(Shape, At, Along * (float)Size, Across * (float)Size, 0, Red, std::min(T / Lands, 1.f), T < Lands ? 0.f : (T - Lands) / BSAaaZone::ReleaseS + .001f, Seed);
			if (Shape == 1) { Z.Dir = BSVfxMath::Yaw(Back.At(9), 62.f); }
			S.Zones.push_back(Z);
		};
		S.Zones.clear();
		One(0, Mid - Side * (150.0 * Size), 260, 260, 1.8f, 11);
		One(0, Mid + Side * (150.0 * Size), 260, 260, .9f, 12);
		One(1, Mid - Back.At(9) * (60.0 * Size), 520, 85, 1.3f, 13);
	};
	const auto Five = [&](FScene& S, float T)
	{
		S.Zones.clear();
		if (T < .1f) { return; }
		const FLinearColor Colors[5] = {Red, FLinearColor(1.f, .35f, .04f), Green, FLinearColor(.12f, .45f, 1.f), Violet};
		for (int I = 0; I < 5; ++I) { S.Zones.push_back(Zone(0, FVector(1000, (I - 2) * 540, 0), 250, 250, 0, Colors[I], T, 0, 37 + I * 211)); }
	};
	const auto Remains = [&](FScene& S, float T, const std::vector<const char*>& Ids)
	{
		if (T > Dt * 1.01f) { return; }
		for (int I = 0; I < (int)Ids.size(); ++I)
		{
			const FVector At = Back.At(6) + Back.At(9) * 430.0 + BSVfxMath::Yaw(Back.At(9), 90.f) * (-330.0 + 165.0 * I) + FVector(0, 0, 95);
			const FString Id = Ids[I];
			const FBSVfxRemains* Of = C.RemainsOf(Id);
			BSAaaRecipes::Death(S.Sim, C, BSAaaRecipes::MatterOf(Id), At, Id == TEXT("tank") ? 2.4f : 1.9f, Teal, 3 + I, Back.At(9), 1.f, Of);
			S.Flip.Play(TEXT("death"), At, Up, BSAaaRecipes::DeathTone(BSAaaRecipes::MatterOf(Id), Teal, Of), 1.f, 1.05f);
		}
	};
	const std::vector<FShot> Shots = {
		{"zone_disque_rouge", {.3f, .72f, .88f, 1.f}, [&](FScene& S, float T) { Life(S, T, 0, FVector(350, 0, 0), 350, 350, 0, Red, 37); }},
		// V79 et V92 : les cinq couleurs à 15 m de la caméra, au soleil ; première image sans zone (sol de référence pour mesurer l'écart)
		{"zone_jour_cour", {.01f, .3f, .6f, .88f}, [&](FScene& S, float T) { S.Day = 1.f; Five(S, T); }, HighEye, HighAim},
		{"zone_jour_dalle_bleue", {.01f, .3f, .6f, .88f}, [&](FScene& S, float T) { S.Day = 1.f; S.bPale = true; Five(S, T); }, HighEye, HighAim},
		{"zone_disque_10m", {.3f, .72f, .88f, 1.f}, [&](FScene& S, float T) { Life(S, T, 0, FVector(1000, 0, 0), 300, 300, 0, FLinearColor(1.f, .35f, .04f), 911); }},
		{"zone_couloir_vert", {.25f, .6f, .88f, 1.f}, [&](FScene& S, float T) { Life(S, T, 1, FVector(500, 0, 0), 700, BeamCfg.HalfWidthCm(), 0, Green, 500); }},
		{"zone_couronne_avant_le_coup", {.792f, .828f, .873f, .93f}, [&](FScene& S, float T) { Life(S, T, 2, FVector(550, 0, 0), 900, 900, 400, FLinearColor(1.f, .45f, .04f), 37); }, FVector(-390, 110, 250), FVector(300, 110, 90), 51.f},
		{"zone_disque_avant_le_coup", {.792f, .828f, .873f, .93f}, [&](FScene& S, float T) { Life(S, T, 0, FVector(60, 0, 0), 350, 350, 0, Red, 270); }, FVector(-390, 110, 250), FVector(300, 110, 90), 51.f},
		{"zone_couronne_violet", {.3f, .72f, .88f, 1.f}, [&](FScene& S, float T) { Life(S, T, 2, FVector(600, 0, 0), 600, 600, 300, Violet, 222); }, HighEye, HighAim},
		{"zone_flaque_acide", {.2f, .9f, 1.68f, 2.0f}, [&](FScene& S, float T) {
			S.Zones.clear(); FBSAaaZoneMark Z = Zone(0, FVector(330, 60, 0), 170, 170, 0, FLinearColor(.11f, .34f, .03f), .95f, std::clamp((T - 1.7f) / .7f, 0.f, 1.f), 74); Z.Flash = 0; Z.bPersistent = true; S.Zones.push_back(Z);
			if (T < 1.7f) { BSAaaRecipes::AcidPuddle(S.Sim, C, FVector(330, 60, 0), 170.f, T / 1.7f, Dt, Debt, Serial); } }},
		{"broyeurs", {.2f, .5f, .8f, 1.1f}, [&](FScene& S, float T) {
			TArray<FBSAaaZoneMark> B; BSAaaZone::GrinderBands(FVector(300, 0, 0), 900.f, 300.f, Red, B); S.Zones.clear(); for (const FBSAaaZoneMark& Z : B) { S.Zones.push_back(Z); }
			for (int I = 0; I < 1; ++I) { ++Serial; const FBSAaaZoneMark& Z = B[Serial % 4]; FBSVfxEmit Em; Em.Count = 3;
				S.Sim.Burst(C.Bursts.Sparks, Em, Z.Center + Z.Dir * (Z.HalfAlong * (2.f * BSVfxMath::Hash(Serial, 1) - 1.f)) + FVector(0, 0, 66), ((FVector(300, 0, 0) - Z.Center).GetSafeNormal() * .5 + Up).GetSafeNormal(), C.Fire.Color); }
			S.Extra = [B, T](FBSVfxMesh&, FBSVfxMesh& So) { for (const FBSAaaZoneMark& Z : B) { FBSVfxMesh D; BSAaaZone::GrinderDrum(Z.HalfAlong * 2, 95.f, D); const float An = T * 260.f * Pi / 180.f; const FVector Side(-Z.Dir.Y, Z.Dir.X, 0);
				for (int I = 0; I < D.Triangles.Num(); I += 3) { FVector Q[3]; for (int K = 0; K < 3; ++K) { const FVector L = D.Vertices[D.Triangles[I + K]]; Q[K] = Z.Center + Z.Dir * L.X + Side * (L.Y * std::cos(An) - L.Z * std::sin(An)) + FVector(0, 0, L.Y * std::sin(An) + L.Z * std::cos(An)); }
					const FLinearColor Tone = D.Colors[D.Triangles[I]]; So.Tri(Q[0], Q[1], Q[2], Tone, Tone, Tone, FVector2D(0, -1), FVector2D(0, -1), FVector2D(0, -1)); } } }; }, FVector(-520, 140, 420), FVector(450, 0, 0)},
		{"laser_charge_puis_tir", {.7f, 1.15f, 1.32f, 1.8f}, [&](FScene& S, float T) {
			S.Actors = [&] { Body(Toad, BigShape, Toadskin); };
			FBSAaaLaserPose P; P.bShown = true; P.bLocked = T > 1.f; P.bFiring = T > 1.25f; P.Mouth = Mouth; P.Dir = JetDir; P.LengthCm = 1500; P.Charge = std::min(T / 1.25f, 1.f); P.Fire = P.bFiring ? 1.f : 0.f;
			P.ReticleAt = FVector(0, 0, 100); P.ReticleCm = std::max(200.f - 130.f * T, 70.f); S.Laser.Step(P, Dt, S.Sim, C);
			S.Zones.clear(); FBSAaaZoneMark Z = Zone(1, FVector(Mouth.X, 0, 0) + FVector(-1, -.12, 0).GetSafeNormal() * 750, 750, BeamCfg.HalfWidthCm(), 0, Green, std::min(T / 1.25f, 1.f), 0, 3); Z.Dir = FVector(-1, -.12, 0).GetSafeNormal(); S.Zones.push_back(Z); }, FVector(-560, 260, 330), FVector(350, -40, 110)},
		{"laser_de_cote", {1.3f, 1.4f, 1.6f, 2.f}, [&](FScene& S, float T) {
			S.Actors = [&] { Body(FVector(900, -900, 0), BigShape, Toadskin); };
			FBSAaaLaserPose P; P.bShown = true; P.bLocked = true; P.bFiring = T > 1.25f; P.Mouth = FVector(900, -750, 190); P.Dir = FVector(-.1, 1, -.1).GetSafeNormal(); P.LengthCm = 1500; P.Charge = 1; P.Fire = P.bFiring ? 1.f : 0.f; S.Laser.Step(P, Dt, S.Sim, C); }},
		{"crapaud_crachat", {.35f, .62f, .75f, 1.f}, [&](FScene& S, float T) {
			S.Actors = [&] { Body(Toad, BigShape, Toadskin); };
			const FVector To(330, 80, 0); if (T < .6f) { const double K = T / .6; BSAaaRecipes::AcidFlight(S.Sim, C, 9, Mouth + (To - Mouth) * K + Up * (2800. * K * (1 - K))); S.Zones.clear(); S.Zones.push_back(Zone(0, To, 220, 220, 0, Green, (float)K, 0, 77)); }
			else { if (T < .6f + Dt) { BSAaaRecipes::AcidSplash(S.Sim, C, To, 220.f, true); } S.Zones.clear(); if (T < 1.f) { S.Zones.push_back(Zone(0, To, 220, 220, 0, Green, 1, (T - .6f) / .4f + .001f, 77)); } } }},
		{"crapaud_gorgee", {.3f, .6f, .9f, 1.2f}, [&](FScene& S, float T) {
			S.Actors = [&] { Body(Toad, BigShape, Toadskin); };
			S.Extra = [&, T](FBSVfxMesh& G, FBSVfxMesh&) { const float K = std::min(T / .5f, 1.f); BSAaaRecipes::GulpFlow(G, C, View, Mouth, Toad, 1200.f, T, K); BSAaaRecipes::GulpMaw(G, C, View, Mouth, T, K); }; }},
		{"crapaud_bond_oeuf", {.05f, .15f, .35f, .7f}, [&](FScene& S, float T) {
			S.Actors = [&] { Body(Toad, BigShape, Toadskin); };
			if (T <= Dt * 1.01f) { BSAaaRecipes::HopLand(S.Sim, C, Toad, 170.f); BSAaaRecipes::EggBreak(S.Sim, C, FVector(300, 170, 0)); S.Air.Play(TEXT("boss"), Toad, 374.f, C.Stone); } }},
		{"chaine_crochet_masse", {.1f, .2f, .3f, .4f}, [&](FScene& S, float T) {
			S.Actors = [&] { Body(Toad, BigShape, Steel); };
			S.Extra = [&, T](FBSVfxMesh& G, FBSVfxMesh& So) { const FVector Hand(900, -90, 220), Hook = Hand + FVector(-1, .1, -.08) * (T * 2600); BSAaaRecipes::Chain(So, Hand, Hook, (float)(Hook - Hand).Size() * .05f, 34); BSAaaRecipes::ChainHeat(G, View, Hand, Hook, (float)(Hook - Hand).Size() * .05f, T, 1.f, 4.f); BSAaaRecipes::Hook(So, Hook, (Hook - Hand).GetSafeNormal(), 84); BSAaaRecipes::HeadHeat(G, View, Hook, (Hook - Hand).GetSafeNormal(), 84, 0, 1.f, 4.f);
				const float An = 2.2f + T * 5; const FVector Fist(930, 110, 200), Mass = Fist + FVector(std::cos(An), std::sin(An), -.28) * 520; BSAaaRecipes::Chain(So, Fist, Mass, 10, 34); BSAaaRecipes::ChainHeat(G, View, Fist, Mass, 10, T, 1.f, 4.f); BSAaaRecipes::Weight(So, Mass, 74, T * 420); BSAaaRecipes::HeadHeat(G, View, Mass, O, 74, T * 420, 1.f, 4.f); }; }},
		{"coup_leger_metal", {.02f, .06f, .13f, .3f}, Struck("hit_light", false, false, EnemyShape, Steel, BSAaaRecipes::EMatter::Metal, BSAaaRecipes::EWeight::Light), HitEye, HitAim},
		{"coup_lourd_chair", {.02f, .06f, .13f, .3f}, Struck("hit_heavy", false, true, EnemyShape, Flesh, BSAaaRecipes::EMatter::Flesh, BSAaaRecipes::EWeight::Heavy), HitEye, HitAim},
		{"coup_critique", {.02f, .06f, .13f, .3f}, Struck("hit_crit", true, true, EnemyShape, Steel, BSAaaRecipes::EMatter::Metal, BSAaaRecipes::EWeight::Crit), HitEye, HitAim},
		{"coup_finisher_pierre", {.02f, .06f, .13f, .3f}, Struck("hit_finisher", false, true, EnemyShape, FLinearColor(.12f, .12f, .11f), BSAaaRecipes::EMatter::Stone, BSAaaRecipes::EWeight::Finisher), HitEye, HitAim},
		{"melee_dix_ennemis", {.06f, .32f, .62f, .9f}, [&](FScene& S, float T) {
			S.Sim.SetBladeCalm(1.f); // un danger est annoncé sous la mêlée
			// Planche combinée (V29) : dix ennemis, combo en trois coups, un critique, une mort, une annonce de Tank
			static const FVector Spots[10] = {{190, 40, 0}, {210, -130, 0}, {240, 190, 0}, {390, -40, 0}, {420, 160, 0}, {430, -230, 0}, {620, 30, 0}, {650, -180, 0}, {680, 250, 0}, {860, 60, 0}};
			S.Actors = [&, T] { for (int I = 0; I < 10; ++I) { if (I == 0 && T > .64f) { continue; } Body(Spots[I], EnemyShape, I % 3 == 0 ? Steel : I % 3 == 1 ? Flesh : FLinearColor(.12f, .12f, .11f)); } };
			for (int K = 0; K < 3; ++K)
			{
				if (std::fabs(T - (.03f + .28f * K)) > Dt * .5f) { continue; }
				BSAaaRecipes::SwordArc(S.Sim, C, Up * 110, Fw, K == 2 ? 340 : 300, K == 2 ? 80 : 60, K % 2 ? 1 : -1, K == 2 ? -20 : 14, K == 2, Teal);
				for (int I = 0; I < 3; ++I)
				{
					const FVector At = Spots[I] + FVector(-35, 0, 110);
					const bool bLast = K == 2;
					S.Flip.Play(FBSAaaFlipConfig::HitEffect(false, I == 1 && K == 1, bLast, false), At, Fw, Teal, 1.f, I > 0 ? .55f : 1.f);
					BSAaaRecipes::Struck(S.Sim, C, I == 0 ? BSAaaRecipes::EMatter::Metal : I == 1 ? BSAaaRecipes::EMatter::Flesh : BSAaaRecipes::EMatter::Stone, bLast ? BSAaaRecipes::EWeight::Finisher : I == 1 && K == 1 ? BSAaaRecipes::EWeight::Crit : BSAaaRecipes::EWeight::Light, At, Fw, Teal, K * 3 + I);
				}
			}
			if (std::fabs(T - .64f) <= Dt * .5f) { BSAaaRecipes::Death(S.Sim, C, BSAaaRecipes::EMatter::Metal, Spots[0] + FVector(0, 0, 95), 1.9f, Teal, 3); S.Flip.Play(TEXT("death"), Spots[0] + FVector(0, 0, 95), Up, BSAaaRecipes::DeathTone(BSAaaRecipes::EMatter::Metal, Teal), 1.f, 1.05f); }
			S.Zones.clear(); S.Zones.push_back(Zone(0, FVector(420, 60, 0), 260, 260, 0, Red, std::min(T / .95f, 1.f), 0, 37)); }},
		{"foule_coup_du_tank", {.36f, .4f, .45f, .5f}, [&](FScene& S, float T) {
			// V69 : quatorze ennemis, trois héros, un boss, quatre annonces, cinq objets, deux morts ; le Tank frappe à 0,3 s sous le coup final
			S.Sim.SetBladeCalm(1.f);
			static const FVector Spots[14] = {{250, 20, 0}, {200, -130, 0}, {230, 180, 0}, {380, -60, 0}, {410, 150, 0}, {430, -230, 0}, {620, 30, 0}, {650, -180, 0}, {680, 250, 0}, {860, 60, 0}, {900, -330, 0}, {760, 420, 0}, {1050, 200, 0}, {1080, -120, 0}};
			S.Actors = [&, T] {
				for (int I = 0; I < 14; ++I) { if ((I == 1 || I == 2) && T > .34f) { continue; } Body(Spots[I], I == 0 ? FProfile{{0, 0}, {60, 2}, {70, 80}, {85, 150}, {60, 190}, {25, 195}, {28, 225}, {0, 235}} : EnemyShape, I % 3 == 0 ? Steel : I % 3 == 1 ? Flesh : FLinearColor(.12f, .12f, .11f)); }
				Body(FVector(150, 330, 0), HeroShape, FLinearColor(.12f, .1f, .13f)); Body(FVector(120, -330, 0), HeroShape, FLinearColor(.1f, .1f, .13f)); Body(FVector(1500, 0, 0), BigShape, Steel); };
			const auto At = [&](float When) { return std::fabs(T - When) <= Dt * .5f; };
			if (At(.3f))
			{
				BSVfxRecipes::TankSlam(S.Sim, C, Spots[0], FVector(-1, 0, 0), 260.f, 40.f);
				BSVfxRecipes::SevereWave(S.Sim, C, FVector(150, 330, 0), FVector(.8, -.6, 0), 600.f, 35.f, .3f, false);
			}
			if (At(.33f))
			{
				BSAaaRecipes::SwordArc(S.Sim, C, Up * 110, Fw, 340, 80, 1, -20, true, Teal);
				for (int I = 0; I < 5; ++I)
				{
					const FVector Hit = Spots[I] + FVector(-35, 0, 110);
					S.Flip.Play(FBSAaaFlipConfig::HitEffect(false, I == 1, true, false), Hit, Fw, Teal, 1.f, I > 0 ? .55f : 1.f);
					BSAaaRecipes::Struck(S.Sim, C, I % 3 == 0 ? BSAaaRecipes::EMatter::Metal : I % 3 == 1 ? BSAaaRecipes::EMatter::Flesh : BSAaaRecipes::EMatter::Stone, I == 1 ? BSAaaRecipes::EWeight::Crit : BSAaaRecipes::EWeight::Finisher, Hit, Fw, Teal, I);
				}
				for (int I = 1; I < 3; ++I) { BSAaaRecipes::Death(S.Sim, C, BSAaaRecipes::EMatter::Metal, Spots[I] + FVector(0, 0, 95), 1.9f, Teal, 3 + I); S.Flip.Play(TEXT("death"), Spots[I] + FVector(0, 0, 95), Up, BSAaaRecipes::DeathTone(BSAaaRecipes::EMatter::Metal, Teal), 1.f, 1.05f); }
				const auto Look = [&](const TCHAR* Effect) { return BSVfxMath::HexToLinear(C.Items.Json.TextOr(FString(TEXT("look.")) + Effect + TEXT(".color"), FString()), Steel); };
				BSVfxRecipes::ItemBurst(S.Sim, C, Spots[1], 300.f, Look(TEXT("kill_burst"))); BSVfxRecipes::ItemBurst(S.Sim, C, Spots[2], 300.f, Look(TEXT("finisher_blast")), .5f);
				BSVfxRecipes::ItemStar(S.Sim, C, Spots[3], 320.f, Look(TEXT("skill_nova"))); BSVfxRecipes::ItemCross(S.Sim, C, Spots[4], 260.f, Look(TEXT("kill_shards"))); BSVfxRecipes::ItemWhirl(S.Sim, C, FVector(0, 0, 0), 300.f, Look(TEXT("whirl_cleave")));
			}
			S.Zones.clear();
			const float K = std::min(T / .9f, 1.f);
			S.Zones.push_back(Zone(0, FVector(700, -60, 0), 260, 260, 0, Red, K, 0, 37)); S.Zones.push_back(Zone(0, FVector(480, 420, 0), 220, 220, 0, FLinearColor(1.f, .3f, .02f), K, 0, 41));
			S.Zones.push_back(Zone(0, FVector(520, -420, 0), 220, 220, 0, FLinearColor(.1f, .45f, 1.f), K, 0, 43)); S.Zones.push_back(Zone(0, FVector(1050, 300, 0), 240, 240, 0, Green, K, 0, 47)); },
			FVector(-390, 110, 250), FVector(300, 110, 90), 51.f},
		{"foule_coup_camera_jeu", {.35f, .37f, .4f, .46f}, [&](FScene& S, float T) {
			// V69 : quatorze ennemis, trois héros, un boss, quatre annonces, cinq objets, deux morts ; le Tank frappe à 0,3 s sous le coup final
			S.Sim.SetBladeCalm(1.f);
			static const FVector Spots[14] = {{250, 20, 0}, {200, -130, 0}, {230, 180, 0}, {380, -60, 0}, {410, 150, 0}, {430, -230, 0}, {620, 30, 0}, {650, -180, 0}, {680, 250, 0}, {860, 60, 0}, {900, -330, 0}, {760, 420, 0}, {1050, 200, 0}, {1080, -120, 0}};
			S.Actors = [&, T] {
				for (int I = 0; I < 14; ++I) { if ((I == 1 || I == 2) && T > .34f) { continue; } Body(Spots[I], I == 0 ? FProfile{{0, 0}, {60, 2}, {70, 80}, {85, 150}, {60, 190}, {25, 195}, {28, 225}, {0, 235}} : EnemyShape, I % 3 == 0 ? Steel : I % 3 == 1 ? Flesh : FLinearColor(.12f, .12f, .11f)); }
				Body(FVector(150, 330, 0), HeroShape, FLinearColor(.12f, .1f, .13f)); Body(FVector(120, -330, 0), HeroShape, FLinearColor(.1f, .1f, .13f)); Body(FVector(1500, 0, 0), BigShape, Steel); };
			const auto At = [&](float When) { return std::fabs(T - When) <= Dt * .5f; };
			if (At(.3f))
			{
				BSVfxRecipes::TankSlam(S.Sim, C, Spots[0], FVector(-1, 0, 0), 260.f, 40.f);
				BSVfxRecipes::SevereWave(S.Sim, C, FVector(150, 330, 0), FVector(.8, -.6, 0), 600.f, 35.f, .3f, false);
			}
			if (At(.33f))
			{
				BSAaaRecipes::SwordArc(S.Sim, C, Up * 110, Fw, 340, 80, 1, -20, true, Teal);
				for (int I = 0; I < 5; ++I)
				{
					const FVector Hit = Spots[I] + FVector(-35, 0, 110);
					S.Flip.Play(FBSAaaFlipConfig::HitEffect(false, I == 1, true, false), Hit, Fw, Teal, 1.f, I > 0 ? .55f : 1.f);
					BSAaaRecipes::Struck(S.Sim, C, I % 3 == 0 ? BSAaaRecipes::EMatter::Metal : I % 3 == 1 ? BSAaaRecipes::EMatter::Flesh : BSAaaRecipes::EMatter::Stone, I == 1 ? BSAaaRecipes::EWeight::Crit : BSAaaRecipes::EWeight::Finisher, Hit, Fw, Teal, I);
				}
				for (int I = 1; I < 3; ++I) { BSAaaRecipes::Death(S.Sim, C, BSAaaRecipes::EMatter::Metal, Spots[I] + FVector(0, 0, 95), 1.9f, Teal, 3 + I); S.Flip.Play(TEXT("death"), Spots[I] + FVector(0, 0, 95), Up, BSAaaRecipes::DeathTone(BSAaaRecipes::EMatter::Metal, Teal), 1.f, 1.05f); }
				const auto Look = [&](const TCHAR* Effect) { return BSVfxMath::HexToLinear(C.Items.Json.TextOr(FString(TEXT("look.")) + Effect + TEXT(".color"), FString()), Steel); };
				BSVfxRecipes::ItemBurst(S.Sim, C, Spots[1], 300.f, Look(TEXT("kill_burst"))); BSVfxRecipes::ItemBurst(S.Sim, C, Spots[2], 300.f, Look(TEXT("finisher_blast")), .5f);
				BSVfxRecipes::ItemStar(S.Sim, C, Spots[3], 320.f, Look(TEXT("skill_nova"))); BSVfxRecipes::ItemCross(S.Sim, C, Spots[4], 260.f, Look(TEXT("kill_shards"))); BSVfxRecipes::ItemWhirl(S.Sim, C, FVector(0, 0, 0), 300.f, Look(TEXT("whirl_cleave")));
			}
			S.Zones.clear();
			const float K = std::min(T / .9f, 1.f);
			S.Zones.push_back(Zone(0, FVector(700, -60, 0), 260, 260, 0, Red, K, 0, 37)); S.Zones.push_back(Zone(0, FVector(480, 420, 0), 220, 220, 0, FLinearColor(1.f, .3f, .02f), K, 0, 41));
			S.Zones.push_back(Zone(0, FVector(520, -420, 0), 220, 220, 0, FLinearColor(.1f, .45f, 1.f), K, 0, 43)); S.Zones.push_back(Zone(0, FVector(1050, 300, 0), 240, 240, 0, Green, K, 0, 47)); }},
		{"mort_ennemi", {.04f, .12f, .25f, .45f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { BSAaaRecipes::Death(S.Sim, C, BSAaaRecipes::EMatter::Flesh, Foe + FVector(0, 0, 95), 1.9f, Teal, 3, FVector(.75, .65, 0), 1.f, C.RemainsOf(TEXT("faucheur"))); S.Flip.Play(TEXT("death"), Foe + FVector(0, 0, 95), Up, BSAaaRecipes::DeathTone(BSAaaRecipes::EMatter::Flesh, Teal, C.RemainsOf(TEXT("faucheur"))), 1.f, 1.05f); } }, HitEye, HitAim},
		{"mort_elite", {.04f, .12f, .25f, .45f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { BSAaaRecipes::Death(S.Sim, C, BSAaaRecipes::EMatter::Flesh, Foe + FVector(0, 0, 95), 1.9f, Teal, 3, FVector(.75, .65, 0), 1.6f, C.RemainsOf(TEXT("faucheur"))); S.Flip.Play(TEXT("death"), Foe + FVector(0, 0, 95), Up, BSAaaRecipes::DeathTone(BSAaaRecipes::EMatter::Flesh, Teal, C.RemainsOf(TEXT("faucheur"))), 1.f, 1.05f * 1.6f); } }, HitEye, HitAim},
		{"explosion_petard", {.04f, .12f, .25f, .5f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { const FVector At(420, 0, 60); BSVfxRecipes::PetardExplosion(S.Sim, C, At, 0.f, 250.f); S.Flip.Play(TEXT("explosion"), At, Up, FlipCfg.ExplosionColor, 1.f, 250.f / FlipCfg.ExplosionRef); S.Air.Play(TEXT("petard"), At, 250.f, C.Stone); } }},
		{"elements_feu_foudre_faille", {.03f, .08f, .16f, .3f}, [&](FScene& S, float T) {
			S.Actors = [&] { Body(FVector(290, -230, 0), EnemyShape, Flesh); Body(FVector(290, 0, 0), EnemyShape, Flesh); Body(FVector(290, 230, 0), EnemyShape, Flesh); };
			if (T > Dt * 1.01f) { return; }
			const TCHAR* Kinds[3] = {TEXT("feu"), TEXT("foudre"), TEXT("faille")};
			for (int I = 0; I < 3; ++I)
			{
				const FVector At(235, -230 + 230 * I, 115);
				const FLinearColor Own = BSVfxMath::HexToLinear(Feedback.TextOr(FString(TEXT("sparks.colors.")) + Kinds[I], FString()), Teal);
				const FString Sheet = FString(TEXT("elem_")) + Kinds[I];
				S.Flip.Play(*Sheet, At, Fw, Own, .35f, .8f);
				BSAaaRecipes::ElementHit(S.Sim, C, Sheet, At, Fw, Own, 5 + I);
			} }},
		{"orbe_en_vol", {.2f, .4f, .6f, .8f}, [&](FScene& S, float T) { const FVector Q(1050 - T * 900, 130 - T * 160, 115); S.Flip.FeedOrb(4, Q, 28.f * FBSAaaFlip::OrbScale((float)(Q - View.At).Size()), Green, Dt); }},
		{"choc_mur_et_sonne", {.03f, .1f, .25f, .6f}, [&](FScene& S, float T) {
			if (T <= Dt * 1.01f) { BSAaaRecipes::WallSlam(S.Sim, C, Slam, FVector(440, 0, 110), FVector(-1, 0, 0), 0.f, 9.5f); }
			S.Actors = [&] { Box(FVector(500, 0, 0), 55, 260, 0, 260, FLinearColor(.07f, .068f, .065f)); Body(FVector(400, 0, 0), EnemyShape, Flesh); };
			S.Extra = [&, T](FBSVfxMesh& G, FBSVfxMesh&) { BSAaaRecipes::StunStars(G, Slam, View, FVector(400, 0, 215), T, 4.f, 1.3f); }; }},
		{"bouclier_tank_et_elite", {.03f, .08f, .16f, .3f}, [&](FScene& S, float T) {
			if (T <= Dt * 1.01f) { Flash = FBSAaaFlash(); Squash = FBSAaaSquash(); Dummy(S, FVector(300, 160, 0), EnemyShape, Flesh, HitCfg.EliteRim); const auto Elite = S.Actors;
				S.Actors = [&, Elite] { Elite(); Body(FVector(300, -120, 0), {{0, 0}, {60, 2}, {70, 80}, {85, 150}, {60, 190}, {25, 195}, {28, 225}, {0, 235}}, Steel); };
				BSAaaRecipes::ShieldBlock(S.Sim, C, FVector(205, -110, 120), FVector(-1, 0, 0)); } }},
		{"esquive_lue", {.04f, .1f, .18f, .28f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { BSAaaRecipes::ReadDodge(S.Sim, C, Up * 110, Fw); } }},
		{"rebond_premier_cran", {.03f, .1f, .18f, .28f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { BSAaaRecipes::Rebound(S.Sim, C, FVector(45, 25, 105), Fw, Teal, 1.f / 3.f, false); } }},
		{"rebond_plein", {.03f, .1f, .18f, .28f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { BSAaaRecipes::Rebound(S.Sim, C, FVector(45, 25, 105), Fw, Teal, 1.f, false); } }},
		{"rebond_arme_prete", {.3f, .6f, .9f, 1.2f}, [&, Drip = 0, Next = 0.f](FScene& S, float T) mutable {
			if (T <= Dt * 1.01f) { Drip = 0; Next = 0.f; }
			Next -= Dt;
			if (Next <= 0.f) { Next = BSAaaRecipes::HotWeaponEveryS; BSAaaRecipes::HotWeapon(S.Sim, C, FVector(35, 25, 95), O, Teal, ++Drip); } }},
		{"rebond_trempe", {.03f, .1f, .18f, .28f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { BSAaaRecipes::Rebound(S.Sim, C, FVector(45, 25, 105), Fw, Teal, 0.f, true); BSAaaRecipes::SwordArc(S.Sim, C, Up * 110, Fw, 340, 80, 1, -20, true, Teal); } }},
		{"rebond_chaleur_perdue", {.05f, .15f, .3f, .5f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { BSAaaRecipes::CoolWeapon(S.Sim, C, FVector(35, 25, 95)); } }},
		{"dash_essouffle", {.05f, .15f, .3f, .5f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { BSAaaRecipes::TiredRush(S.Sim, C, Up * 100, Fw); } }},
		{"dash_de_nouveau_entier", {.05f, .12f, .2f, .28f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { BSAaaRecipes::RushReady(S.Sim, C, FVector(35, 25, 95), Fw, Teal); } }},
		{"demain_echo_mur", {.05f, .12f, .2f, .3f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { BSVfxRecipes::DemainEchoRipe(S.Sim, C, O); } }},
		{"objet_legendaire", {.08f, .25f, .5f, .8f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { BSAaaRecipes::ItemPickup(S.Sim, C, O, FLinearColor(1.f, .55f, .05f), 8.f, .9f, 14, 2.4f, 350.f, 34.f); } }},
		{"montee_de_niveau", {.06f, .18f, .35f, .55f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { FBSAaaLevelUpLook Look; TArray<FString> Bad; Look.Load(Aaa, Bad); BSAaaRecipes::LevelUp(S.Sim, C, O, Look, FVector(-600, 0, 300)); S.Air.Play(TEXT("level_up"), O, 0.f, C.Stone); } }},
		{"montee_trois_niveaux", {.06f, .18f, .35f, .55f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { FBSAaaLevelUpLook Look; TArray<FString> Bad; Look.Load(Aaa, Bad); Look = Look.For(3, false); BSAaaRecipes::LevelUp(S.Sim, C, O, Look, FVector(-600, 0, 300)); S.Air.Play(TEXT("level_up"), O, 0.f, C.Stone); } }},
		{"montee_allie", {.06f, .18f, .35f, .55f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { FBSAaaLevelUpLook Look; TArray<FString> Bad; Look.Load(Aaa, Bad); Look = Look.For(1, true); BSAaaRecipes::LevelUp(S.Sim, C, O, Look, FVector(-600, 0, 300)); } }},
		{"onde_atterrissage", {.05f, .12f, .2f, .32f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { S.Air.Play(TEXT("fantassin_plunge"), O, 300.f, C.Stone); BSVfxRecipes::FantassinPlungeLand(S.Sim, C, O, FVector(60, 0, 0), 300.f); } }},
		{"epee_combo", {.03f, .05f, .08f, .16f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { BSAaaRecipes::SwordArc(S.Sim, C, Up * 110, Fw, 300, 60, -1, 14, false, Teal); } }},
		{"epee_finisher", {.03f, .06f, .1f, .2f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { BSAaaRecipes::SwordArc(S.Sim, C, Up * 110, Fw, 340, 80, 1, -20, true, Teal); } }},
		{"epee_moulinet", {.03f, .06f, .1f, .2f}, [&](FScene& S, float T) { if (T <= Dt * 1.01f) { BSAaaRecipes::SwordArc(S.Sim, C, Up * 110, Fw, 300, 180, 1, 8, false, Teal); } }},
		{"recycleur_aimant_ferraille", {.3f, .6f, .75f, 1.1f}, [&](FScene& S, float T) {
			const FVector Core(960, 0, 200); const float K = std::min(T / .65f, 1.f);
			S.Actors = [&, K, T] { Body(Toad, BigShape, Steel); for (int I = 0; I < 2; ++I) { if (I == 0 && T > .65f) { continue; } const FVector Q = FVector(250 + 90 * K, I ? 380 : -240, 0); Box(Q, 75, 75, 0, 130, FLinearColor(.08f, .05f, .035f)); } };
			S.Extra = [&, K, T, Core](FBSVfxMesh& G, FBSVfxMesh& So) { for (int I = 0; I < 2; ++I) { if (I == 0 && T > .65f) { continue; } BSAaaRecipes::MagnetLines(G, So, View, Core, FVector(250 + 90 * K, I ? 380 : -240, 65), T, 4.f); } };
			if (std::fabs(T - .66f) < Dt * .5f) { BSAaaRecipes::ScrapBreak(S.Sim, C, FVector(340, -240, 65), 170); } }},
		{"recycleur_fonte_puis_vapeur", {.5f, .95f, 1.4f, 1.9f}, [&](FScene& S, float T) {
			const FVector Core(560, 0, 210); S.Actors = [&] { Body(FVector(700, 0, 0), BigShape, Steel); };
			if (std::fmod(T, .07f) < Dt) { if (T < 1.f) { BSAaaRecipes::MeltHeat(S.Sim, C, Core, Fw * -1, 150); } else { BSAaaRecipes::VentSteam(S.Sim, C, Core, Fw * -1, 150); } }
			S.Extra = [&, T, Core](FBSVfxMesh& G, FBSVfxMesh&) { BSAaaRecipes::OpenCore(G, C, View, Core, T, std::clamp((T - 1.f) * 4, 0.f, 1.f)); }; }},
		{"heros_contour_rayons_x_aura", {.3f, .6f, .9f, 1.2f}, [&](FScene& S, float T) {
			S.bLens = true; S.HeroColor = Teal;
			if (T <= Dt * 1.01f) { Aura.Load(Aaa, Feedback, TEXT("fantassin"), E); }
			Aura.Step(Dt); if (std::fabs(T - .6f) < Dt * .6f) { Aura.Pulse(Aura.FinisherPeak); }
			S.Actors = [&, T] { if (T > .75f) { Box(FVector(-150, 60, 0), 25, 70, 0, 150, FLinearColor(.07f, .068f, .065f)); }
				const FVector Guard(20, 34, 105), Axis = FVector(.5, .35, .8).GetSafeNormal();
				Body(Guard, {{0, 0}, {3.5f, 1}, {4.5f, 60}, {3, 105}, {0, 120}}, FLinearColor(.25f, .27f, .3f), [&](const FVector& P, float Facing) {
					const float Go = T * Aura.GlintSpeed; return Of(Hlsl::AURA_LOOK(F3(P - View.At), F3(Guard - View.At), F3(Axis), F3(Aura.Color), F3(Aura.Core), T, Facing, Aura.Speed, Aura.Density, Aura.Energy, Aura.Glint, Aura.GlintWidthCm,
						Aura.Now(), 16.f, 120.f, std::max(Aura.MaskFromCm, 0.f), std::max(Aura.MaskToCm, 1.f), Aura.GlintFromCm + (Aura.GlintToCm - Aura.GlintFromCm) * (Go - std::floor(Go)))); }, &Own, Axis); }; }, FVector(-380, 70, 230), FVector(60, 0, 110)},
		// La lame du Fantassin au repos, puis aux trois coups du combo ; « _danger » : une annonce tout près la calme
		{"heros_lame_monte", {.08f, .2f, .6f, 1.02f}, [&](FScene& S, float T) { BladeShot(S, T, 0.f); }, FVector(-330, 150, 210), FVector(60, 20, 110)},
		{"heros_lame_monte_danger", {.08f, .2f, .6f, 1.02f}, [&](FScene& S, float T) { BladeShot(S, T, 1.f); }, FVector(-330, 150, 210), FVector(60, 20, 110)},
		{"heros_lame_refroidit", {1.02f, 1.2f, 1.5f, 1.9f}, [&](FScene& S, float T) { BladeShot(S, T, 0.f); }, FVector(-330, 150, 210), FVector(60, 20, 110)},
		// Traces dans la dalle, caméra du jeu : un coup, trois combos et une percée, le reste six secondes après, puis sous une annonce
		{"traces_combat", {.16f, 3.2f, 6.2f, 7.2f}, [&](FScene& S, float T) { ScarShot(S, T, O, Fw); }, FVector(-560, 60, 330), FVector(250, 0, 90), 51.f},
		{"traces_natures", {.4f, .8f, 1.2f, 1.6f}, [&](FScene& S, float T) {
			const TCHAR* Kinds[] = {TEXT("fantassin_plunge"), TEXT("severe_finisher"), TEXT("demain_finisher"), TEXT("breche_finisher")};
			for (int I = 0; I < 4; ++I) { if (std::fabs(T - .15f - .4f * I) < Dt * .5f) { S.Scars.Reset(); S.Scars.Cut(Kinds[I], O + Fw * (I == 3 ? 200. : 60.), Fw, 0.f, 12, Slab); } } }, FVector(-420, 120, 360), FVector(230, 0, 0)},
		{"lieu_traces", {.16f, 3.2f, 6.2f, 7.2f}, [&](FScene& S, float T) { if (bBack) { Watch(S); ScarShot(S, T, Back.At(6), Back.At(9)); } }},
		// Tout à la fois, dans la vraie arène (BS_FOND) : 30 ennemis, 3 Élites, la zone qui va frapper et l'ultime du Fantassin
		{"melee_ultime", {.36f, .42f, .48f, .6f}, [&](FScene& S, float T) {
			if (!bBack) { return; }
			const FVector Hero = Back.At(6), Way = Back.At(9);
			Watch(S);
			FVector Hot = Hero + Way * 520.0;
			for (int I = 0; I + 3 < (int)Back.Foes.size(); I += 4)
			{
				const FVector Foe(Back.Foes[I], Back.Foes[I + 1], 0);
				if (Back.Foes[I + 3] > 0.5f && FVector::DotProduct(Foe - Hero, Way) > 350.0) { Hot = Foe + (Hero - Foe).GetSafeNormal() * 260.0; break; }
			}
			S.Zones.clear();
			S.Zones.push_back(Zone(0, Hot, 240, 240, 0, Red, .62f + T * .4f, 0, 37));
			S.Sim.SetDangers([Hot](const FVector& P) { return std::max((float)(P - Hot).Size() - 240.f, 0.f); });
			if (T < .3f) { BSVfxRecipes::FantassinStormGather(S.Sim, C, Hero, 8, T / .3f); }
			else if (T < .3f + Dt) { BSVfxRecipes::FantassinStormRelease(S.Sim, C, Hero + Up * 50, Hero, Way, 8); }
			if (T >= .3f) { for (int I = 0; I < 8; ++I) { const FVector D = BSVfxMath::Yaw(Way, 45.f * I);
				BSVfxRecipes::FantassinBladeCross(S.Sim, C, Hero + Up * 110 + D * (80 + (T - .3f) * 1500), BSVfxRecipes::FantassinBladeAxis(C, D), BSVfxRecipes::FantassinBladeSpin(I, T), 1.f, .4f); } } },
			FVector(-560, 60, 330), FVector(250, 0, 90), 51.f},
		// Zones de danger dans un vrai lieu (BS_FOND, BS_LIEU) : de près, à 10 m, toutes les formes, puis sous la foule
		{"lieu_zone_pres", {.2f, .6f, .84f, .97f}, [&](FScene& S, float T) { if (bBack) { Watch(S); Life(S, T, 0, Back.At(6) + Back.At(9) * 430.0, 350, 350, 0, Red, 37); } }},
		{"lieu_zone_10m", {.2f, .6f, .84f, .97f}, [&](FScene& S, float T) { if (bBack) { Watch(S); Life(S, T, 0, Back.At(6) + Back.At(9) * 1000.0, 300, 300, 0, Red, 37); } }},
		// Trois zones qui se croisent et ne tombent pas ensemble : 0,9 s, 1,3 s puis 1,8 s ; de près, puis sous la foule à 10 m
		{"lieu_tour_pres", {.3f, .6f, .84f, 1.2f}, [&](FScene& S, float T) { if (bBack) { Watch(S); Turns(S, T, 520.0, 1.0); } }},
		{"lieu_tour_10m", {.3f, .6f, .84f, 1.2f}, [&](FScene& S, float T) { if (bBack) { Watch(S); Turns(S, T, 960.0, 1.1); } }},
		{"lieu_formes", {.2f, .55f, .84f, .97f}, [&](FScene& S, float T) {
			if (!bBack) { return; }
			const FVector Hero = Back.At(6), Way = Back.At(9), Side(-Way.Y, Way.X, 0);
			Watch(S);
			const float K = std::min(T / .9f, 1.f), Gone = T < .9f ? 0.f : (T - .9f) / BSAaaZone::ReleaseS + .001f;
			S.Zones.clear();
			S.Zones.push_back(Zone(2, Hero + Way * 900.0 - Side * 620.0, 420, 420, 210, FLinearColor(1.f, .3f, .02f), K, Gone, 41));
			FBSAaaZoneMark Lane = Zone(1, Hero + Way * 720.0 + Side * 40.0, 520, 90, 0, Green, K, Gone, 43); Lane.Dir = Way; S.Zones.push_back(Lane);
			FBSAaaZoneMark Rect = Zone(1, Hero + Way * 1050.0 + Side * 620.0, 220, 330, 0, FLinearColor(.1f, .45f, 1.f), K, Gone, 47); Rect.Dir = BSVfxMath::Yaw(Way, 24.f); S.Zones.push_back(Rect);
			S.Extra = [&, K, Hero, Way, Side](FBSVfxMesh& G, FBSVfxMesh&) { if (K < 1.f) { FBSFloorPatch Patch; Patch.Open(Hero + Way * 640.0, 500.f, [](const FVector& P, float& Z) { Z = FloorAt(P); return true; }); BSEnemyFx::SlamCone(G, Patch, Hero + Way * 640.0 + Side * 430.0, Way * -1.0 + Side * -0.3, 300.f, 45.f, K, BSEnemyFx::FView{View.At, K, 4.f}, Red); } }; }},
		// Morts : les restes de chaque ennemi (vfx.json > remains), quatre par image, puis un balayage léger dans trente corps
		{"lieu_restes_a", {.05f, .16f, .34f, .6f}, [&](FScene& S, float T) { if (bBack) { Watch(S); Remains(S, T, {"faucheur", "petard", "tireur", "tank", "fissureur"}); } }},
		{"lieu_restes_b", {.05f, .16f, .34f, .6f}, [&](FScene& S, float T) { if (bBack) { Watch(S); Remains(S, T, {"soigneur", "volant", "arpenteur", "bourdon", "glaneur"}); } }},
		{"lieu_coups_legers", {.03f, .09f, .4f, .75f}, [&](FScene& S, float T) {
			if (!bBack) { return; }
			Watch(S);
			const char* Ids[6] = {"faucheur", "petard", "tireur", "tank", "soigneur", "volant"};
			for (int Beat = 0; Beat < 3; ++Beat)
			{
				if (std::fabs(T - (Dt + .33f * Beat)) > Dt * .5f) { continue; }
				for (int I = 0; I < 30; ++I)
				{
					const FVector At = Back.At(6) + Back.At(9) * (330. + 95. * (I / 6)) + BSVfxMath::Yaw(Back.At(9), 90.f) * (-240. + 96. * (I % 6)) + FVector(0, 0, 110);
					const FString Id = Ids[(I * 5 + I / 6) % 6];
					if (I == 0) { S.Flip.Play(TEXT("hit_light"), At, Back.At(9), Teal); }
					BSAaaRecipes::Struck(S.Sim, C, BSAaaRecipes::MatterOf(Id), BSAaaRecipes::EWeight::Light, At, Back.At(9), Teal, Beat * 30 + I, false, C.RemainsOf(Id));
				}
			} }},
		{"lieu_objets", {.06f, .14f, .26f, .42f}, [&](FScene& S, float T) {
			if (!bBack || T > Dt * 1.01f) { if (bBack) { Watch(S); } return; }
			Watch(S);
			const auto Look = [&](const TCHAR* Effect) { return BSVfxMath::HexToLinear(C.Items.Json.TextOr(FString(TEXT("look.")) + Effect + TEXT(".color"), FString()), Steel); };
			const auto Spot = [&](double Out, double Side) { return Back.At(6) + Back.At(9) * Out + BSVfxMath::Yaw(Back.At(9), 90.f) * Side; };
			// Les paires à ne pas confondre : mort et coup de grâce, puis garde rendue et rempart d'armure
			BSVfxRecipes::ItemBurst(S.Sim, C, Spot(420, -330), 260.f, Look(TEXT("kill_burst")));
			BSVfxRecipes::ItemZone(S.Sim, C, C.Items.Json.TextOr(TEXT("look.finisher_blast.style"), FString()), Spot(420, 330), 260.f, Look(TEXT("finisher_blast")), 1.f, 0.f);
			}},
		{"lieu_objets_garde", {.06f, .14f, .26f, .42f}, [&](FScene& S, float T) {
			if (!bBack || T > Dt * 1.01f) { if (bBack) { Watch(S); } return; }
			Watch(S);
			const auto Look = [&](const TCHAR* Effect) { return BSVfxMath::HexToLinear(C.Items.Json.TextOr(FString(TEXT("look.")) + Effect + TEXT(".color"), FString()), Steel); };
			const auto Spot = [&](double Out, double Side) { return Back.At(6) + Back.At(9) * Out + BSVfxMath::Yaw(Back.At(9), 90.f) * Side; };
			BSVfxRecipes::ItemRampart(S.Sim, C, Spot(420, -380), 260.f, Look(TEXT("guard_shock")));
			BSVfxRecipes::ItemZone(S.Sim, C, C.Items.Json.TextOr(TEXT("look.bulwark_pulse.style"), FString()), Spot(420, 380), 260.f, Look(TEXT("bulwark_pulse")), 1.f, 0.f); }},
		{"lieu_demain_9", {.04f, .1f, .18f, .3f}, [&](FScene& S, float T) {
			if (!bBack) { return; }
			Watch(S);
			const FVector Feet = Back.At(6) + Back.At(9) * 60.0;
			if (T <= Dt * 1.01f) { BSVfxRecipes::DemainKick(S.Sim, C, Feet, Back.At(9), 2, true); }
			if (std::fabs(T - .1f) <= Dt * .5f) { FBSDemainFx Fx; Fx.Dash(S.Sim, C, Feet + BSVfxMath::Yaw(Back.At(9), 90.f) * 260.0, Back.At(9), 900.f, 200.f, 200.f); } }},
		{"lieu_onde", {.25f, .55f, .85f, 1.05f}, [&](FScene& S, float T) {
			if (!bBack) { return; }
			Watch(S);
			if (T < .02f) { S.Sim.StartWave(BSVfxRecipes::MakeWave(C, C.SignatureOf(TEXT("contremaitre")), 1, Back.At(6) + Back.At(9) * 1150.0, 100.f, 1500.f, 1.4f, 120.f, 45.f)); } }},
		// 44 zones au loin, puis une sous le héros, enregistrée la dernière : elle garde toutes ses dalles
		{"lieu_foule_44", {.3f, .6f, .84f}, [&](FScene& S, float T) {
			if (!bBack) { return; }
			const FVector Hero = Back.At(6), Way = Back.At(9);
			Watch(S);
			S.Zones.clear();
			for (int I = 0; I < 44; ++I) { S.Zones.push_back(Zone(0, Hero + BSVfxMath::Yaw(Way, -46.f + 23.f * (I % 5) + 5.f * (I / 5 % 2)) * (900.0 + 300.0 * (I / 5)), 190, 190, 0, Red, std::min(T / .9f, 1.f), 0, I)); }
			S.Zones.push_back(Zone(0, Hero, 190, 190, 0, Red, std::min(T / .9f, 1.f), 0, 44)); }},
		// Piqué du Volant (0 à 1), puis pendant le vol, puis bélier du Contremaître : corps balayés, bouts ronds
		{"lieu_pique", {.5f, .95f, 1.2f, 2.8f}, [&](FScene& S, float T) {
			if (!bBack) { return; }
			const FVector Hero = Back.At(6), Way = Back.At(9);
			Watch(S);
			S.Zones.clear();
			S.Extra = nullptr;
			if (T > 2.f) { S.Zones.push_back(Zone(3, Hero + Way * 380.0, 700, 238, 0, Red, T - 2.f, 0, 3)); return; }
			S.Extra = [&, T, Hero, Way](FBSVfxMesh& G, FBSVfxMesh&)
			{
				const BSEnemyFx::FView Look{View.At, T, 4.f};
				const FBSVolantTuning Fly;
				const FVector From = Hero + Way * 850.0 + Up * 190.0;
				FBSFloorPatch Patch;
				Patch.Open(Hero, 1400.f, [](const FVector& P, float& Z) { Z = FloorAt(P); return true; });
				BSEnemyFx::AttackZone(G, BSDangerRules::OfDive(From, Hero, Fly), Patch, std::min(T, 1.f), EBSLateKind::Gust, Look, Red);
				if (T < 1.f) { BSEnemyFx::DiveLine(G, From + Up * 45, Hero + Up * 100, T, Look, Red, BSEnemyFx::FDiveLook()); }
				else { BSEnemyFx::DiveStreak(G, From + Up * 45, From + (Hero - From) * 0.5 + Up * 45, 1.f, Look, Red, BSEnemyFx::FDiveLook()); }
			}; }},
		// Zone qui grandit de 1,3 à 5 m : ses dalles gardent leur taille ; à droite, le cône du Tank vu de loin
		{"lieu_grandit", {.1f, .4f, .7f, 1.f}, [&](FScene& S, float T) {
			if (!bBack) { return; }
			const FVector Hero = Back.At(6), Way = Back.At(9), Side = BSVfxMath::Yaw(Way, 90.f);
			Watch(S);
			const float R = 130.f + 370.f * std::min(T, 1.f);
			FBSAaaZoneMark Z = Zone(0, Hero + Way * 620.0, R, R, 0, Red, .85f, 0, 7);
			BSAaaZone::KeepSlabs(Z, S.Zones.empty() ? nullptr : &S.Zones.front());
			S.Zones.clear();
			S.Zones.push_back(Z);
			S.Extra = [&, T, Hero, Way, Side](FBSVfxMesh& G, FBSVfxMesh&)
			{
				FBSFloorPatch Patch;
				Patch.Open(Hero + Way * 1000.0 + Side * 1000.0, 600.f, [](const FVector& P, float& Z) { Z = FloorAt(P); return true; });
				BSEnemyFx::SlamCone(G, Patch, Hero + Way * 1100.0 + Side * 950.0, (Way * -1.0 - Side * 0.4).GetSafeNormal(), 300.f, 45.f, std::min(T, .99f), BSEnemyFx::FView{View.At, T, 4.f}, Red);
			}; }},
		// Flaque d'acide : sans option, puis dans chaque mode daltonien
		{"lieu_flaque", {.5f, .6f, .7f, .8f}, [&](FScene& S, float T) {
			if (!bBack) { return; }
			Watch(S);
			S.Zones.clear();
			BSVfxDanger::Set(FBSDangerPalette(), static_cast<EBSColorblindMode>(static_cast<int>(T * 10.f + .5f) - 5));
			S.Zones.push_back(Zone(0, Back.At(6) + Back.At(9) * 330.0, 250, 250, 0, FLinearColor(.11f, .34f, .03f), .95f, 0, 9));
			S.Zones.back().bPersistent = true; }},
		{"lieu_annonces_foule", {.2f, .5f, .84f, .89f}, [&](FScene& S, float T) {
			if (!bBack) { return; }
			const FVector Hero = Back.At(6), Way = Back.At(9);
			Watch(S);
			S.Zones.clear();
			S.Zones.push_back(Zone(0, Hero + Way * 760.0, 260, 260, 0, Red, std::min(T / .9f, 1.f), 0, 37));
			S.Extra = [&, T, Hero](FBSVfxMesh& G, FBSVfxMesh&)
			{
				const BSEnemyFx::FView Look{View.At, T, 4.f};
				FBSFloorPatch Patch;
				Patch.Open(Hero, 1900.f, [](const FVector& P, float& Z) { Z = FloorAt(P); return true; });
				int Told = 0;
				for (int I = 0; I + 3 < (int)Back.Foes.size() && Told < 12; I += 4)
				{
					const FVector Foe(Back.Foes[I], Back.Foes[I + 1], Back.Foes[I + 2]), To = (Hero - Foe).GetSafeNormal();
					const double Far = (Hero - Foe).Size();
					if (Far > 1500.0 || FVector::DotProduct(Foe - Hero, Back.At(9)) < 0) { continue; }
					const float K = std::min(T / .9f, .99f);
					switch (Told++ % 4)
					{
					case 0: BSEnemyFx::SlamCone(G, Patch, Foe, To, 280.f, 40.f, K, Look, Red); break;
					case 1: BSEnemyFx::AttackZone(G, FBSAttackZone::Arc(Foe, To, 60.f, 330.f, 60.f), Patch, K, EBSLateKind::LongReap, Look, Red); break;
					case 2: BSEnemyFx::AttackZone(G, FBSAttackZone::Strip(Foe, To, 40.f, 420.f, 45.f), Patch, K, EBSLateKind::Gust, Look, Red); break;
					default: BSEnemyFx::DiveLine(G, Foe + Up * 150, Hero + Up * 90, K, Look, Red, BSEnemyFx::FDiveLook());
					}
				}
			}; }},
		// Pièges laissés par les boss (ABSArenaShift), aux places de leurs modèles dans le fond. Repos, annonces, et une attaque d'ennemi à côté
		{"lieu_mue_annonce", {.1f, .5f, .9f, 1.2f}, [&](FScene& S, float T) {
			if (!bBack) { return; }
			Watch(S);
			Traps(S, T < .3f ? 0.f : T < .7f ? .45f : T < 1.f ? .93f : 2.f);
			if (T > .3f && T < 1.f) { S.Zones.push_back(Zone(0, Back.At(6) + Back.At(9) * 640.0 + BSVfxMath::Yaw(Back.At(9), 90.f) * -720.0, 200, 200, 0, Red, T < .7f ? .45f : .93f, 0, 5)); }
			if (T > .3f) { Volts(S, T, T < .7f ? .45f : T < 1.f ? .93f : 2.f); } }},
		{"lieu_mue_coup", {.04f, .12f, .3f, .42f, .46f, .5f, .54f}, [&](FScene& S, float T) {
			if (!bBack) { return; }
			Watch(S);
			Traps(S, 1.f + T);
			if (T <= Dt * 1.01f) { BSVfxRecipes::TrapSlam(S.Sim, C, Chalk, TrapAt(6.23, -1.02), 200.f); }
			Volts(S, T, 2.f); }},
		// Prise : le marteau achève un ennemi poussé dessous ; puis trois d'un coup dans la fosse
		{"lieu_mue_prise", {.06f, .14f, .26f, .56f, .64f, .76f}, [&](FScene& S, float T) {
			if (!bBack) { return; }
			Watch(S);
			Traps(S, 1.f + T);
			if (T <= Dt * 1.01f) { BSVfxRecipes::TrapSlam(S.Sim, C, Chalk, TrapAt(6.23, -1.02), 200.f); BSVfxRecipes::TrapCatch(S.Sim, C, Chalk, TrapAt(6.23, -1.6), 1); }
			if (std::fabs(T - .5f) <= Dt * .5f) { BSVfxRecipes::TrapCatch(S.Sim, C, Chalk, TrapAt(5.6, 4.3), 3); } }},
		// Le sol se fend sous un marteau qui sort
		{"lieu_mue_sortie", {.2f, .5f, .8f, .95f}, [&](FScene& S, float T) {
			if (!bBack) { return; }
			Watch(S);
			S.Zones.clear();
			FBSAaaZoneMark Z = Zone(0, TrapAt(7.5, -4.5), 170, 170, 0, Chalk, T, 0, 61);
			Z.Share = .75f;
			Z.bDormant = true;
			Z.Glow = TrapGlow;
			S.Zones.push_back(Z);
			S.bSoot = false;
			if (T <= Dt * 1.01f) { BSVfxRecipes::CorpseFall(S.Sim, C, TrapAt(7.5, -4.5), .55f, 1.2f, false); } }},
		// Une fissure et un piqué annoncés dans la même foule : lames et objets du héros baissent tout autour
		{"melee_fissure_pique", {.5f, .6f, .72f, 1.f}, [&](FScene& S, float T) {
			if (!bBack) { return; }
			const FVector Hero = Back.At(6), Way = Back.At(9), Side(-Way.Y, Way.X, 0);
			Watch(S);
			S.Zones.clear();
			FBSFissure Crack = FBSFissure::Make(FBSFissureurTuning(), Hero + Way * 400.0 + Side * 300.0, Way * -1.0 - Side * 0.3);
			Crack.Age = T;
			const FBSFloorPatch Ground;
			const BSEnemyFx::FView Look{View.At, T, C.Budget.EnergyRef};
			BSEnemyFx::FFissureLook Lava;
			Lava.Omen = Lava.Molten = FLinearColor(.687f, .051f, .003f);
			Lava.Hot = FLinearColor(1.f, .254f, .023f);
			const FVector Wing = Hero + Way * 820.0 - Side * 640.0 + Up * 330.0;
			S.Extra = [=](FBSVfxMesh& G, FBSVfxMesh& Solid) {
				FBSVfxMesh Smoke;
				BSEnemyFx::Fissure(G, Smoke, Crack, Ground, 3, Look, Lava);
				BSEnemyFx::FFissureLook Stone = Lava;
				Stone.Rock = FLinearColor(.06f, .065f, .078f); // la dalle de cette cour
				BSEnemyFx::FissureSlabs(&Solid, &G, Crack, Ground, 3, Look.Ref, Stone);
				if (T < .85f) { BSEnemyFx::DiveLine(G, Wing, Hero + Up * 60, T / .85f, Look, FLinearColor(.745f, .033f, .014f), BSEnemyFx::FDiveLook()); } };
			S.Sim.SetBladeCalm(std::min(T * 6.f, 1.f));
			S.Sim.SetDangers([Crack](const FVector& P) { return Crack.Contains(P, 9999.f) ? 0.f : std::max((float)(P - Crack.Origin - Crack.Dir * (Crack.LengthCm * .5)).Size() - Crack.LengthCm * .5f, 0.f); });
			if (std::fabs(T - .45f) < Dt * .5f) { BSVfxRecipes::FantassinFinisher(S.Sim, C, Hero, Way, 320.f); BSVfxRecipes::ItemBurst(S.Sim, C, Hero + Way * 420.0 - Side * 140.0, 150.f, FLinearColor(.45f, .5f, .5f), 1.f); } },
			FVector(-560, 60, 330), FVector(250, 0, 90), 51.f},
		{"equipes_debordement", {.03f, .06f, .1f, .13f}, [&](FScene& S, float) {
			S.bTeams = true;
			S.Actors = [&] {
				const FLinearColor Cloth(.10f, .11f, .13f);
				for (int I = 0; I < 30; ++I) { const FVector Q(420 + 190 * (I / 6), -620 + 230 * (I % 6) + 70 * (I / 6 % 2), 0); Body(Q, EnemyShape, Flesh); }
				Box(FVector(560, -330, 0), 40, 130, 0, 120, FLinearColor(.07f, .068f, .065f));
				Body(FVector(330, -210, 0), HeroShape, Cloth, {}, &AllyOwn);
				Body(FVector(520, 150, 0), HeroShape, Cloth, {}, &FoeOwn);
				Body(FVector(690, -330, 0), HeroShape, Cloth, {}, &FoeOwn);
				Box(FVector(250, 260, 0), 9, 9, 0, 150, BSVfxMath::HexToLinear(TEXT("#FFC94D"), Teal)); }; }, FVector(-430, 60, 260), FVector(300, 0, 90)}, // or d'un butin, pour comparer
		{"equipes_loin_puis_brume", {.03f, .06f, .1f, .13f}, [&](FScene& S, float T) {
			S.bTeams = true;
			S.FogK = T > .08f ? .25f : 1.f; // team_outline.fog_share
			const float Far = std::fmod(T, .07f) < .045f ? 2100.f : 2600.f;
			S.Actors = [&, Far] {
				const FLinearColor Cloth(.10f, .11f, .13f);
				for (int I = 0; I < 30; ++I) { const FVector Q(Far + 160 + 190 * (I / 6), -620 + 230 * (I % 6) + 70 * (I / 6 % 2), 0); Body(Q, EnemyShape, Flesh); }
				Body(FVector(Far, -210, 0), HeroShape, Cloth, {}, &AllyOwn);
				Body(FVector(Far, 150, 0), HeroShape, Cloth, {}, &FoeOwn);
				Box(FVector(Far, 330, 0), 9, 9, 0, 150, BSVfxMath::HexToLinear(TEXT("#FFC94D"), Teal)); }; }, FVector(-430, 60, 260), FVector(300, 0, 90)},
	};
	Fx = &C;
	const int Shard = Argc > 3 ? std::atoi(Argv[3]) : 0, ShardCount = Argc > 4 ? std::atoi(Argv[4]) : 1;
	for (int Index = 0; Index < (int)Shots.size(); ++Index)
	{
		const FShot& Sh = Shots[Index];
		if (Index % ShardCount != Shard || (!Only.empty() && Sh.Name.find(Only) == std::string::npos)) { continue; }
		const std::string File = Out + "/" + (Index < 10 ? "0" : "") + std::to_string(Index) + "_" + Sh.Name + "_";
		FScene S;
		S.Sim.Budget = C.Budget;
		S.Flip.Config = FlipCfg;
		S.Laser.Config = BeamCfg;
		S.Air = AirCfg;
		S.Scars.Config = C.Scars;
		View = FBSAaaView::LookAt(Sh.Eye, Sh.Aim);
		Focal = (W * 0.5f) / std::tan((Sh.Name.compare(0, 5, "lieu_") == 0 ? 51.f : Sh.HalfFov) * Pi / 180.f);
		size_t Next = 0;
		for (int I = 1; Next < Sh.Times.size(); ++I)
		{
			TimeS = I * Dt;
			S.Sim.BeginFrame();
			Sh.Each(S, TimeS);
			S.Sim.Step(Dt);
			S.Flip.Step(Dt);
			S.Air.Step(Dt);
			S.Scars.Step(Dt);
			Follow(S);
			if (TimeS + 0.001f >= Sh.Times[Next]) { Render(S, (File + std::to_string(Next) + ".raw").c_str()); ++Next; }
		}
	}
	return 0;
}
