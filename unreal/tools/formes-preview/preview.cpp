// Aperçu des formes de transformation : le vrai code (Vfx/BSBuildForms, recettes de Vfx/) posé sur les fonds de plaques.py, avec
// leur profondeur. Mêmes formules que M_VfxGlow, M_VfxDust et M_VfxSolid (vfx-preview/preview.cpp). Ce n'est PAS une capture Unreal.
// Scène, une ligne par ordre : voir scenes.py. Compilé et lancé par preview.sh.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include "BSFormTestData.h"
#include "Items/BSItemCueFx.h"
#include "Vfx/BSAaaExtra.h"
#include "Vfx/BSVfxRecipes.h"

namespace
{
	int W = 960, H = 540;
	struct Px { float R = 0, G = 0, B = 0; };
	std::vector<Px> Img;
	std::vector<float> Depth;
	FVector Cam, Fwd, Right, Up;
	float Focal = 0.f, TimeS = 0.f, GainK = 8.f, Sun = 1.f;
	std::vector<FBSVfxLight> Lights;

	float Fract(float X) { return X - std::floor(X); }
	float Rnd(float X, float Y) { return Fract(std::sin(X * 12.9898f + Y * 78.233f) * 43758.5453f); }
	float Value(float X, float Y)
	{
		const float Ix = std::floor(X), Iy = std::floor(Y);
		float Fx = X - Ix, Fy = Y - Iy;
		Fx = Fx * Fx * (3 - 2 * Fx);
		Fy = Fy * Fy * (3 - 2 * Fy);
		const float A = Rnd(Ix, Iy), B = Rnd(Ix + 1, Iy), C = Rnd(Ix, Iy + 1), D = Rnd(Ix + 1, Iy + 1);
		return (A + (B - A) * Fx) + ((C + (D - C) * Fx) - (A + (B - A) * Fx)) * Fy;
	}
	float Fbm(float X, float Y) { return 0.65f * Value(X, Y) + 0.35f * Value(X * 2.3f + 5.1f, Y * 2.3f + 1.7f); }
	float Sat(float X) { return X < 0 ? 0 : X > 1 ? 1 : X; }
	float Smooth(float A, float B, float X) { const float T = Sat((X - A) / (B - A)); return T * T * (3 - 2 * T); }

	struct V { FVector P; FLinearColor C; float U = 0, T = 0; };
	enum EMode { Solid, Glow, Dust };

	Px Lit(const FVector& P, const FVector& N, const FLinearColor& Base)
	{
		const FVector Key = FVector(-0.35, 0.45, 0.8).GetSafeNormal();
		const float K = (0.3f + 0.95f * Sat(static_cast<float>(FVector::DotProduct(N, Key)))) * Sun;
		Px O{Base.R * K, Base.G * K, Base.B * K};
		for (const FBSVfxLight& L : Lights)
		{
			const float E = L.Now();
			const FVector To = L.At - P;
			const float D = static_cast<float>(To.Size());
			if (E <= 0 || D > L.RangeCm || D < 0.1f) { continue; }
			const float Fall = (1 - D / L.RangeCm) * (1 - D / L.RangeCm) * (0.25f + 0.75f * Sat(static_cast<float>(FVector::DotProduct(N, To / D)))) * E * 1.4f;
			O.R += Base.R * L.Color.R * Fall; O.G += Base.G * L.Color.G * Fall; O.B += Base.B * L.Color.B * Fall;
		}
		return O;
	}

