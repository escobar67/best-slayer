// Aperçu cloud des effets de Vfx/ : joue les vraies recettes et dessine leurs maillages avec un petit rendu logiciel
// (même calcul que les matériaux de setup_vfx_materials.py, éclairage et bloom approchés). Ce n'est PAS une capture Unreal.
// Compilé et lancé par preview.sh.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>
#include "Hero/Breche/BSBrecheKit.h"
#include "Hub/BSHubWaveFx.h"
#include "BSVfxTestData.h"
#include "Items/BSItemCueFx.h"
#include "Presentation/BSArrivalFx.h"
#include "Presentation/BSRemains.h"
#include "Presentation/BSBossArrival.h"
#include "Presentation/BSEndShot.h"
#include "Presentation/BSForgeDoorModel.h"
#include "Vfx/BSAaaRift.h"
#include "Vfx/BSDemainFx.h"
#include "Vfx/BSHubPortal.h"
#include "Vfx/BSVfxRecipes.h"

using namespace BSVfxRecipes;

namespace
{
	const int W = 960, H = 540;
	FBSItemCue ItemCue(const TCHAR* Effect, EBSItemCue Shape, const FVector& From, const FVector& To, float Radius)
	{
		FBSItemCue Q;
		Q.Effect = Effect;
		Q.Shape = Shape;
		Q.From = From;
		Q.To = To;
		Q.Radius = Radius;
		return Q;
	}
	struct Px { float R = 0, G = 0, B = 0; };
	std::vector<Px> Img;
	std::vector<float> Depth;
	FVector Cam(-560, 60, 330), Fwd, Right, Up;
	float Focal = 0.f;
	float Fov = 80.f;
	float TimeS = 0.f;
	float GainK = 8.f;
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

	void Look(const FVector& At)
	{
		Fwd = (At - Cam).GetSafeNormal();
		Right = FVector::CrossProduct(FVector(0, 0, 1), Fwd).GetSafeNormal();
		Up = FVector::CrossProduct(Fwd, Right);
		Focal = (W * 0.5f) / std::tan(Fov * 0.5f * 3.14159f / 180.f);
	}

	struct V { FVector P; FLinearColor C; float U = 0, T = 0; };

	Px Lit(const FVector& P, const FVector& N, const FLinearColor& Base)
	{
		const FVector Sun = FVector(-0.35, -0.5, 0.8).GetSafeNormal();
		const float K = 0.35f + 0.9f * Sat(static_cast<float>(FVector::DotProduct(N, Sun)));
		Px O{Base.R * K, Base.G * K, Base.B * K};
		for (const FBSVfxLight& L : Lights)
		{
			const float E = L.Now();
			const FVector To = L.At - P;
			const float D = static_cast<float>(To.Size());
			if (E <= 0 || D > L.RangeCm || D < 0.1f) { continue; }
			const float Fall = (1 - D / L.RangeCm) * (1 - D / L.RangeCm) * (0.25f + 0.75f * Sat(static_cast<float>(FVector::DotProduct(N, To / D)))) * E * 1.4f;
			O.R += Base.R * L.Color.R * Fall;
			O.G += Base.G * L.Color.G * Fall;
			O.B += Base.B * L.Color.B * Fall;
		}
		return O;
	}