	void Tri(const V& A, const V& B, const V& C, EMode Mode)
	{
		const V In[3] = {A, B, C};
		float Z[3], X[3], Y[3];
		for (int I = 0; I < 3; ++I)
		{
			const FVector D = In[I].P - Cam;
			Z[I] = static_cast<float>(FVector::DotProduct(D, Fwd));
			if (Z[I] < 15.f) { return; }
			X[I] = W * 0.5f + Focal * static_cast<float>(FVector::DotProduct(D, Right)) / Z[I];
			Y[I] = H * 0.5f - Focal * static_cast<float>(FVector::DotProduct(D, Up)) / Z[I];
		}
		const float Area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
		if (std::fabs(Area) < 1e-6f) { return; }
		const int X0 = std::max(0, static_cast<int>(std::floor(std::min({X[0], X[1], X[2]})))), X1 = std::min(W - 1, static_cast<int>(std::ceil(std::max({X[0], X[1], X[2]}))));
		const int Y0 = std::max(0, static_cast<int>(std::floor(std::min({Y[0], Y[1], Y[2]})))), Y1 = std::min(H - 1, static_cast<int>(std::ceil(std::max({Y[0], Y[1], Y[2]}))));
		FVector N = FVector::CrossProduct(In[1].P - In[0].P, In[2].P - In[0].P).GetSafeNormal();
		if (FVector::DotProduct(N, Cam - In[0].P) < 0) { N = N * -1.0; }
		for (int Yy = Y0; Yy <= Y1; ++Yy)
		{
			for (int Xx = X0; Xx <= X1; ++Xx)
			{
				float Cover = 0, W0 = 0, W1 = 0, W2 = 0;
				for (int S = 0; S < 16; ++S)
				{
					const float Sx = Xx + 0.125f + 0.25f * (S & 3), Sy = Yy + 0.125f + 0.25f * (S >> 2);
					const float B1 = ((Sx - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Sy - Y[0])) / Area;
					const float B2 = ((X[1] - X[0]) * (Sy - Y[0]) - (Sx - X[0]) * (Y[1] - Y[0])) / Area;
					const float B0 = 1 - B1 - B2;
					if (B0 >= 0 && B1 >= 0 && B2 >= 0) { Cover += 0.0625f; W0 += B0; W1 += B1; W2 += B2; }
				}
				if (Cover <= 0) { continue; }
				const float K = 0.0625f / Cover;
				W0 *= K; W1 *= K; W2 *= K;
				const float Dz = 1 / (W0 / Z[0] + W1 / Z[1] + W2 / Z[2]);
				float& Dp = Depth[static_cast<size_t>(Yy * W + Xx)];
				if (Dz > Dp + 0.5f) { continue; }
				const float P0 = W0 / Z[0] * Dz, P1 = W1 / Z[1] * Dz, P2 = W2 / Z[2] * Dz;
				const FLinearColor Co(P0 * A.C.R + P1 * B.C.R + P2 * C.C.R, P0 * A.C.G + P1 * B.C.G + P2 * C.C.G, P0 * A.C.B + P1 * B.C.B + P2 * C.C.B, P0 * A.C.A + P1 * B.C.A + P2 * C.C.A);
				const float U = P0 * A.U + P1 * B.U + P2 * C.U, T = P0 * A.T + P1 * B.T + P2 * C.T;
				const FVector P = In[0].P * P0 + In[1].P * P1 + In[2].P * P2;
				Px& O = Img[static_cast<size_t>(Yy * W + Xx)];
				if (Mode == Solid)
				{
					const Px L = Lit(P, N, Co);
					if (Cover > 0.4f) { Dp = Dz; }
					O.R += (L.R - O.R) * Cover; O.G += (L.G - O.G) * Cover; O.B += (L.B - O.B) * Cover;
				}
				else if (Mode == Glow)
				{
					float M = 1;
					if (T >= 0)
					{
						const float Cell = std::floor(T / 10), Vv = T - Cell * 10;
						const float Nn = Fbm(U * 1.7f + Cell * 7.3f, Vv * 5.f - TimeS * 3.2f + Cell * 3.1f);
						M = Smooth(0.f, 0.4f, (1 - std::fabs(U)) + (Nn - 0.5f) * 1.1f) * (0.35f + 1.1f * Smooth(0.25f, 0.75f, Nn));
					}
					const float E = Co.A * GainK * M * Cover * (0.35f + 0.65f * Sat((Dp - Dz) / 12.f));
					O.R += Co.R * E; O.G += Co.G * E; O.B += Co.B * E;
				}
				else
				{
					const float Cell = std::floor(T / 10);
					const float Pu = U * 2 - 1, Pv = (T - Cell * 10) * 2 - 1;
					const float Nn = Fbm(Pu * 1.6f + Cell * 5.7f, Pv * 1.6f + Cell * 2.9f + TimeS * 0.25f);
					const float R = std::sqrt(Pu * Pu + Pv * Pv);
					const float Mask = Smooth(0.f, 0.75f, 1 - R + (Nn - 0.5f) * 0.9f) * (1.f - Smooth(0.8f, 1.f, R)) * (0.55f + 0.7f * Nn);
					const float Al = Sat(Co.A * Mask * Sat((Dp - Dz) / 45.f)) * Cover;
					const Px L = Lit(P, FVector(0, 0, 1), Co);
					O.R += (L.R - O.R) * Al; O.G += (L.G - O.G) * Al; O.B += (L.B - O.B) * Al;
				}
			}
		}
	}

	void DrawMesh(const FBSVfxMesh& M, EMode Mode)
	{
		for (int I = 0; I + 2 < M.Triangles.Num(); I += 3)
		{
			V T[3];
			for (int K = 0; K < 3; ++K)
			{
				const int J = M.Triangles[I + K];
				T[K] = V{M.Vertices[J], M.Colors[J], static_cast<float>(M.UVs[J].X), static_cast<float>(M.UVs[J].Y)};
			}
			Tri(T[0], T[1], T[2], Mode);
		}
	}