	enum EMode { Solid, Glow, Dust };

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
		const int X0 = std::max(0, static_cast<int>(std::floor(std::min({X[0], X[1], X[2]}))));
		const int X1 = std::min(W - 1, static_cast<int>(std::ceil(std::max({X[0], X[1], X[2]}))));
		const int Y0 = std::max(0, static_cast<int>(std::floor(std::min({Y[0], Y[1], Y[2]}))));
		const int Y1 = std::min(H - 1, static_cast<int>(std::ceil(std::max({Y[0], Y[1], Y[2]}))));
		FVector N = FVector::CrossProduct(In[1].P - In[0].P, In[2].P - In[0].P).GetSafeNormal();
		if (FVector::DotProduct(N, Cam - In[0].P) < 0) { N = N * -1.0; }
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
				W0 *= K; W1 *= K; W2 *= K;
				const float Dz = 1 / (W0 / Z[0] + W1 / Z[1] + W2 / Z[2]);
				float& Dp = Depth[Yy * W + Xx];
				if (Dz > Dp) { continue; }
				const float P0 = W0 / Z[0] * Dz, P1 = W1 / Z[1] * Dz, P2 = W2 / Z[2] * Dz;
				const FLinearColor Co(P0 * A.C.R + P1 * B.C.R + P2 * C.C.R, P0 * A.C.G + P1 * B.C.G + P2 * C.C.G,
					P0 * A.C.B + P1 * B.C.B + P2 * C.C.B, P0 * A.C.A + P1 * B.C.A + P2 * C.C.A);
				const float U = P0 * A.U + P1 * B.U + P2 * C.U, T = P0 * A.T + P1 * B.T + P2 * C.T;
				const FVector P = In[0].P * P0 + In[1].P * P1 + In[2].P * P2;
				Px& O = Img[Yy * W + Xx];
				if (Mode == Solid)
				{
					const Px L = Lit(P, N, Co);
					if (Cover > 0.2f) { Dp = Dz; }
					O.R += (L.R - O.R) * Cover; O.G += (L.G - O.G) * Cover; O.B += (L.B - O.B) * Cover;
				}
				else if (Mode == Glow)
				{
					// = GLOW_CODE de setup_vfx_materials.py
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
					// = DUST_CODE de setup_vfx_materials.py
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

	void Box(const FVector& C, float Sx, float Sy, float Z0, float Z1, const FLinearColor& Col)
	{
		FVector P[8];
		for (int I = 0; I < 8; ++I) { P[I] = FVector(C.X + ((I & 1) ? Sx : -Sx), C.Y + ((I & 2) ? Sy : -Sy), C.Z + ((I & 4) ? Z1 : Z0)); }
		const int F[6][4] = {{0, 1, 3, 2}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5}};
		for (const auto& Q : F)
		{
			const V A{P[Q[0]], Col}, B{P[Q[1]], Col}, D{P[Q[2]], Col}, E{P[Q[3]], Col};
			Tri(A, B, D, Solid);
			Tri(A, D, E, Solid);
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

	/** Boîtes ajoutées par la planche en cours (morceaux, corps d'un boss). */
	std::function<void()> Props;
	/** Pieds du héros témoin : une ruée le déplace. */
	FVector HeroAt(0, 0, 0);
	/** Lévitation du mannequin (cm). */
	float BodyLift = 0.f;

	/** Dalles brisées : la part incandescente (A) approche M_VfxSlab ; la vraie matière est dans aaa-preview. */
	void DrawSlabs(FBSVfxMesh M)
	{
		for (FLinearColor& Q : M.Colors) { const float K = 1.f + 7.f * Q.A * Q.A; Q = FLinearColor(Q.R * K, Q.G * K, Q.B * K, 1.f); }
		DrawMesh(M, Solid);
	}

	void Render(const FBSVfxSim& S, const char* Path, const std::function<void(FBSVfxMesh&, FBSVfxMesh&)>& Draw)
	{
		Img.assign(W * H, Px{0.02f, 0.022f, 0.03f});
		Depth.assign(W * H, 1.0e9f);
		Lights.clear();
		TArray<FBSVfxLight> Zones;
		S.ZoneLights(Zones);
		for (const FBSVfxLight& L : S.GetLights()) { Lights.push_back(L); }
		for (FBSVfxLight L : Zones) { L.Age = 0.0001f; L.Rise = 0.f; Lights.push_back(L); }
		// Sol de dalles sombres de 2 m, assombri par les marques d'impact
		for (int Yi = -12; Yi < 12; ++Yi)
		{
			for (int Xi = -4; Xi < 20; ++Xi)
			{
				for (int Sub = 0; Sub < 16; ++Sub)
				{
					const float X0 = Xi * 100.f + (Sub % 4) * 25.f, Y0 = Yi * 100.f + (Sub / 4) * 25.f;
					const bool bJoint = (Xi % 2 == 0 && Sub % 4 == 0) || (Yi % 2 == 0 && Sub / 4 == 0);
					const float Tone = 0.055f + 0.02f * Rnd(std::floor(Xi / 2.f), std::floor(Yi / 2.f)) - (bJoint ? 0.02f : 0.f);
					FLinearColor C(Tone, Tone * 0.97f, Tone * 0.95f);
					for (const FBSVfxCrater& K : S.GetCraters())
					{
						const float D = static_cast<float>((FVector(X0 + 12, Y0 + 12, 0) - FVector(K.At.X, K.At.Y, 0)).Size()) / K.Radius();
						const float M = (1.f - Smooth(0.35f, 0.95f, D + (Fbm(X0 * 0.02f, Y0 * 0.02f) - 0.5f) * 0.7f)) * K.Opacity();
						C.R += (K.Color.R - C.R) * M; C.G += (K.Color.G - C.G) * M; C.B += (K.Color.B - C.B) * M;
					}
					const V A{FVector(X0, Y0, 0), C}, B{FVector(X0 + 25, Y0, 0), C}, D{FVector(X0 + 25, Y0 + 25, 0), C}, E{FVector(X0, Y0 + 25, 0), C};
					Tri(A, B, D, Solid);
					Tri(A, D, E, Solid);
				}
			}
		}
		// Mannequin de 1,80 m à l'origine : l'échelle du héros
		const FLinearColor Body(0.12f, 0.14f, 0.17f);
		Box(HeroAt, 14, 22, BodyLift, BodyLift + 90, Body);
		Box(HeroAt, 16, 28, BodyLift + 90, BodyLift + 150, Body);
		Box(HeroAt, 12, 12, BodyLift + 152, BodyLift + 180, Body);
		if (Props) { Props(); }
		FBSVfxMesh G, D, So, Slabs;
		G.Stone = &Slabs;
		S.Build(Cam, G, D, So);
		if (Draw) { Draw(G, D); }
		DrawMesh(So, Solid);
		DrawSlabs(Slabs);
		DrawMesh(D, Dust);
		DrawMesh(G, Glow);
		if (FILE* F = std::fopen(Path, "wb"))
		{
			std::fwrite(Img.data(), sizeof(Px), Img.size(), F);
			std::fclose(F);
		}
	}
}

int main(int Argc, char** Argv)
{
	const std::string Out = Argc > 1 ? Argv[1] : ".";
	const std::string Only = Argc > 2 ? Argv[2] : "";
	FBSVfxSources Src;
	FBSVfxConfig C;
	TArray<FString> E;
	if (!BSVfxTestData::LoadAll(Src) || (Src.Feedback = FBSFlatJson(), !BSVfxTestData::Load(TEXT("feedback_regle.json"), Src.Feedback)) || !C.Load(Src, E))
	{
		std::printf("données illisibles\n");
		return 1;
	}
	GainK = C.Gain;
	const FBSVfxSignature L = C.SignatureOf(TEXT("contremaitre"));
	const FVector F(1, 0, 0), Z0(0, 0, 0), Boss(420, 0, 0);
	float Drip = 0.f;
	struct Shot
	{
		std::string Name;
		std::vector<float> Times;
		std::function<void(FBSVfxSim&)> Go;
		std::function<void(FBSVfxSim&, float)> Each;
		/** Décor de lumière redessiné à chaque image. */
		std::function<void(FBSVfxMesh&, FBSVfxMesh&)> Draw = {};
		/** Caméra propre à la planche. */
		bool bFar = false;
		FVector From = FVector(0, 0, 0), To = FVector(0, 0, 0);
	};
	FBSFlatJson Bosses;
	BSVfxTestData::Load(TEXT("bosses_regle.json"), Bosses);
	FBSVfxSheet ToadCfg, ScrapCfg;
	ToadCfg.Take(Bosses, TEXT("mere_crachat.model.shatter"), TEXT("ventre"));
	ScrapCfg.Take(Bosses, TEXT("grand_recycleur.model.shatter"), TEXT("ferraille"));
	FBSVfxSheet RiftCfg, LeapCfg, DoorCfg, RisenCfg;
	FBSFlatJson Feel;
	BSVfxTestData::Load(TEXT("feedback_regle.json"), Feel);
	RisenCfg.Take(Feel, TEXT("boss_arrival"), TEXT("sortie"));
	RiftCfg.Take(Bosses, TEXT("astrarique.arrival"), TEXT("faille"));
	LeapCfg.Take(Bosses, TEXT("mere_crachat.arrival"), TEXT("saut"));
	DoorCfg.Take(Bosses, TEXT("contremaitre.arrival.door"), TEXT("porte"));
	const FVector RiftAt(1500, 0, 0);
	const FBSDoorFrame DoorAt{FVector(1300, 0, 0), FVector(-1, 0, 0)};
	FBSForgeDoorModel DoorModel;
	DoorModel.Setup(DoorCfg);
	// Assemblage du Grand Recycleur : le vrai déroulé, morceaux et pièces du corps en boîtes
	FBSVfxSheet EndCfg;
	FBSEndMotes EndAir;
	FBSEndShot EndShot;
	const auto EndLook = [&](float T)
	{
		const FBSEndShot::FPose P = EndShot.At(T);
		Cam = P.Eye;
		Look(P.Aim);
		Focal = (H * 0.5f) / std::tan(P.FovDeg * 0.5f * 3.14159f / 180.f);
	};
	const auto EndBegin = [&](const TCHAR* Block)
	{
		FBSFlatJson Feedback;
		BSVfxTestData::Load(TEXT("feedback_regle.json"), Feedback);
		EndCfg = FBSVfxSheet();
		EndCfg.Take(Feedback, FString(Block), FString(Block));
		EndAir = FBSEndMotes();
		EndAir.Load(EndCfg);
		const FVector Eye(-430, -160, 260);
		EndShot.SetReach(FString(Block) == TEXT("defeat_stage") ? 0.62f : 1.f);
		EndShot.Begin(EndCfg, FVector(0, 0, 0), FVector(1, 0, 0), Eye, (FVector(0, 0, 150) - Eye).GetSafeNormal(), 54.f);
		// Héros nu : jambes, buste, tête, et un nez clair vers l'avant pour lire l'orientation
		const bool bDown = FString(Block) == TEXT("defeat_stage");
		Props = [bDown] {
			const FLinearColor Cloth(.10f, .09f, .10f), Skin(.45f, .33f, .26f);
			if (bDown) { Box(FVector(0, 0, 15), 90.f, 24.f, -15.f, 15.f, Cloth); Box(FVector(105, 0, 15), 14.f, 13.f, -13.f, 13.f, Skin); return; }
			Box(FVector(0, 0, 0), 16.f, 24.f, 0.f, 90.f, Cloth); Box(FVector(0, 0, 0), 18.f, 32.f, 90.f, 155.f, FLinearColor(.2f, .05f, .05f));
			Box(FVector(0, 0, 0), 12.f, 11.f, 157.f, 185.f, Skin); Box(FVector(15, 0, 0), 5.f, 4.f, 166.f, 174.f, FLinearColor(.9f, .8f, .7f)); };
	};
	FBSVfxSheet BuildCfg, SawCfg;
	BuildCfg.Take(Bosses, TEXT("grand_recycleur.arrival"), TEXT("assemblage"));
	SawCfg.Take(Bosses, TEXT("grand_recycleur.model.rouages_vivants"), TEXT("scies"));
	const FVector BuildAt(1100, 0, 0);
	FBSArrivalPlace BuildPlace;
	BuildPlace.Spot = BuildAt; BuildPlace.Hero = FVector(-400, 0, 0); BuildPlace.bHero = true; BuildPlace.Facing = FVector(-1, 0, 0);
	for (int I = 0; I < 21; ++I)
	{
		FBSScrapHome H;
		const double A = I * 2.4 + .4;
		H.At = BuildAt + FVector(std::cos(A), std::sin(A), 0) * (650. + 45. * I) + FVector(0, 0, I > 10 ? 250. : 0.);
		H.bBig = I < 3;
		BuildPlace.Scraps.Add(H);
	}
	const double PartAt[16][3] = {{-10, -90, 45}, {-10, 90, 45}, {0, -80, 130}, {0, 80, 130}, {0, 0, 200}, {0, 0, 320}, {-90, 0, 260}, {0, 0, 440},
		{0, -190, 400}, {0, 190, 400}, {-40, -250, 290}, {-40, 250, 290}, {-90, -270, 170}, {-90, 270, 170}, {-20, -200, 480}, {-20, 200, 480}};
	TArray<FVector> PartMid;
	for (const auto& P : PartAt) { PartMid.Add(BuildAt + FVector(P[0], P[1], P[2])); }
	FBSBossArrival Assembly;
	Assembly.Setup(BuildCfg, 10.8f, BuildPlace, false);
	FBSDemainFx D9;
	FVector D9Base(0, 0, 0);
	// La vraie caméra du jeu (hero_controller.json > camera) : elle suit l'héroïne sans retard, 70° vertical
	const auto D9Eye = [&]
	{
		Fov = 102.f;
		Cam = HeroAt + FVector(-384., 110., 228.);
		Look(Cam + FVector(384., 0., -68.));
	};
	// Un ennemi de 1,80 m (1,20 m de large aux épaules) en face : la planche montre ce que le coup vise
	bool bD9Hit = false;
	FVector D9FoeAt(0, 0, 0);
	float D9FoeR = 32.f;
	float D9FoeH = 180.f;
	const auto D9Foe = [&](const FVector& At, bool bHit)
	{
		bD9Hit = bHit;
		D9FoeAt = At;
		D9FoeR = 32.f;
		D9FoeH = 180.f;
		Props = [At] {
			Box(At, 20.f, 30.f, 0.f, 150.f, FLinearColor(.2f, .06f, .05f));
			Box(At, 13.f, 13.f, 152.f, 180.f, FLinearColor(.2f, .06f, .05f));
		};
	};
	// Un boss de 5,60 m sur 3 m, affaissé : l'exécution se juge sur lui, pas sur un ennemi de 1,80 m
	const auto BossFoe = [&](const FVector& At)
	{
		const FLinearColor Hide(.16f, .06f, .055f), Dark(.09f, .035f, .035f);
		Props = [=] {
			Box(At + FVector(0, -62, 0), 55.f, 46.f, 0.f, 170.f, Dark); Box(At + FVector(0, 62, 0), 55.f, 46.f, 0.f, 170.f, Dark);
			Box(At, 105.f, 130.f, 170.f, 430.f, Hide);
			Box(At + FVector(-30, -175, 0), 50.f, 42.f, 130.f, 400.f, Dark); Box(At + FVector(-30, 175, 0), 50.f, 42.f, 130.f, 400.f, Dark);
			Box(At + FVector(-35, 0, 0), 60.f, 62.f, 430.f, 560.f, Hide);
		};
	};
	const auto D9Run = [&](FBSVfxSim& S, float T, const FVector& Way, float SpeedCm, bool bDash)
	{
		const bool bGo = T < 10.5f / 60.f;
		HeroAt = D9Base + Way * (SpeedCm * std::min(T, 10.f / 60.f));
		D9Eye();
		FBSDemainFxFrame Fr;
		Fr.Feet = HeroAt;
		Fr.Camera = Cam;
		Fr.bDashing = bDash && bGo;
		Fr.bLunging = !bDash && bGo;
		const bool bHeavy = SpeedCm < 3000.f;
		if (bD9Hit && Fr.bLunging && (D9FoeAt - HeroAt).Size() < (bHeavy ? 120. : 90.) + D9FoeR) { bD9Hit = false; FBSDemainTarget Foe; Foe.Feet = D9FoeAt; Foe.RadiusCm = D9FoeR; Foe.HeightCm = D9FoeH; D9.LungeHit(S, C, HeroAt, Way, Foe, Cam, bHeavy ? 120.f : 90.f, bHeavy); }
		if (!bDash && !bGo && D9.IsLunging()) { D9.LungeEnd(S, C, HeroAt); }
		D9.Step(S, C, Fr, 1.f / 60.f);
	};
	// Une percée part toujours d'un dash : on en joue la fin avant elle
	const auto D9Chain = [&](FBSVfxSim& S, const FVector& At, const FVector& Way)
	{
		D9.Reset();
		D9.Dash(S, C, At - Way * 300., Way);
		for (int I = 1; I <= 6; ++I)
		{
			FBSDemainFxFrame Fr;
			Fr.Feet = At - Way * (300. - 50. * I);
			HeroAt = Fr.Feet;
			D9Eye();
			Fr.Camera = Cam;
			Fr.bDashing = true;
			S.BeginFrame();
			D9.Step(S, C, Fr, 1.f / 60.f);
			S.Step(1.f / 60.f);
		}
		D9Base = At;
		HeroAt = At;
		D9Eye();
		D9.LungeStart(At, Way, false, 90.f, FBSDemainFx::PassLeft(At, Way, Cam, 90.f, 400.f, 400.f));
	};
	// Sévère en lévitation (22 cm), croissants d'obsidienne au repos, ennemi visé à 6 m, caméra de hero_controller.json (3,9 m, épaule 1,1 m, -10°, 70°)
	const auto ChargeBegin = [](int Crescents)
	{
		BodyLift = 22.f;
		Props = [Crescents] {
			for (int I = 0; I < Crescents; ++I)
			{
				const float A = TimeS * 2.6f + I * 0.62f;
				Box(FVector(std::cos(A) * 85, std::sin(A) * 95, 167 + 22 * std::sin(A)), 4.f, 4.f, -28.f, 28.f, FLinearColor(.045f, .035f, .055f));
			}
			for (int I = 0; I <= 8; ++I) { const double K = I / 8.; Box(FVector(53 * K, -26 + 17 * K, BodyLift + 142 + 58 * K), 5.f, 5.f, -6.f, 6.f, FLinearColor(0.12f, 0.14f, 0.17f)); } // bras gauche levé, mesuré sur le modèle
			Box(FVector(600, 110, 0), 20.f, 28.f, 0.f, 150.f, FLinearColor(.16f, .05f, .05f));
			Box(FVector(600, 110, 0), 12.f, 12.f, 152.f, 180.f, FLinearColor(.16f, .05f, .05f));
		};
	};
	const auto ChargeStep = [&](FBSVfxSim& S, float T, int Shards)
	{
		const FVector Aim(.9848, 0, -.1736);
		Cam = FVector(0, 110, 160) - Aim * 390.0;
		Look(Cam + Aim * 100.0);
		Focal = (H * 0.5f) / std::tan(70.f * 0.5f * 3.14159f / 180.f);
		const int Tick = static_cast<int>(T * 60.f + .5f);
		const float Ratio = Tick < 18 ? -1.f : std::min((Tick - 18) / 42.f, 1.f);
		const FVector Hand = SevereChargeHand(C, FVector(0, 0, BodyLift), F);
		if (Tick % 10 == 1) { SevereChargeBeat(S, C, Hand, Ratio); }
		if (Tick == 18 || Tick == 60) { SevereChargeMark(S, C, Hand, Tick == 60); }
		SevereChargeHold(S, C, Hand, F, Ratio, Shards, T, Tick / 60.f - 1.f);
	};
	// Brèche : ses deux remparts au repos (BSBrecheConst), un ennemi à 2,5 m, la même caméra de jeu
	// Au repos, ou en garde : la charge impose la pose de garde (FBSBrecheKit::HoldsGuardPose)
	bool bBrecheGuard = false;
	const auto BrecheWall = [&bBrecheGuard](int Side) { using namespace BSBrecheConst; return bBrecheGuard ? FVector(WallGuardFront * 100., Side * WallGuardSide * 100., WallHeight * 100.) : FVector(-WallRestBack * 100., Side * WallRestSide * 100., WallHeight * 100.); };
	const auto BrecheBegin = [&]
	{
		HeroAt = FVector(0, 0, 0);
		bBrecheGuard = false;
		Props = [BrecheWall] {
			for (int Side = -1; Side <= 1; Side += 2) { Box(HeroAt + BrecheWall(Side), 5.f, 24.f, -62.f, 62.f, FLinearColor(.3f, .28f, .25f)); }
			Box(FVector(250, 60, 0), 20.f, 28.f, 0.f, 150.f, FLinearColor(.16f, .05f, .05f));
			Box(FVector(250, 60, 0), 12.f, 12.f, 152.f, 180.f, FLinearColor(.16f, .05f, .05f));
		};
	};
	const auto BrecheCam = [&](const FVector& Hero)
	{
		HeroAt = Hero;
		const FVector Aim(.9848, 0, -.1736);
		Cam = Hero + FVector(0, 110, 160) - Aim * 390.0;
		Look(Cam + Aim * 100.0);
		Focal = (H * 0.5f) / std::tan(70.f * 0.5f * 3.14159f / 180.f);
	};
	// Tout ce que BSMatchMarker pose autour de la déchirure : mêmes places, mêmes tailles, tout multiplié par K
	const FVector WholeRiftAt(500, 0, 0);
	const FLinearColor WholeRiftViolet(.45f, .16f, 1.f);
	const auto RiftLamp = [&](FBSVfxSim& S, float K)
	{
		S.FloorZ = 0.f;
		FBSVfxLight L;
		L.At = WholeRiftAt + FVector(-60, 0, 190) * K; L.Color = WholeRiftViolet; L.Energy = 3.2f; L.RangeCm = 520.f * K; L.Life = 9.f; L.Rise = .3f;
		S.Add(L);
		for (int32 I = 0; I < 14; ++I)
		{
			const int32 Stone = I / 2;
			const float Uneven = static_cast<float>((Stone * 5) % 7) / 6.f, Turn = (51.4f * Stone + 17.f * Uneven) * 3.14159f / 180.f;
			FBSVfxSpike Q;
			Q.Base = WholeRiftAt + (FVector(std::cos(Turn), std::sin(Turn), 0) * (118.f + 26.f * Uneven) + FVector(0, 0, 36.f + 47.f * static_cast<float>((Stone * 3) % 7))) * K;
			Q.Dir = FVector(.2 * (Stone % 3 - 1), .15 * (Stone % 2), I % 2 == 0 ? 1. : -1.).GetSafeNormal();
			Q.HeightCm = FMath::Lerp(58.f, 26.f, Uneven) * K; Q.WidthCm = FMath::Lerp(22.f, 46.f, Uneven) * K;
			Q.Hold = 9.f; Q.bSolid = true; Q.Seed = I; Q.Color = FLinearColor(.09f, .08f, .1f);
			S.Add(Q);
		}
	};
	const auto WholeRift = [&](FBSVfxMesh& G, FBSVfxMesh& D, float K)
	{
		BSAaaRift::FTear R; R.Foot = WholeRiftAt; R.Toward = FVector(-1, 0, 0); R.AgeS = TimeS; R.SizeK = K; R.EnergyRef = C.Budget.EnergyRef;
		BSAaaRift::Draw(G, D, C.MatchRift, R, Cam);
	};
	const auto HubPortal = [&](FBSVfxMesh& G, FBSVfxMesh& D)
	{
		BSHubPortal::FPortal P; P.Heart = FVector(1500, 0, 440); P.Side = FVector(0, -1, 0); P.Out = FVector(-1, 0, 0); P.HalfWide = 372.f; P.HalfTall = 317.f; P.TimeS = TimeS * 4.f; P.EnergyRef = C.Budget.EnergyRef;
		BSHubPortal::Draw(G, D, P, Cam);
	};
	const std::vector<Shot> Shots = {
		{"boss_corpse_choc", {.05f, .2f, .5f, 1.f}, [&](FBSVfxSim& S) { CorpseFall(S, C, Boss, 1.f, 2.f, false); }, {}},
		{"boss_corpse_vague", {.15f, .4f, .7f, 1.3f}, [&](FBSVfxSim& S) { CorpseFall(S, C, Boss, 1.f, 2.f, false); CorpseFall(S, C, Boss, 0.f, 2.f, true); }, {}},
		{"boss_corpse_or", {.03f, .15f, .4f, .9f}, [&](FBSVfxSim& S) { CorpseReward(S, C, Boss, 2.f); }, {}},
		{"boss_corpse_tout", {.05f, .25f, .5f, 1.f}, [&](FBSVfxSim& S) { CorpseFall(S, C, Boss, 1.f, 2.f, false); CorpseFall(S, C, Boss, 0.f, 2.f, true); for (int I = 0; I < 27; ++I) { S.Step(1.f / 60.f); } CorpseReward(S, C, Boss, 2.f);
			Props = [&] { Box(Boss, 190.f, 95.f, 0.f, 120.f, FLinearColor(.05f, .045f, .045f)); }; }, {}},
		{"boss_disc", {.03f, .12f, .3f, .7f}, [&](FBSVfxSim& S) { BossDisc(S, C, L, Boss, 350.f, true); }, {}},
		{"boss_sector", {.03f, .12f, .3f, .6f}, [&](FBSVfxSim& S) { BossSector(S, C, L, Boss, FVector(-1, 0, 0), 450.f, 100.f); }, {}},
		{"boss_rect", {.03f, .12f, .3f, .6f}, [&](FBSVfxSim& S) { BossRect(S, C, L, FVector(700, 200, 0), FVector(-1, -.3, 0), 700.f, 250.f); }, {}},
		{"boss_wave", {.1f, .35f, .6f, .85f}, [&](FBSVfxSim& S) { S.StartWave(MakeWave(C, L, 1, FVector(600, 0, 0), 100.f, 1300.f, 1.2f, 110.f, 45.f)); }, {}},
		{"furnace", {.2f, .5f, .9f, 1.6f}, [&](FBSVfxSim& S) { for (int I = -1; I <= 1; ++I) { FurnaceLane(S, C, L, 5 + I, FVector(800, 0, 0), FVector(-1, .45 * I, 0), 150.f, 900.f, 160.f, .7f); } }, {}},
		{"ram_start", {.05f, .15f, .35f, .7f}, [&](FBSVfxSim& S) { RamStart(S, C, L, Boss, FVector(-.4, 1, 0), 120.f); }, {}},
		{"wall_crash", {.03f, .12f, .3f, .6f}, [&](FBSVfxSim& S) { WallCrash(S, C, L, FVector(600, 0, 120), FVector(-1, 0, 0), 0.f); }, {}},
		{"objet_carnage", {.03f, .1f, .2f, .32f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("kill_burst"), EBSItemCue::Burst, FVector(4, 0, 0), FVector(0, 0, 0), 3.f)); }, {}},
		{"objet_foule", {.03f, .1f, .2f, .32f}, [&](FBSVfxSim& S) { FBSItemCueGate Gate; for (int I = 0; I < 14; ++I) { const FBSItemCue Q = ItemCue(TEXT("kill_burst"), EBSItemCue::Burst, FVector(3 + (I % 4) * 1.7, -4 + (I * 5 % 14) * .6, 0), FVector(0, 0, 0), 3.f); const float K = Gate.Ask(Q, 1.0 + I * .01).Density; if (K > 0) { BSItemCueFx::Play(S, C, Q, K); } } }, {}},
		{"objet_danse", {.03f, .1f, .2f, .32f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("whirl_cleave"), EBSItemCue::Burst, FVector(0, 0, 0), FVector(0, 0, 0), 3.f)); }, {}},
		{"objet_plaques", {.03f, .1f, .2f, .32f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("guard_shock"), EBSItemCue::Burst, FVector(0, 0, 0), FVector(0, 0, 0), 3.5f)); }, {}},
		{"objet_resonance", {.03f, .1f, .2f, .32f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("skill_nova"), EBSItemCue::Burst, FVector(0, 0, 0), FVector(0, 0, 0), 3.2f)); }, {}},
		{"objet_frappe_armee", {.03f, .1f, .2f, .32f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("dash_strike"), EBSItemCue::Burst, FVector(3, 0, 0), FVector(0, 0, 0), 2.2f)); }, {}},
		{"objet_sang_meute", {.05f, .15f, .3f, .5f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("kill_pulse"), EBSItemCue::Burst, FVector(0, 0, 0), FVector(0, 0, 0), 3.f)); }, {}},
		{"objet_second_souffle", {.05f, .15f, .3f, .5f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("last_breath"), EBSItemCue::Burst, FVector(0, 0, 0), FVector(0, 0, 0), 4.f)); }, {}},
		{"objet_lame_tempete", {.05f, .13f, .22f, .34f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("blade_wave"), EBSItemCue::Line, FVector(.5, 0, .9), FVector(9.5, 0, .9), .9f)); }, {}},
		{"objet_eventail", {.05f, .13f, .22f, .34f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("skill_fan"), EBSItemCue::Line, FVector(.4, -.2, .9), FVector(5.6, -3.2, .9), .5f)); BSItemCueFx::Play(S, C, ItemCue(TEXT("skill_fan"), EBSItemCue::Line, FVector(.4, 0, .9), FVector(5.6, 0, .9), .5f)); BSItemCueFx::Play(S, C, ItemCue(TEXT("skill_fan"), EBSItemCue::Line, FVector(.4, .2, .9), FVector(5.6, 3.2, .9), .5f)); }, {}},
		{"objet_chaine", {.02f, .06f, .12f, .2f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("overcharge_chain"), EBSItemCue::Line, FVector(0, 0, 1.2), FVector(4, -2, .9), 0.f)); BSItemCueFx::Play(S, C, ItemCue(TEXT("overcharge_chain"), EBSItemCue::Line, FVector(4, -2, .9), FVector(6, 1.5, 1.9), 0.f)); BSItemCueFx::Play(S, C, ItemCue(TEXT("overcharge_chain"), EBSItemCue::Line, FVector(6, 1.5, 1.9), FVector(3, 3.5, .9), 0.f)); }, {}},
		{"objet_pas_foudre", {.03f, .1f, .2f, .3f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("dash_through"), EBSItemCue::Line, FVector(1, -4, .9), FVector(1, 2, .9), 1.3f)); }, {}},
		{"objet_eclats", {.04f, .1f, .16f, .26f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("kill_shards"), EBSItemCue::Line, FVector(4, 0, .9), FVector(5, -4, .9), 0.f)); BSItemCueFx::Play(S, C, ItemCue(TEXT("kill_shards"), EBSItemCue::Line, FVector(4, 0, .9), FVector(2, 3.5, .9), 0.f)); }, {}},
		{"objet_soin", {.05f, .15f, .3f, .5f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("hit_mend"), EBSItemCue::Pulse, FVector(0, 0, 0), FVector(0, 0, 0), 0.f)); }, {}},
		{"objet_arme", {.04f, .12f, .2f, .3f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("skill_empower"), EBSItemCue::Ready, FVector(0, 0, 0), FVector(0, 0, 0), 1.2f)); }, {}},
		{"objet_egide_brisee", {.03f, .1f, .2f, .32f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("skill_ward"), EBSItemCue::Broken, FVector(0, 0, 0), FVector(0, 0, 0), 1.2f)); }, {}},
		{"objet_bouclier_tenu", {.1f, .3f, .7f, 1.1f}, [](FBSVfxSim&) {}, [&](FBSVfxSim& S, float T) { if (std::fmod(T, .32f) < 1.f / 60.f) { ItemHeldShield(S, C, FVector(0, 0, 0), T, BSItemCueFx::ColorOf(C, TEXT("skill_ward"), FString())); } }},
		{"objet_charges_tenues", {.1f, .3f, .7f, 1.1f}, [](FBSVfxSim&) {}, [&](FBSVfxSim& S, float T) { if (std::fmod(T, .32f) < 1.f / 60.f) { ItemHeldCharges(S, C, FVector(0, 0, 0), T, 3, BSItemCueFx::ColorOf(C, TEXT("skill_empower"), FString())); } }},
		{"objet_riposte_tenue", {.1f, .3f, .7f, 1.1f}, [](FBSVfxSim&) {}, [&](FBSVfxSim& S, float T) { if (std::fmod(T, .32f) < 1.f / 60.f) { ItemHeldRiposte(S, C, FVector(0, 0, 0), T, BSItemCueFx::ColorOf(C, TEXT("last_breath"), FString())); } }},
		{"objet_ecorce_tenue", {.1f, .3f, .7f, 1.1f}, [](FBSVfxSim&) {}, [&](FBSVfxSim& S, float T) { if (std::fmod(T, .2f) < 1.f / 60.f) { ItemHeldBark(S, C, FVector(0, 0, 0), FLinearColor(0.2f, 0.7f, 1.f)); } }},
		{"objet_ralenti_tenu", {.1f, .3f, .7f, 1.1f}, [](FBSVfxSim&) {}, [&](FBSVfxSim& S, float T) { if (std::fmod(T, .2f) < 1.f / 60.f) { ItemHeldHeavy(S, C, FVector(0, 0, 0), T, FLinearColor(0.2f, 0.7f, 1.f)); } }},
		{"objet_armure_fendue", {.1f, .3f, .7f, 1.1f}, [](FBSVfxSim&) {}, [&](FBSVfxSim& S, float T) { if (std::fmod(T, .2f) < 1.f / 60.f) { ItemHeldCracked(S, C, FVector(0, 0, 0), FLinearColor(0.2f, 0.7f, 1.f)); } }},
		{"geste_nid", {.3f, .62f, .78f, .94f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_nid"), EBSItemCue::Ready, FVector(3, 1.9, 0), FVector(3, 1.9, 0), 3.2f)); }, [&](FBSVfxSim& S, float T) { for (int I = 0; I < 1; ++I) { const float At = 0.7f + I * 0.f; if (T >= At && T < At + 1.f / 60.f) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_nid"), EBSItemCue::Burst, FVector(3, 1.9, 0), FVector(0, 0, 0), 3.2f)); } } }},
		{"geste_pas_de_cendre", {.15f, .32f, .6f, 1.f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_pas_de_cendre"), EBSItemCue::Ready, FVector(3, 1.9, 0), FVector(3, 1.9, 0), 4.0f)); }, [&](FBSVfxSim& S, float T) { for (int I = 0; I < 3; ++I) { const float At = 0.25f + I * 0.3f; if (T >= At && T < At + 1.f / 60.f) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_pas_de_cendre"), EBSItemCue::Burst, FVector(3, 1.9, 0), FVector(0, 0, 0), 4.0f)); } } }},
		{"geste_faille_ouverte", {.15f, .36f, .72f, 1.45f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_faille_ouverte"), EBSItemCue::Ready, FVector(3, 1.9, 0), FVector(3, 1.9, 0), 2.4f)); }, [&](FBSVfxSim& S, float T) { for (int I = 0; I < 4; ++I) { const float At = 0.3f + I * 0.35f; if (T >= At && T < At + 1.f / 60.f) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_faille_ouverte"), EBSItemCue::Burst, FVector(3, 1.9, 0), FVector(0, 0, 0), 2.4f)); } } }},
		{"geste_sceau_jumeau", {.15f, .6f, .88f, 1.f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_sceau_jumeau"), EBSItemCue::Ready, FVector(3, 1.9, 0), FVector(3, 1.9, 0), 2.8f)); }, [&](FBSVfxSim& S, float T) { for (int I = 0; I < 1; ++I) { const float At = 0.8f + I * 0.f; if (T >= At && T < At + 1.f / 60.f) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_sceau_jumeau"), EBSItemCue::Burst, FVector(3, 1.9, 0), FVector(0, 0, 0), 2.8f)); } } }},
		{"geste_deuxieme_passage", {.2f, .5f, .7f, .85f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_deuxieme_passage"), EBSItemCue::Ready, FVector(3, 1.9, 0), FVector(3, 1.9, 0), 2.4f)); }, [&](FBSVfxSim& S, float T) { for (int I = 0; I < 1; ++I) { const float At = 0.6f + I * 0.f; if (T >= At && T < At + 1.f / 60.f) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_deuxieme_passage"), EBSItemCue::Burst, FVector(3, 1.9, 0), FVector(0, 0, 0), 2.4f)); } } }},
		{"geste_paradoxe", {.12f, .24f, .38f, .5f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_paradoxe"), EBSItemCue::Ready, FVector(3, 1.9, 0), FVector(3, 1.9, 0), 3.0f)); }, [&](FBSVfxSim& S, float T) { for (int I = 0; I < 1; ++I) { const float At = 0.3f + I * 0.f; if (T >= At && T < At + 1.f / 60.f) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_paradoxe"), EBSItemCue::Burst, FVector(3, 1.9, 0), FVector(0, 0, 0), 3.0f)); } } }},
		{"geste_braise_canalisation", {.15f, .45f, .6f, .75f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_braise_canalisation"), EBSItemCue::Ready, FVector(3, 1.9, 0), FVector(3, 1.9, 0), 3.2f)); }, [&](FBSVfxSim& S, float T) { for (int I = 0; I < 1; ++I) { const float At = 0.5f + I * 0.f; if (T >= At && T < At + 1.f / 60.f) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_braise_canalisation"), EBSItemCue::Burst, FVector(3, 1.9, 0), FVector(0, 0, 0), 3.2f)); } } }},
		{"geste_lame_aimant", {.03f, .1f, .2f, .32f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_lame_aimant"), EBSItemCue::Burst, FVector(3, 1.9, 0), FVector(0, 0, 0), 4.2f)); }, {}},
		{"geste_marteau", {.03f, .1f, .2f, .32f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_marteau"), EBSItemCue::Burst, FVector(3, 1.9, 0), FVector(0, 0, 0), 1.7f)); }, {}},
		{"geste_harpon", {.03f, .1f, .2f, .32f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_harpon"), EBSItemCue::Burst, FVector(0, 0, 0), FVector(0, 0, 0), 6.0f)); }, {}},
		{"geste_point_mort", {.06f, .3f, .8f, 1.05f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_point_mort"), EBSItemCue::Burst, FVector(3, 1.9, 0), FVector(0, 0, 0), 2.8f)); }, {}},
		{"geste_temps_mort", {.06f, .3f, .7f, .95f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_temps_mort"), EBSItemCue::Burst, FVector(0, 0, 0), FVector(0, 0, 0), 3.4f)); }, {}},
		{"geste_braise_puissance", {.03f, .1f, .2f, .32f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_braise_puissance"), EBSItemCue::Burst, FVector(3, 1.9, 0), FVector(0, 0, 0), 2.8f)); }, {}},
		{"geste_mur_roulant", {.08f, .2f, .35f, .5f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_mur_roulant"), EBSItemCue::Line, FVector(.5, 0, .9), FVector(13, 0, .9), 1.4f)); }, {}},
		{"geste_trainee", {.05f, .13f, .22f, .34f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_trainee"), EBSItemCue::Line, FVector(1, -4, .9), FVector(1, 2, .9), 1.0f)); }, {}},
		{"geste_contre_pied", {.05f, .13f, .22f, .34f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_contre_pied"), EBSItemCue::Line, FVector(1, -4, .9), FVector(1, 2, .9), 1.1f)); }, {}},
		{"geste_soleil_froid", {.3f, .5f, .62f, .74f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_soleil_froid"), EBSItemCue::Ready, FVector(3, 1.9, 0), FVector(3, 1.9, 0), 1.0f)); }, [&](FBSVfxSim& S, float T) { if (T >= .55f && T < .55f + 1.f / 60.f) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_soleil_froid"), EBSItemCue::Line, FVector(3, 1.9, .9), FVector(0, 0, .9), 1.0f)); } }},
		{"geste_couloir", {.05f, .13f, .22f, .34f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_couloir"), EBSItemCue::Line, FVector(7, 2, .9), FVector(0, 0, .9), 1.1f)); }, {}},
		{"geste_taille_croix", {.05f, .13f, .22f, .34f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_taille_croix"), EBSItemCue::Line, FVector(1, 0, .9), FVector(7, 0, .9), 0.8f)); BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_taille_croix"), EBSItemCue::Line, FVector(4, -3, .9), FVector(4, 3, .9), .8f)); }, {}},
		{"geste_braise_cadence", {.05f, .13f, .22f, .34f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_braise_cadence"), EBSItemCue::Line, FVector(.5, 0, .9), FVector(7.5, 0, .9), 0.7f)); }, {}},
		{"geste_braise_recharge", {.05f, .13f, .22f, .34f}, [&](FBSVfxSim& S) { BSItemCueFx::Play(S, C, ItemCue(TEXT("geste_braise_recharge"), EBSItemCue::Line, FVector(1, -4, .9), FVector(1, 2, .9), 1.0f)); }, {}},
		{"petard", {.03f, .1f, .2f, .4f}, [&](FBSVfxSim& S) { PetardExplosion(S, C, FVector(400, 0, 60), 0.f, 250.f); }, {}},
		{"elite_feu", {.25f, .5f, .66f, 1.6f}, [&](FBSVfxSim& S) { ZoneOmen(S, C, ZoneKindOf(C, TEXT("feu")), FVector(400, 0, 0), 260.f, .6f); }, [&](FBSVfxSim& S, float T) {
			if (T >= .6f && T < .617f) { ZoneStrike(S, C, ZoneKindOf(C, TEXT("feu")), FVector(400, 0, 0), 260.f); S.StartZone(MakeZone(ZoneKindOf(C, TEXT("feu")), 7, FVector(400, 0, 0), 260.f, -1.f)); } }},
		{"elite_foudre", {.25f, .5f, .66f, .74f}, [&](FBSVfxSim& S) { ZoneOmen(S, C, ZoneKindOf(C, TEXT("foudre")), FVector(400, 0, 0), 260.f, .6f); }, [&](FBSVfxSim& S, float T) {
			if (T >= .6f && T < .617f) { ZoneStrike(S, C, ZoneKindOf(C, TEXT("foudre")), FVector(400, 0, 0), 260.f); } }},
		{"melee", {.3f, .55f, .66f, .9f}, [&](FBSVfxSim& S) { S.SetBladeCalm(1.f); ZoneOmen(S, C, ZoneKindOf(C, TEXT("feu")), FVector(450, -330, 0), 260.f, .6f, 1); ZoneOmen(S, C, ZoneKindOf(C, TEXT("foudre")), FVector(450, 330, 0), 260.f, .6f, 2); }, [&](FBSVfxSim& S, float T) {
			if (T >= .25f && T < .266f) { TankSlam(S, C, FVector(500, 0, 0), FVector(-1, 0, 0), 300.f, 60.f); }
			if (T >= .5f && T < .516f) { BrecheDisc(S, C, Z0, F, 400.f, .3f, 1.f); }
			if (T >= .6f && T < .617f) { ZoneStrike(S, C, ZoneKindOf(C, TEXT("feu")), FVector(450, -330, 0), 260.f); ZoneStrike(S, C, ZoneKindOf(C, TEXT("foudre")), FVector(450, 330, 0), 260.f); S.StartZone(MakeZone(ZoneKindOf(C, TEXT("feu")), 7, FVector(450, -330, 0), 260.f, -1.f)); } }},
		{"hub_onde", {.25f, .7f, 1.05f, 1.15f}, [&](FBSVfxSim& S) { BSHubWaveFx::Omen(S, C, FVector(400, 0, 0), 400.f, 1.f, 3); }, [&](FBSVfxSim& S, float T) {
			if (T >= 1.f && T < 1.017f) { BSHubWaveFx::Strike(S, C, FVector(400, 0, 0), 400.f, false); } }},
		{"tank_slam", {.03f, .12f, .3f, .6f}, [&](FBSVfxSim& S) { TankSlam(S, C, FVector(450, 0, 0), FVector(-1, 0, 0), 300.f, 60.f); }, {}},
		{"orb", {.15f, .3f, .5f, .56f}, [](FBSVfxSim&) {}, [&](FBSVfxSim& S, float T) {
			if (T < .5f) { OrbFlight(S, C, 4, FVector(900 - T * 1300, 150 - T * 200, 110), FVector(-1, -.15, 0), false, 22.f, Drip); }
			else if (T < .517f) { OrbPop(S, C, FVector(250, 50, 110), FVector(-1, -.15, 0), false, true); } }},
		{"fantassin_dash", {.05f, .12f, .25f, .45f}, [&](FBSVfxSim& S) { FantassinDash(S, C, Z0, FVector(.4, 1, 0), 400.f); }, {}},
		{"fantassin_thrust", {.04f, .1f, .2f, .3f}, [&](FBSVfxSim& S) { FantassinThrust(S, C, Z0, F, 400.f); }, {}},
		{"fantassin_finisher", {.03f, .1f, .25f, .5f}, [&](FBSVfxSim& S) { FantassinFinisher(S, C, Z0, F, 320.f); }, {}},
		{"heros_slam", {.05f, .15f, .3f, .5f}, [&](FBSVfxSim& S) { HeroStage(S, C, TEXT("slam"), Z0, F, FLinearColor(.25f, .95f, .85f), true); }, {}},
		{"heros_rift", {.05f, .15f, .3f, .5f}, [&](FBSVfxSim& S) { HeroStage(S, C, TEXT("rift"), Z0, F, FLinearColor(.64f, .36f, 1.f), true); }, {}},
		{"heros_echo", {.05f, .15f, .3f, .5f}, [&](FBSVfxSim& S) { HeroStage(S, C, TEXT("echo"), Z0, F, FLinearColor(.5f, .85f, 1.f), true); }, {}},
		{"heros_rise", {.05f, .15f, .3f, .5f}, [&](FBSVfxSim& S) { HeroStage(S, C, TEXT("rise"), Z0, F, FLinearColor(.2f, 1.f, .8f), true); }, {}},
		{"heros_fall", {.05f, .15f, .3f, .5f}, [&](FBSVfxSim& S) { HeroStage(S, C, TEXT("fall"), Z0, F, FLinearColor(1.f, .54f, .16f), true); }, {}},
		{"fantassin_charge", {.1f, .5f, .85f, .95f}, [](FBSVfxSim&) {}, [&](FBSVfxSim& S, float T) {
			const FVector Gd(20, 45, 95), Tp(60, 60, 190); FantassinChargeHeld(S, C, Gd, Tp, std::min(T / .8f, 1.f), T); if (std::fmod(T, .13f) < 1 / 60.f) { FantassinCharge(S, C, Gd, Tp, std::min(T / .8f, 1.f), T > .8f && T < .92f); } }},
		{"fantassin_estoc_charge", {.04f, .1f, .2f, .3f}, [&](FBSVfxSim& S) { FantassinThrust(S, C, Z0, F, 550.f, 1.f); }, {}},
		{"fantassin_montante", {.04f, .1f, .18f, .3f}, [&](FBSVfxSim& S) { FantassinRising(S, C, Z0, F, 280.f, false); }, {}},
		{"fantassin_lame", {.05f, .25f, .5f, .7f}, [&](FBSVfxSim& S) { FantassinBladeThrow(S, C, FVector(0, 0, 110), F); }, [&](FBSVfxSim& S, float T) {
			const FVector At(T < .45f ? 80 + T * 1500 : 755 - (T - .45f) * 2600, 0, 115);
			if (T >= .45f && T < .467f) { FantassinBladeTurn(S, C, At, F); }
			if (T < .68f) { FantassinBladeCross(S, C, At, FantassinBladeAxis(C, F), FantassinBladeSpin(1, T), 1.f, .35f); if (std::fmod(T, .075f) < 1 / 60.f) { FantassinBladeEmbers(S, C, At); } }
			else if (T < .697f) { FantassinBladeCatch(S, C, FVector(0, 0, 110), F, true); } }},
		{"fantassin_emprise", {.1f, .3f, .45f, .6f}, [&](FBSVfxSim& S) { S.FloorZ = 0; }, [&](FBSVfxSim& S, float T) {
			const FVector Chest(0, T * 200, 110);
			S.AimWisps(Chest);
			const float Half = std::tan(40.f * PI / 180.f) * 9.f / 16.f;
			FantassinMarks(S, C, FVector(450, 250, 175), Cam, 2, 3, 3, Half);
			FantassinCracks(S, C, FVector(450, 250, 90), 34.f, 180.f, Cam, 2, 3, 3);
			FantassinCracks(S, C, FVector(650, 60, 90), 34.f, 180.f, Cam, 3, 3, 8);
			if (T < 1 / 50.f) { FantassinMarkSet(S, C, FVector(450, 250, 0), Chest, 2); }
			if (T < .2f) { FantassinCracks(S, C, FVector(450, -150, 90), 34.f, 180.f, Cam, 3, 3, 5); }
			if (T < .2f) { FantassinMarks(S, C, FVector(450, -150, 175), Cam, 3, 3, 3, Half); }
			if (std::fmod(T, .2f) < 1 / 60.f) { FantassinEmpriseSeep(S, C, FVector(450, 250, 0), 45.f, 170.f, 2); }
			if (T >= .2f && T < .217f) { FantassinEmpriseRip(S, C, FVector(450, -150, 0), Chest, 3); } }},
		{"fantassin_emprise_eclat", {.03f, .1f, .2f, .4f}, [&](FBSVfxSim& S) { FantassinEmpriseBurst(S, C, FVector(400, 0, 0), FVector(400, 0, 0), 300.f); }, {}},
		{"fantassin_tempete", {.15f, .28f, .36f, .6f}, [](FBSVfxSim&) {}, [&](FBSVfxSim& S, float T) {
			if (T < .3f) { FantassinStormGather(S, C, Z0, 8, T / .3f); }
			else if (T < .317f) { FantassinStormRelease(S, C, FVector(0, 0, 50), Z0, F, 8); }
			if (T >= .3f) { for (int I = 0; I < 8; ++I) { const FVector D = BSVfxMath::Yaw(F, 45.f * I); FantassinBladeCross(S, C, FVector(0, 0, 110) + D * (80 + (T - .3f) * 1500), FantassinBladeAxis(C, D), FantassinBladeSpin(I, T), 1.f, .4f); } } }},
		{"fantassin_tempete_suite", {.4f, .46f, .52f, .8f}, [](FBSVfxSim&) {}, [&](FBSVfxSim& S, float T) {
			if (T < .3f) { FantassinStormGather(S, C, Z0, 8, T / .3f); }
			else if (T < .317f) { FantassinStormRelease(S, C, FVector(0, 0, 50), Z0, F, 8); }
			if (T >= .3f) { for (int I = 0; I < 8; ++I) { const FVector D = BSVfxMath::Yaw(F, 45.f * I); FantassinBladeCross(S, C, FVector(0, 0, 110) + D * (80 + (T - .3f) * 1500), FantassinBladeAxis(C, D), FantassinBladeSpin(I, T), 1.f, .4f); } } }},
		{"fantassin_moulinet_lame", {.04f, .1f, .16f, .24f}, [&](FBSVfxSim& S) { FantassinSpinThrow(S, C, FVector(0, 0, 90), F, 8, 500.f); }, [&](FBSVfxSim& S, float T) {
			for (int I = 0; I < 8; ++I) { const FVector D = BSVfxMath::Yaw(F, 45.f * I); FantassinBladeCross(S, C, FVector(0, 0, 110) + D * (80 + T * 1500), FantassinBladeAxis(C, D), FantassinBladeSpin(I, T), 1.f, .4f); } }},
		{"fantassin_tempete_fin", {.05f, .1f, .16f, .25f}, [&](FBSVfxSim& S) { FantassinStormCaught(S, C, FVector(0, 0, 110)); }, {}},
		{"fantassin_tranche_moulinet", {.05f, .1f, .16f, .25f}, [&](FBSVfxSim& S) { FantassinMoulinet(S, C, Z0, 300.f); FantassinReturnSpin(S, C, FVector(0, 0, 115), F, 300.f); }, {}},
		{"fantassin_tranche_prete", {.05f, .15f, .25f, .3f}, [](FBSVfxSim&) {}, [&](FBSVfxSim& S, float T) { FantassinSwordLit(S, C, FVector(20, 45, 95), FVector(60, 60, 190), 1.f - T, T); }},
		{"fantassin_tranche_coup", {.05f, .1f, .18f, .28f}, [&](FBSVfxSim& S) { FantassinReturnSlash(S, C, FVector(0, 0, 115), F, 280.f, 50.f, 1.f, 20.f); }, {}},
		{"fantassin_rattrapage_ruee", {.04f, .1f, .18f, .28f}, [&](FBSVfxSim& S) { FantassinDashCatch(S, C, FVector(0, 0, 110), F); }, {}},
		{"fantassin_plunge", {.05f, .12f, .25f, .5f}, [&](FBSVfxSim& S) { FantassinPlungeLand(S, C, Z0, FVector(60, 0, 0), 300.f); }, {}},
		{"severe_eruption", {.06f, .15f, .3f, .55f}, [&](FBSVfxSim& S) { SevereEruption(S, C, FVector(400, 0, 0), 250.f, 1.f); }, {}},
		{"severe_seal", {.3f, .8f, .9f, 1.4f}, [&](FBSVfxSim& S) { S.StartZone(SevereSeal(C, 5, FVector(350, 0, 0), 300.f)); }, [&](FBSVfxSim& S, float T) {
			if (T > .8f && T < .817f) { SevereSealPulse(S, C, 5, FVector(350, 0, 0), 300.f); } }},
		{"severe_split", {.04f, .1f, .2f, .35f}, [&](FBSVfxSim& S) { SevereCast(S, C, Z0, F, true); SevereSplit(S, C, FVector(350, 0, 100), F); }, {}},
		{"severe_crown", {.15f, .4f, .6f, .75f}, [&](FBSVfxSim& S) { SevereCrown(S, C, Z0, F, .6f); }, {}},
		{"severe_wave", {.08f, .2f, .4f, .6f}, [&](FBSVfxSim& S) { SevereWave(S, C, Z0, F, 1000.f, 40.f, .4f, false); }, {}},
		{"severe_fan", {.04f, .1f, .18f, .28f}, [&](FBSVfxSim& S) { SevereFan(S, C, FVector(53, -9, 204), FVector(60, 0, 120), F, 40.f, 1.f, 6); }, {}},
		// Clic maintenu, vu de la caméra de jeu : braises, prête à 0,3 s, pleine à 1 s (18 et 60 images, severe.json > combos > charge)
		{"severe_charge", {.25f, .4f, 1.1f, 1.9f}, [&](FBSVfxSim&) { ChargeBegin(3); }, [&](FBSVfxSim& S, float T) { ChargeStep(S, T, 2); }, {}, true},
		{"severe_charge_depart", {.9f, 1.13f, 1.18f, 1.28f}, [&](FBSVfxSim&) { ChargeBegin(6); }, [&](FBSVfxSim& S, float T) {
			const int Tick = static_cast<int>(T * 60.f + .5f);
			if (Tick < 66) { ChargeStep(S, T, 5); }
			const FVector Palm = SevereChargeHand(C, FVector(0, 0, BodyLift), F), Muzzle(60, 0, 120);
			if (Tick == 66) { SevereChargeLaunch(S, C, Palm, F); SevereFan(S, C, Palm, Muzzle, F, 32.f, 1.f, 5); }
			if (Tick >= 66 && Tick < 88) { for (int I = -2; I <= 2; ++I) { const FVector D(std::cos(I * .14f), std::sin(I * .14f), 0); SevereBolt(S, C, 40 + I, SevereFanPath(C, Muzzle + D * ((Tick - 66) * 40.), Muzzle, Palm), D); } } }, {}, true},
		{"severe_charge_5", {.25f, .4f, 1.1f, 1.9f}, [&](FBSVfxSim&) { ChargeBegin(6); }, [&](FBSVfxSim& S, float T) { ChargeStep(S, T, 5); }, {}, true},
		{"severe_crescents", {.1f, .3f, .5f, .7f}, [](FBSVfxSim&) {}, [&](FBSVfxSim& S, float T) {
			SevereCrescent(S, C, 21, FVector(80 + T * 900, 120, 110), F, 1.f, true, false, T);
			SevereCrescent(S, C, 22, FVector(80 + T * 900, -140, 110), F, 1.f, true, true, T);
			SevereCrescent(S, C, 23, FVector(-20, 90, 120), FVector(-.2, 1, 0), 1.f, false, false, T);
			SevereBolt(S, C, 24, FVector(60 + T * 1100, 0, 100), F); }},
		{"severe_comet", {.05f, .12f, .25f, .4f}, [&](FBSVfxSim& S) { SevereComet(S, C, Z0, FVector(.5, 1, 0), 450.f); }, {}},
		{"breche_swing", {.03f, .08f, .15f, .25f}, [&](FBSVfxSim& S) { BrecheSwing(S, C, Z0, F, 2); }, {}},
		{"breche_disc", {.05f, .15f, .3f, .5f}, [&](FBSVfxSim& S) { BrecheDisc(S, C, Z0, F, 400.f, .3f, 1.f); }, {}},
		// Vus de la caméra de jeu : le Bond emporte Brèche à 11 m/s, son onde reste au départ ; un coup, à la même échelle, pour comparer
		{"breche_leap", {.03f, .09f, .15f, .3f}, [&](FBSVfxSim& S) { BrecheBegin(); BrecheLeap(S, C, Z0, F); }, [&](FBSVfxSim&, float T) { BrecheCam(FVector(T * 1100., 0, std::max(0., 620. * T - 1100. * T * T))); }, {}, true},
		{"breche_leap_coup", {.03f, .09f, .15f, .3f}, [&](FBSVfxSim& S) { BrecheBegin(); BrecheSwing(S, C, Z0, F, 0); BrecheHit(S, C, FVector(250, 60, 0), F, false); }, [&](FBSVfxSim&, float) { BrecheCam(Z0); }, {}, true},
		{"breche_charge", {.22f, .35f, .7f, 1.07f}, [&](FBSVfxSim&) { BrecheBegin(); bBrecheGuard = true; }, [&](FBSVfxSim& S, float T) {
			const FVector At(T * 150., 0, 0); // il avance en chargeant
			BrecheCam(At);
			const int Tick = int(std::lround(T * 60.f)); // cadence du kit : 12 ticks, prête à 18, pleine à 60
			const float Ratio = Tick < 18 ? -1.f : std::min((Tick - 18) / 42.f, 1.f);
			if (Tick > 0 && Tick % 12 == 0) { BrecheCharge(S, C, At, std::max(0.f, Ratio), Tick == 60); }
			for (int Side = -1; Side <= 1; Side += 2)
			{
				const FVector Wall = At + BrecheWall(Side);
				if (Tick == 18) { BrecheChargeReady(S, C, Wall); }
				const float Left = 1.f - std::min((Tick - (Tick >= 60 ? 60 : 18)) / 60.f / C.BrecheMoves.N(TEXT("edge_pop_s")), 1.f);
				BrecheChargeEdge(S, C, Wall, F, Side, -Side * BSBrecheConst::WallGuardOpenRad * 57.29578f, Ratio, Left * Left);
			} }, {}, true},
		{"breche_pull", {.1f, .25f, .4f, .55f}, [&](FBSVfxSim& S) { BrechePull(S, C, Z0, 600.f, .5f); }, {}},
		{"breche_wave", {.05f, .15f, .3f, .5f}, [&](FBSVfxSim& S) { BrecheWave(S, C, Z0, F, 500.f, .35f, 1.f); }, {}},
		{"breche_line", {.08f, .2f, .35f, .6f}, [&](FBSVfxSim& S) { BrecheLine(S, C, Z0, F, 900.f, 200.f); }, {}},
		{"breche_ultime", {.12f, .3f, .5f, .75f}, [&](FBSVfxSim& S) { BrecheDisc(S, C, Z0, F, 830.f, .48f, 1.f); BrecheCitadelWalls(S, C, Z0, F, 830.f, .48f); }, {}},
		{"breche_coup_fort", {.03f, .1f, .2f, .32f}, [&](FBSVfxSim& S) { BrecheHit(S, C, FVector(250, 60, 0), F, true); }, {}},
		{"severe_coup_fort", {.04f, .1f, .18f, .28f}, [&](FBSVfxSim& S) { SevereHit(S, C, FVector(300, 40, 90), F, true); }, {}},
		{"breche_guard", {.1f, .52f, .58f, .7f}, [](FBSVfxSim&) {}, [&](FBSVfxSim& S, float T) {
			BrecheGuard(S, C, Z0, F, .6f);
			if (T > .5f && T < .517f) { BrecheGuardHit(S, C, Z0, F, true); } }},
		{"breche_ram", {.05f, .12f, .2f, .35f}, [&](FBSVfxSim& S) { BrecheRam(S, C, Z0, F); BrecheLaunch(S, C, FVector(0, 200, 90), F, true); }, {}},
		{"breche_citadel", {.15f, .35f, .55f, .8f}, [&](FBSVfxSim& S) { BrecheCitadelRise(S, C, Z0, F, .7f); }, {}},
		{"demain_kick", {.03f, .08f, .14f, .22f}, [&](FBSVfxSim& S) { DemainKick(S, C, Z0, F, 2, true); }, {}},
		{"demain_elan_echo", {.034f, .1f, .167f, .22f}, [&](FBSVfxSim& S) { D9Foe(FVector(560, 0, 0), true); D9.Reset(); HeroAt = FVector(467, 0, 0); D9Eye(); D9.Echo(S, C, Z0, HeroAt, 120.f); FBSDemainTarget Foe; Foe.Feet = D9FoeAt; Foe.RadiusCm = 32.f; FBSDemainFx::EchoHit(S, C, F, Foe, Cam); }, {}},
		// Vus de la vraie caméra de jeu (3,9 m derrière, 10° vers le bas) : ce qui barre l'écran ne se voit que d'ici
		{"jeu_tempete", {.04f, .12f, .2f, .32f}, [&](FBSVfxSim& S) { BrecheCam(FVector(0, 0, 0)); FantassinStormRelease(S, C, FVector(0, 0, 50), Z0, F, 8); }, {}},
		{"jeu_citadelle", {.15f, .3f, .5f, .75f}, [&](FBSVfxSim& S) { BrecheCam(FVector(0, 0, 0)); BrecheDisc(S, C, Z0, F, 830.f, .48f, 1.f); BrecheCitadelWalls(S, C, Z0, F, 830.f, .48f); }, {}},
		{"jeu_demain_ultime", {.05f, .12f, .25f, .4f}, [&](FBSVfxSim& S) { BrecheCam(FVector(0, 0, 0)); DemainUltimate(S, C, Z0, 0.f); }, {}},
		{"jeu_demain_coup", {.03f, .08f, .14f, .22f}, [&](FBSVfxSim& S) { BrecheCam(FVector(0, 0, 0)); DemainKick(S, C, Z0, F, 0, false); }, {}},
		{"jeu_demain_coup_2", {.03f, .08f, .14f, .22f}, [&](FBSVfxSim& S) { BrecheCam(FVector(0, 0, 0)); DemainKick(S, C, Z0, F, 1, false); }, {}},
		{"jeu_severe_coup_2", {.03f, .08f, .14f, .22f}, [&](FBSVfxSim& S) { BrecheCam(FVector(0, 0, 0)); const FVector Palm = FVector(0, 0, 135) + F * 45.0 + BSVfxMath::Yaw(F, -90.f) * 42.0; SevereCast(S, C, Z0, F, false, false, &Palm); }, {}},
		{"jeu_breche_belier", {.05f, .15f, .3f, .5f}, [&](FBSVfxSim& S) { BrecheCam(FVector(0, 0, 0)); BrecheRam(S, C, Z0, F); }, {}},
		{"jeu_severe_onde", {.08f, .2f, .4f, .6f}, [&](FBSVfxSim& S) { BrecheCam(FVector(0, 0, 0)); SevereWave(S, C, Z0, F, 1000.f, 40.f, .4f, false); }, {}},
		{"demain_echo", {.04f, .1f, .2f, .35f}, [&](FBSVfxSim& S) { DemainEcho(S, C, FVector(350, 0, 0), F, 250.f); DemainMark(S, C, FVector(350, 0, 210)); }, {}},
		{"demain_dive", {.05f, .12f, .25f, .35f}, [&](FBSVfxSim& S) { DemainDive(S, C, FVector(250, 0, 0), 300.f, true); }, {}},
		{"demain_prepa", {.15f, .35f, .55f, .75f}, [&](FBSVfxSim& S) { DemainWindup(S, C, FVector(300, 0, 0), .6f); }, {}},
		{"execution_fantassin", {.03f, .1f, .22f, .4f}, [&](FBSVfxSim& S) { BossFoe(FVector(660, 0, 0)); BossExecution(S, C, TEXT("fantassin"), FVector(660, 0, 0), FVector(510, 0, 280), F, 560.f, 150.f); }, {}},
		{"execution_severe", {.03f, .1f, .22f, .4f}, [&](FBSVfxSim& S) { BossFoe(FVector(660, 0, 0)); BossExecution(S, C, TEXT("severe"), FVector(660, 0, 0), FVector(510, 0, 280), F, 560.f, 150.f); }, {}},
		{"execution_demain_9", {.03f, .1f, .22f, .4f}, [&](FBSVfxSim& S) { BossFoe(FVector(660, 0, 0)); BossExecution(S, C, TEXT("demain_9"), FVector(660, 0, 0), FVector(510, 0, 280), F, 560.f, 150.f); }, {}},
		{"execution_breche", {.03f, .1f, .22f, .4f}, [&](FBSVfxSim& S) { BossFoe(FVector(660, 0, 0)); BossExecution(S, C, TEXT("breche"), FVector(660, 0, 0), FVector(510, 0, 280), F, 560.f, 150.f); }, {}},
		{"demain_ult", {.05f, .12f, .25f, .4f}, [&](FBSVfxSim& S) { DemainUltimate(S, C, FVector(300, 0, 0), 500.f); }, {}},
		{"demain_step", {.04f, .1f, .16f, .3f}, [&](FBSVfxSim& S) { DemainStep(S, C, FVector(0, -250, 0), FVector(100, 200, 0)); }, {}},
		// Demain-9, effets tenus : la vraie vitesse du dash (30 m/s, 10 images), de la percée (34 m/s) et la charge entière
		{"demain_dash_avant", {.05f, .1f, .167f, .3f}, [&](FBSVfxSim& S) { D9.Reset(); D9.Dash(S, C, Z0, F); }, [&](FBSVfxSim& S, float T) { D9Run(S, T, F, 3000.f, true); }},
		{"demain_dash_cote", {.05f, .1f, .167f, .3f}, [&](FBSVfxSim& S) { D9.Reset(); D9.Dash(S, C, FVector(100, -250, 0), FVector(0, 1, 0)); D9Base = FVector(100, -250, 0); }, [&](FBSVfxSim& S, float T) { D9Run(S, T, FVector(0, 1, 0), 3000.f, true); }},
		{"demain_percee_touche", {.034f, .1f, .15f, .2f}, [&](FBSVfxSim& S) { D9Chain(S, Z0, F); D9Foe(FVector(620, 0, 0), true); }, [&](FBSVfxSim& S, float T) { D9Run(S, T, F, 3400.f, false); }},
		{"demain_percee_ratee", {.034f, .1f, .15f, .2f}, [&](FBSVfxSim& S) { D9Chain(S, Z0, F); D9Foe(FVector(710, 260, 0), false); }, [&](FBSVfxSim& S, float T) { D9Run(S, T, F, 3400.f, false); }},
		{"demain_percee_cote", {.034f, .1f, .15f, .2f}, [&](FBSVfxSim& S) { const FVector Way = FVector(.3, 1, 0).GetSafeNormal(); D9Chain(S, FVector(100, -250, 0), Way); D9Foe(FVector(100, -250, 0) + Way * 620., true); }, [&](FBSVfxSim& S, float T) { D9Run(S, T, FVector(.3, 1, 0).GetSafeNormal(), 3400.f, false); }},
		{"demain_elan", {.034f, .1f, .15f, .2f}, [&](FBSVfxSim&) { D9.Reset(); D9Base = Z0; D9.LungeStart(Z0, F, true, 120.f, false); D9Foe(FVector(560, 0, 0), true); }, [&](FBSVfxSim& S, float T) { D9Run(S, T, F, 2800.f, false); }},
		// Le Contremaître (7,8 m, rayon 1,9 m) : l'étoile reste au bout du pied
		{"demain_percee_boss", {.034f, .1f, .15f, .2f}, [&](FBSVfxSim& S) { D9Chain(S, Z0, F); D9Foe(FVector(780, 0, 0), true); D9FoeR = 190.f; D9FoeH = 780.f;
			Props = [] { Box(FVector(780, 0, 0), 150.f, 190.f, 0.f, 620.f, FLinearColor(.2f, .06f, .05f)); Box(FVector(780, 0, 0), 70.f, 70.f, 620.f, 780.f, FLinearColor(.2f, .06f, .05f)); }; }, [&](FBSVfxSim& S, float T) { D9Run(S, T, F, 3400.f, false); }},
		{"demain_pas", {.034f, .1f, .16f, .25f}, [&](FBSVfxSim& S) { D9.Reset(); HeroAt = FVector(100, 230, 0); DemainStep(S, C, FVector(100, -250, 0), HeroAt); D9.Leap(S, C, FVector(100, -250, 0), HeroAt); }, [&](FBSVfxSim& S, float) {
			D9Eye(); FBSDemainFxFrame Fr; Fr.Feet = HeroAt; Fr.Camera = Cam; D9.Step(S, C, Fr, 1.f / 60.f); }},
		{"demain_charge", {.25f, .45f, .65f, .85f}, [&](FBSVfxSim&) { D9.Reset(); }, [&](FBSVfxSim& S, float T) {
			D9Eye(); FBSDemainFxFrame Fr; Fr.bCharging = true; Fr.ChargeRatio = T < .25f ? -1.f : FMath::Min((T - .25f) / .55f, 1.f); D9.Step(S, C, Fr, 1.f / 60.f); }},
		{"demain_ancre", {.1f, .5f, .9f, 1.2f}, [&](FBSVfxSim& S) { D9.Reset(); S.SetAnchor(FBSDemainFx::AnchorKey, FVector(150, 160, 0), C.DemainRamp.Body); }, [&](FBSVfxSim& S, float T) {
			D9Eye(); FBSDemainFxFrame Fr; Fr.bAnchor = true; Fr.AnchorLeft = 1.f - T / 1.35f; D9.Step(S, C, Fr, 1.f / 60.f); }},
		{"arrivee_faille", {.4f, 1.1f, 2.3f, 3.f}, [](FBSVfxSim&) {}, [&](FBSVfxSim& S, float T) {
			const int32 Beat = static_cast<int32>(T / .32f);
			if (T > .6f && T < 2.2f && Beat != static_cast<int32>((T - 1.f / 60.f) / .32f)) { BSArrivalFx::RiftTremor(S, C, RiftCfg, RiftAt, FVector(0, 1, 0), (T - .6f) / 1.6f); }
			if (T >= 2.2f && T < 2.217f) { BSArrivalFx::RiftEmerge(S, C, RiftCfg, RiftAt, FVector(-1, 0, 0)); } },
			[&](FBSVfxMesh& G, FBSVfxMesh& D) {
				BSArrivalFx::FRift R;
				R.Foot = RiftAt; R.Toward = FVector(-1, 0, 0); R.TimeS = TimeS; R.Open = BSBossArrival::Opening(TimeS, RiftCfg); R.EnergyRef = C.Budget.EnergyRef;
				BSArrivalFx::DrawRift(G, D, RiftCfg, R, Cam); }, true, FVector(-620, 90, 260), FVector(1500, 0, 620)},
		// Faille de partie (E19) : à la distance du combat, puis de loin
		{"faille_partie", {.18f, .45f, 1.6f, 3.2f}, [](FBSVfxSim&) {}, [](FBSVfxSim&, float) {}, [&](FBSVfxMesh& G, FBSVfxMesh& D) {
			BSAaaRift::FTear R; R.Foot = FVector(500, 0, 0); R.Toward = FVector(-1, 0, 0); R.AgeS = TimeS; R.EnergyRef = C.Budget.EnergyRef; BSAaaRift::Draw(G, D, C.MatchRift, R, Cam); }, true, FVector(-420, 60, 260), FVector(500, 0, 190)},
		{"faille_partie_loin", {.45f, 1.6f, 3.2f, 3.4f}, [](FBSVfxSim&) {}, [](FBSVfxSim&, float) {}, [&](FBSVfxMesh& G, FBSVfxMesh& D) {
			BSAaaRift::FTear R; R.Foot = FVector(2600, 200, 0); R.Toward = FVector(-1, 0, 0); R.AgeS = TimeS; R.EnergyRef = C.Budget.EnergyRef; R.Fade = TimeS > 3.3f ? .5f : 1.f; BSAaaRift::Draw(G, D, C.MatchRift, R, Cam); }, true, FVector(-420, 60, 260), FVector(900, 0, 120)},
		// La Faille telle que la partie la montre (pierres, rayon de repérage, lumière), à sa taille puis à 0,6 (tutoriel)
		{"portail_hub", {.5f, 1.5f, 2.5f, 3.4f}, [&](FBSVfxSim& S) { S.FloorZ = 0.f; }, [](FBSVfxSim&, float) {}, [&](FBSVfxMesh& G, FBSVfxMesh& D) { HubPortal(G, D); }, true, FVector(500, 0, 300), FVector(1500, 0, 440)},
		{"portail_biais", {.5f, 1.5f, 2.5f, 3.4f}, [&](FBSVfxSim& S) { S.FloorZ = 0.f; }, [](FBSVfxSim&, float) {}, [&](FBSVfxMesh& G, FBSVfxMesh& D) { HubPortal(G, D); }, true, FVector(700, 700, 200), FVector(1500, 0, 440)},
		{"faille_complete", {.45f, 1.2f, 1.6f, 3.2f}, [&](FBSVfxSim& S) { RiftLamp(S, 1.f); }, [](FBSVfxSim&, float) {}, [&](FBSVfxMesh& G, FBSVfxMesh& D) { WholeRift(G, D, 1.f); }, true, FVector(-620, 90, 260), FVector(500, 0, 330)},
		{"faille_tutoriel", {.45f, 1.2f, 1.6f, 3.2f}, [&](FBSVfxSim& S) { RiftLamp(S, .6f); }, [](FBSVfxSim&, float) {}, [&](FBSVfxMesh& G, FBSVfxMesh& D) { WholeRift(G, D, .6f); }, true, FVector(-620, 90, 260), FVector(500, 0, 330)},
		{"arrivee_saut", {.24f, .4f, .8f, 1.4f}, [&](FBSVfxSim& S) { BSArrivalFx::LeapGust(S, C, LeapCfg, FVector(1000, 0, 0)); }, [&](FBSVfxSim& S, float T) {
			if (T >= .18f && T < .196f) { BSArrivalFx::LeapImpact(S, C, LeapCfg, FVector(1000, 0, 0)); } }, {}, true, FVector(-560, 60, 330), FVector(900, 0, 200)},
		{"mort_ventre", {.06f, .3f, .7f, 1.6f}, [&](FBSVfxSim& S) { BSRemains::Splash(S, C, ToadCfg, FVector(1100, 0, 180), FVector(1100, 0, 0), 12.f); }, {}, {}, true, FVector(-560, 60, 330), FVector(900, 0, 200)},
		{"mort_cratere", {.06f, .3f, .7f, 1.6f}, [&](FBSVfxSim& S) { BSRemains::Crash(S, C, ScrapCfg, FVector(1100, 0, 0), 12.f); }, {}, {}, true, FVector(-560, 60, 330), FVector(900, 0, 200)},
		{"mort_arrachement", {.05f, .15f, .35f, .7f}, [&](FBSVfxSim& S) { for (int32 I = 0; I < 4; ++I) { BSRemains::Tear(S, C, C.SignatureOf(TEXT("grand_recycleur")), FVector(900, I < 2 ? 150 : -150, 320 + 40 * (I % 2)), FVector(0, I < 2 ? 1 : -1, .7).GetSafeNormal()); } }, {}, {}, true, FVector(-560, 60, 330), FVector(900, 0, 200)},
		{"mort_choc", {.05f, .15f, .35f, .7f}, [&](FBSVfxSim& S) { BSRemains::Thud(S, C, C.SignatureOf(TEXT("astrarique")), FVector(500, 100, 0), 320.f); BSRemains::Thud(S, C, C.SignatureOf(TEXT("grand_recycleur")), FVector(500, -250, 0), 160.f); }, {}},
		{"mort_fumee", {.4f, 1.2f, 2.4f, 3.4f}, [](FBSVfxSim&) {}, [&](FBSVfxSim& S, float T) {
			const int32 Beat = static_cast<int32>(T / .2f);
			if (Beat != static_cast<int32>((T - 1.f / 60.f) / .2f)) { BSRemains::Puff(S, C, ScrapCfg, TEXT("smoke.2"), FVector(900, 0, 200), T / 9.f); if (T > 1.5f) { BSRemains::Veil(S, C, ScrapCfg, FVector(900, 0, 0), Beat); } } }, {}, true, FVector(-560, 60, 330), FVector(900, 0, 200)},
		{"astral_cadran", {.05f, .15f, .4f, .8f}, [&](FBSVfxSim& S) { for (int I = 0; I < 2; ++I) { const float A = FMath::DegreesToRadians(180.f * static_cast<float>(I) + 270.f);
			BossSector(S, C, C.SignatureFor(TEXT("astrarique"), TEXT("dial")), FVector(700, 0, 0), FVector(FMath::Cos(A), FMath::Sin(A), 0), 1400.f, 90.f); } }, {}},
		{"astral_cadran_phase2", {.05f, .15f, .4f, .8f}, [&](FBSVfxSim& S) { for (int I = 0; I < 3; ++I) { const float A = FMath::DegreesToRadians(120.f * static_cast<float>(I) + 240.f);
			BossSector(S, C, C.SignatureFor(TEXT("astrarique"), TEXT("dial")), FVector(700, 0, 0), FVector(FMath::Cos(A), FMath::Sin(A), 0), 1400.f, 60.f); } }, {}},
		{"astral_ligne", {.05f, .12f, .4f, .8f}, [&](FBSVfxSim& S) { AstralLine(S, C, FVector(250, 200, 0), FVector(1, -.25, 0).GetSafeNormal(), 1400.f, 1.f); }, {}},
		{"astral_rayon", {.1f, .25f, .4f, .6f}, [](FBSVfxSim&) {}, [&](FBSVfxSim& S, float T) { static int N = 0; if (T < .5f && std::fmod(T, .07f) < 1.f / 60.f) { AstralBeam(S, C, FVector(900, -600, 110), FVector(-.3, 1, 0).GetSafeNormal(), 1500.f, 110.f, ++N); } }},
		{"astral_laser", {.05f, .12f, .4f, .8f}, [&](FBSVfxSim& S) { AstralLine(S, C, FVector(900, 0, 0), FVector(-.3, 1, 0).GetSafeNormal(), 900.f, 1.5f); }, {}},
		{"arrivee_terre", {.3f, 1.3f, 1.62f, 2.1f}, [](FBSVfxSim&) {}, [&](FBSVfxSim& S, float T) {
			const int32 Beat = static_cast<int32>(T / .3f);
			if (T < 1.5f && Beat != static_cast<int32>((T - 1.f / 60.f) / .3f)) { BSArrivalFx::GroundPulse(S, C, RisenCfg, FVector(1100, 0, 0), Beat, T / 1.5f); }
			if (T >= 1.5f && T < 1.517f) { BSArrivalFx::GroundBreak(S, C, RisenCfg, FVector(1100, 0, 0)); } }, {}, true, FVector(-560, 60, 330), FVector(900, 0, 200)},
		{"arrivee_porte", {.05f, 1.05f, 1.3f, 1.95f}, [&](FBSVfxSim& S) { DoorModel.Strike(.35f, 0, .8f, 4.f); BSArrivalFx::DoorStrike(S, C, DoorCfg, DoorAt, 0); }, [&](FBSVfxSim& S, float T) {
			DoorModel.Step(1.f / 60.f);
			if (T >= 1.f && T < 1.017f) { DoorModel.Burst(.7f); BSArrivalFx::DoorBurst(S, C, DoorCfg, DoorAt); }
			if (T >= 1.7f && T < 1.717f) { BSArrivalFx::DoorLand(S, C, DoorCfg, DoorAt.At(-3.f, 2.f, 0.f), DoorAt.At(-3.f, 12.f, 0.f)); } },
			[&](FBSVfxMesh& G, FBSVfxMesh&) { BSArrivalFx::DrawForgeGlow(G, DoorCfg, DoorAt, DoorModel.GetBack(), C.Budget.EnergyRef); }, true, FVector(-620, 90, 260), FVector(1300, 0, 420)},
		{"arrivee_assemblage", {.7f, 2.6f, 5.f, 7.f}, [&](FBSVfxSim&) {
			Assembly.GetBuild().SetPartCenters(PartMid);
			Props = [&] {
				const FBSAssembleModel& B = Assembly.GetBuild();
				const auto Cube = [](const FVector& At, float Half, const FLinearColor& Tone) { Box(At, Half, Half, -Half * .8f, Half * .8f, Tone); };
				for (int I = 0; I < 16; ++I) { const FBSBuildPart P = B.Part(I, TimeS); if (P.bOn) { Cube(PartMid[I] + FVector(0, 0, P.Drop * 70.), I == 5 ? 95.f : 52.f, FLinearColor(.09f + P.Heat * .8f, .085f + P.Heat * .25f, .08f)); } }
				for (int I = 0; I < B.PieceNum(); ++I) { const FBSScrapPose P = B.Pose(I, TimeS); if (P.bVisible) { Cube(P.At + FVector(0, 0, 30), (B.HomeOf(I).bBig ? 90.f : 45.f) * P.Scale, FLinearColor(.13f, .115f, .1f)); } }
			}; }, [&](FBSVfxSim& S, float) {
			TArray<FBSArrivalEvent> Ev;
			Assembly.Step(1.f / 60.f, Ev);
			const FBSAssembleModel& B = Assembly.GetBuild();
			for (const FBSArrivalEvent& V : Ev)
			{
				if (V.Kind == EBSArrivalBeat::ScrapWait) { BSArrivalFx::ScrapWait(S, C, BuildCfg, V.At); }
				if (V.Kind == EBSArrivalBeat::ScrapLift) { BSArrivalFx::ScrapLift(S, C, BuildCfg, V.At, B.HomeOf(V.Index).bBig); }
				if (V.Kind == EBSArrivalBeat::ScrapSnap) { BSArrivalFx::ScrapSnap(S, C, BuildCfg, V.At, B.DirOf(V.Index), B.HomeOf(V.Index).bBig); }
				if (V.Kind == EBSArrivalBeat::PartSet) { BSArrivalFx::PartSet(S, C, BuildCfg, V.At); }
				if (V.Kind == EBSArrivalBeat::Join) { BSArrivalFx::Join(S, C, BuildCfg, V.At); }
			}
			if (static_cast<int>(TimeS * 60.f) % 3 == 0) { for (int I = 0; I < B.PieceNum(); ++I) { const FBSScrapPose P = B.Pose(I, TimeS); if (P.bFlying) { BSArrivalFx::ScrapTrail(S, C, BuildCfg, P.At); } } }
			const float Power = B.GetTiming().SpinPower(TimeS, B.PieceNum());
			if (Power > .2f && static_cast<int>(TimeS * 60.f) % 4 == 0) { for (int K = -1; K <= 1; K += 2) { BSArrivalFx::SawSparks(S, C, SawCfg, PartMid[K < 0 ? 14 : 15] + FVector(-20, 80 * K, -30), FVector(-.2, .35 * K, 1), 4, static_cast<int>(TimeS * 60.f) % 60 == 0); } } },
			{}, true, FVector(-620, 90, 260), FVector(1100, 0, 330)},
		// Fin de partie : la vraie caméra du plan tourne autour du héros (volume nu)
		{"fin_victoire", {.05f, .8f, 1.9f, 4.4f}, [&](FBSVfxSim&) { EndBegin(TEXT("victory_stage")); }, [&](FBSVfxSim&, float T) { EndLook(T); },
			[&](FBSVfxMesh& G, FBSVfxMesh& D) { BSEndFx::DrawMotes(G, D, EndAir, FVector(0, 0, 0), TimeS, 3.f, Cam, C.Budget.EnergyRef); }, true, FVector(-430, -160, 260), FVector(0, 0, 150)},
		{"fin_defaite", {.05f, .8f, 1.9f, 4.4f}, [&](FBSVfxSim&) { EndBegin(TEXT("defeat_stage")); }, [&](FBSVfxSim&, float T) { EndLook(T); },
			[&](FBSVfxMesh& G, FBSVfxMesh& D) { BSEndFx::DrawMotes(G, D, EndAir, FVector(0, 0, 0), TimeS, .55f, Cam, C.Budget.EnergyRef); }, true, FVector(-430, -160, 260), FVector(0, 0, 150)},
	};
	Look(FVector(250, 0, 90));
	const int Shard = Argc > 3 ? std::atoi(Argv[3]) : 0, ShardCount = Argc > 4 ? std::atoi(Argv[4]) : 1;
	for (int Index = 0; Index < static_cast<int>(Shots.size()); ++Index)
	{
		const Shot& Sh = Shots[Index];
		if (Index % ShardCount != Shard || (!Only.empty() && Sh.Name.find(Only) == std::string::npos)) { continue; }
		const std::string File = Out + "/" + (Index < 10 ? "0" : "") + std::to_string(Index) + "_" + Sh.Name + "_";
		FBSVfxSim S;
		S.Budget = C.Budget;
		if (const char* Few = std::getenv("BS_DENSITE")) { S.Density = static_cast<float>(std::atof(Few)); } // qualité basse : moins de particules
		Fov = 80.f;
		Cam = Sh.bFar ? Sh.From : FVector(-560, 60, 330);
		Look(Sh.bFar ? Sh.To : FVector(250, 0, 90));
		Props = nullptr;
		HeroAt = FVector(0, 0, 0);
		BodyLift = 0.f;
		if (Sh.Name.rfind("fantassin", 0) == 0)
		{
			// Vraie caméra de jeu (3,9 m, épaule 1,1 m, -10°, 70° vertical) et un petit groupe d'ennemis devant
			const FVector Aim(.9848, 0, -.1736);
			Fov = 102.f;
			Cam = FVector(0, 110, 160) - Aim * 390.0;
			Look(Cam + Aim * 100.0);
			Props = [] {
				for (const FVector& At : {FVector(450, 250, 0), FVector(450, -150, 0), FVector(650, 60, 0), FVector(300, -380, 0), FVector(900, -260, 0)})
				{
					Box(At, 20.f, 28.f, 0.f, 150.f, FLinearColor(.16f, .05f, .05f));
					Box(At, 12.f, 12.f, 152.f, 180.f, FLinearColor(.16f, .05f, .05f));
				}
			};
		}
		const char* Crowd = std::getenv("BS_CROWD");
		if (Crowd && Sh.Name.rfind("geste_", 0) == 0)
		{
			// Objets lus en pleine mêlée : caméra de jeu (3,9 m, épaule 1,1 m, -10°) et BS_CROWD ennemis autour du geste
			const FVector Aim(.9848, 0, -.1736);
			Fov = 102.f;
			Cam = FVector(0, 110, 160) - Aim * 390.0;
			Look(Cam + Aim * 100.0);
			const int Foes = std::atoi(Crowd);
			Props = [Foes, Aim] {
				for (int I = 0; I < Foes; ++I)
				{
					const float A = 2.399963f * I, R = 130.f + 105.f * std::sqrt(static_cast<float>(I));
					const FVector At(330.f + R * std::cos(A), 90.f + R * std::sin(A), 0);
					const FVector To = At - Cam;
					const double Ahead = To.X * Aim.X, Off = std::abs(To.Y);
					if (At.Size() < 110.0 || (Ahead < 330.0 && Off < 150.0)) { continue; }
					Box(At, 20.f, 28.f, 0.f, 150.f, FLinearColor(.16f, .05f, .05f));
					Box(At, 12.f, 12.f, 152.f, 180.f, FLinearColor(.16f, .05f, .05f));
				}
			};
		}
		Sh.Go(S);
		size_t Next = 0;
		for (int I = 1; Next < Sh.Times.size(); ++I)
		{
			TimeS = static_cast<float>(I) / 60.f;
			S.BeginFrame();
			if (Sh.Each) { Sh.Each(S, TimeS); }
			S.Step(1.f / 60.f);
			if (TimeS + 0.001f >= Sh.Times[Next])
			{
				Render(S, (File + std::to_string(Next) + ".raw").c_str(), Sh.Draw);
				++Next;
			}
		}
	}
	return 0;
}