	template <typename T>
	bool ReadAll(const std::string& Path, std::vector<T>& Out)
	{
		FILE* F = std::fopen(Path.c_str(), "rb");
		if (!F) { return false; }
		const size_t N = std::fread(Out.data(), sizeof(T), Out.size(), F);
		std::fclose(F);
		return N == Out.size();
	}
	FVector Vec(std::istringstream& In) { double X = 0, Y = 0, Z = 0; In >> X >> Y >> Z; return FVector(X, Y, Z); }
}

int main(int Argc, char** Argv)
{
	if (Argc < 3) { return 2; }
	FBSVfxSources Src;
	FBSVfxConfig C;
	TArray<FString> E;
	FBSFlatJson Shapes;
	FBSFormBook Book;
	if (!BSVfxTestData::LoadAll(Src) || !C.Load(Src, E) || !BSFormTestData::Load(Shapes) || !Book.Load(Shapes, E))
	{
		for (const FString& S : E) { std::printf("%s\n", *S); }
		std::printf("données illisibles\n");
		return 1;
	}
	GainK = C.Gain;
	FBSVfxSim Sim;
	FBSFormShow Show;
	std::string Hero = "fantassin";
	std::vector<TArray<FBSFormHold>> Holds(8);
	std::ifstream In(Argv[1]);
	std::string Line;
	const std::string Out = Argv[2];
	const auto Start = [&]
	{
		Sim = FBSVfxSim();
		Sim.Budget = C.Budget;
		Sim.FloorZ = 0.f;
		Show = FBSFormShow();
		TimeS = 0.f;
		for (auto& H : Holds) { H.Reset(); }
	};
	Start();
	while (std::getline(In, Line))
	{
		std::istringstream S(Line);
		std::string Word;
		S >> Word;
		if (Word == "taille") { S >> W >> H; }
		else if (Word == "scene") { Start(); S >> Hero; }
		else if (Word == "forme")
		{
			std::string Id, Hex;
			S >> Id >> Hex;
			const FBSFormDef* D = Book.Find(FString(Id.c_str()));
			if (!D) { std::printf("forme inconnue : %s\n", Id.c_str()); return 1; }
			Show.Wear(*D, BSBuildForms::PaletteOf(*D, C, FString(Hero.c_str()), BSVfxMath::HexToLinear(FString(Hex.c_str()), FLinearColor(1, 1, 1))));
		}
		else if (Word == "tenir") // tenir <forme> <n> puis n fois : départ, le long, travers, échelle, face à l'œil
		{
			int F = 0, N = 0;
			S >> F >> N;
			TArray<FBSFormHold> L;
			for (int I = 0; I < N; ++I)
			{
				FBSFormHold Q;
				int Face = 0;
				Q.At = Vec(S); Q.Along = Vec(S); Q.Side = Vec(S);
				S >> Q.Scale >> Face;
				Q.bFaceEye = Face != 0;
				L.Add(Q);
			}
			if (F < Show.Num()) { Show.Place(F, L); }
		}
		else if (Word == "forge") { for (int I = 0; I < Show.Num(); ++I) { TArray<FBSFormHold> L; FBSFormHold Q; Q.At = Vec(S); Q.Along = Vec(S); L.Add(Q); BSBuildForms::Forge(Sim, C, L, Show.Colors(I)); } }
		else if (Word == "coup")
		{
			FBSFormSwing K;
			int Fin = 0, Base = 0;
			K.Center = Vec(S); K.Dir = Vec(S);
			S >> K.ReachCm >> K.HalfDeg >> K.Side >> K.TiltDeg >> Fin >> Base;
			K.bFinisher = Fin != 0;
			const bool bTaken = Show.Swing(K);
			const FVector Feet(K.Center.X, K.Center.Y, 0);
			if (Hero == "fantassin")
			{
				if (!bTaken) { BSAaaRecipes::SwordArc(Sim, C, K.Center, K.Dir, K.ReachCm, K.HalfDeg, K.Side, K.TiltDeg, K.bFinisher, BSVfxMath::HexToLinear(TEXT("#40F2D9"), FLinearColor(0, 1, 1))); }
				if (K.bFinisher) { BSVfxRecipes::FantassinFinisher(Sim, C, Feet, K.Dir, K.ReachCm); }
			}
			else if (Hero == "severe") { BSVfxRecipes::SevereCast(Sim, C, Feet, K.Dir, K.bFinisher); }
			else if (Hero == "breche") { BSVfxRecipes::BrecheSwing(Sim, C, Feet, K.Dir, Base); }
			else { BSVfxRecipes::DemainKick(Sim, C, Feet, K.Dir, Base, K.bFinisher); }
		}
		else if (Word == "geste") // geste <id> <line|burst|ready> départ arrivée rayon (m)
		{
			std::string Id, Shape;
			S >> Id >> Shape;
			FBSItemCue Q;
			Q.Effect = Id.c_str();
			Q.Shape = Shape == "burst" ? EBSItemCue::Burst : Shape == "ready" ? EBSItemCue::Ready : EBSItemCue::Line;
			Q.From = Vec(S); Q.To = Vec(S);
			S >> Q.Radius;
			FVector A, B;
			int32 Form = 0;
			if (Show.Cue(Q, A, B, Form)) { BSBuildForms::Trail(Sim, C, A, B, Show.Colors(Form)); }
			else { BSItemCueFx::Play(Sim, C, Q); }
		}
		else if (Word == "avance")
		{
			float Dt = 0;
			S >> Dt;
			for (int I = 0; I < static_cast<int>(std::lround(Dt * 60.f)); ++I)
			{
				Sim.BeginFrame();
				Sim.Step(1.f / 60.f);
				Show.Tick(1.f / 60.f);
				TimeS += 1.f / 60.f;
			}
		}
		else if (Word == "image") // image <nom> <fond> caméra de, vers, fov, soleil
		{
			std::string Name, Plate;
			float Fov = 102.f;
			S >> Name >> Plate;
			Cam = Vec(S);
			const FVector At = Vec(S);
			S >> Fov >> Sun;
			Fwd = (At - Cam).GetSafeNormal();
			Right = FVector::CrossProduct(FVector(0, 0, 1), Fwd).GetSafeNormal();
			Up = FVector::CrossProduct(Fwd, Right);
			Focal = (W * 0.5f) / std::tan(Fov * 0.5f * 3.14159265f / 180.f);
			Img.assign(static_cast<size_t>(W * H), Px());
			Depth.assign(static_cast<size_t>(W * H), 1.0e9f);
			if (!ReadAll(Plate + ".rgb", Img) || !ReadAll(Plate + ".z", Depth)) { std::printf("fond manquant : %s\n", Plate.c_str()); return 1; }
			Lights.clear();
			TArray<FBSVfxLight> Zones;
			Sim.ZoneLights(Zones);
			for (const FBSVfxLight& L : Sim.GetLights()) { Lights.push_back(L); }
			for (FBSVfxLight L : Zones) { L.Age = 0.0001f; L.Rise = 0.f; Lights.push_back(L); }
			FBSVfxMesh G, D, So, Slabs;
			G.Stone = &Slabs;
			Sim.Build(Cam, G, D, So);
			const int Before = G.Vertices.Num() + So.Vertices.Num();
			Show.Draw(Cam, C.Budget.EnergyRef, 0.f, true, G, So);
			// Les lampes brèves éclairent aussi le fond
			for (size_t I = 0; I < Img.size(); ++I)
			{
				if (Depth[I] > 9000.f || Lights.empty()) { continue; }
				const float X = (static_cast<float>(static_cast<int>(I) % W) + 0.5f - W * 0.5f) / Focal, Y = (H * 0.5f - static_cast<float>(static_cast<int>(I) / W) - 0.5f) / Focal;
				const FVector P = Cam + (Fwd + Right * static_cast<double>(X) + Up * static_cast<double>(Y)) * static_cast<double>(Depth[I]);
				for (const FBSVfxLight& L : Lights)
				{
					const float Far = static_cast<float>((L.At - P).Size());
					if (Far > L.RangeCm) { continue; }
					const float K = (1 - Far / L.RangeCm) * (1 - Far / L.RangeCm) * L.Now() * 0.07f;
					Img[I].R += L.Color.R * K; Img[I].G += L.Color.G * K; Img[I].B += L.Color.B * K;
				}
			}
			DrawMesh(So, Solid);
			DrawMesh(Slabs, Solid);
			DrawMesh(D, Dust);
			DrawMesh(G, Glow);
			std::printf("%s : %d sommets de forme\n", Name.c_str(), G.Vertices.Num() + So.Vertices.Num() - Before);
			if (FILE* F = std::fopen((Out + "/" + Name + ".raw").c_str(), "wb"))
			{
				std::fwrite(Img.data(), sizeof(Px), Img.size(), F);
				std::fclose(F);
			}
		}
	}
	return 0;
}
