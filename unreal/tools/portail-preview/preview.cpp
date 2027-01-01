// Pose les portes et la Porte de l'Arène sur une vraie capture du jeu, sans moteur (voir preview.sh).
// Le dessin est celui du jeu (Vfx/BSAaaTear, Vfx/BSHubPortal) ; seul le rendu (additif, poussière, lueur au sol) est approché.
#include "Vfx/BSAaaTear.h"
#include "Vfx/BSHubPortal.h"
#include "Vfx/BSVfxConfig.h"
#include "BSVfxTestData.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	struct P3 { float R = 0, G = 0, B = 0; };
	int W = 1920, H = 1080;
	std::vector<P3> Img;
	std::vector<float> Hide; // 1 : devant l'effet (héros, HUD)
	FVector Eye, Fwd, Right, UpV;
	float Focal = 777.f, TimeS = 0.f;
	float Sat(float X) { return X < 0 ? 0 : X > 1 ? 1 : X; }
	float Rnd(float X, float Y) { const float S = std::sin(X * 12.9898f + Y * 78.233f) * 43758.5453f; return S - std::floor(S); }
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

	void Draw(const FBSVfxMesh& M, bool bGlow)
	{
		for (int I = 0; I + 2 < M.Triangles.Num(); I += 3)
		{
			float X[3], Y[3], Z[3], A[3][6];
			bool bOut = false;
			for (int K = 0; K < 3; ++K)
			{
				const int J = M.Triangles[I + K];
				const FVector D = M.Vertices[J] - Eye;
				Z[K] = (float)FVector::DotProduct(D, Fwd);
				if (Z[K] < 12.f) { bOut = true; break; }
				X[K] = W * 0.5f + Focal * (float)FVector::DotProduct(D, Right) / Z[K];
				Y[K] = H * 0.5f - Focal * (float)FVector::DotProduct(D, UpV) / Z[K];
				const FLinearColor& C = M.Colors[J];
				A[K][0] = C.R; A[K][1] = C.G; A[K][2] = C.B; A[K][3] = C.A; A[K][4] = (float)M.UVs[J].X; A[K][5] = (float)M.UVs[J].Y;
			}
			if (bOut) { continue; }
			const float Area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
			if (std::fabs(Area) < 1e-6f) { continue; }
			const int X0 = std::max(0, (int)std::floor(std::min({X[0], X[1], X[2]}))), X1 = std::min(W - 1, (int)std::ceil(std::max({X[0], X[1], X[2]})));
			const int Y0 = std::max(0, (int)std::floor(std::min({Y[0], Y[1], Y[2]}))), Y1 = std::min(H - 1, (int)std::ceil(std::max({Y[0], Y[1], Y[2]})));
			for (int Yy = Y0; Yy <= Y1; ++Yy) for (int Xx = X0; Xx <= X1; ++Xx)
			{
				float Cover = 0, B0s = 0, B1s = 0, B2s = 0;
				for (int S = 0; S < 16; ++S)
				{
					const float Sx = Xx + 0.125f + 0.25f * (S & 3), Sy = Yy + 0.125f + 0.25f * (S >> 2);
					const float B1 = ((Sx - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Sy - Y[0])) / Area, B2 = ((X[1] - X[0]) * (Sy - Y[0]) - (Sx - X[0]) * (Y[1] - Y[0])) / Area, B0 = 1 - B1 - B2;
					if (B0 >= 0 && B1 >= 0 && B2 >= 0) { Cover += 1; B0s += B0; B1s += B1; B2s += B2; }
				}
				if (Cover <= 0) { continue; }
				const float Wa = B0s / Cover / Z[0], Wb = B1s / Cover / Z[1], Wc = B2s / Cover / Z[2], Sum = Wa + Wb + Wc;
				float V[6];
				for (int K = 0; K < 6; ++K) { V[K] = (A[0][K] * Wa + A[1][K] * Wb + A[2][K] * Wc) / Sum; }
				const int At = Yy * W + Xx;
				const float See = Cover / 16.f * (1 - Hide[At]);
				P3& O = Img[At];
				const float Cell = std::floor(V[5] / 10), Vv = V[5] - Cell * 10;
				if (bGlow)
				{
					float K = 1;
					if (V[5] >= 0)
					{
						const float N = Fbm(V[4] * 1.7f + Cell * 7.3f, Vv * 5.f - TimeS * 3.2f + Cell * 3.1f);
						K = Smooth(0.f, 0.4f, (1 - std::fabs(V[4])) + (N - 0.5f) * 1.1f) * (0.35f + 1.1f * Smooth(0.25f, 0.75f, N));
					}
					const float E = V[3] * 8.f * K * See;
					O.R += V[0] * E; O.G += V[1] * E; O.B += V[2] * E;
				}
				else
				{
					const float Pu = V[4] * 2 - 1, Pv = Vv * 2 - 1, N = Fbm(Pu * 1.6f + Cell * 5.7f, Pv * 1.6f + Cell * 2.9f + TimeS * 0.25f), R = std::sqrt(Pu * Pu + Pv * Pv);
					const float K = Sat(V[3] * Smooth(0.f, 0.75f, 1 - R + (N - 0.5f) * 0.9f) * (1.f - Smooth(0.8f, 1.f, R)) * (0.55f + 0.7f * N)) * See;
					O.R += (V[0] * 0.8f - O.R) * K; O.G += (V[1] * 0.8f - O.G) * K; O.B += (V[2] * 0.8f - O.B) * K;
				}
			}
		}
	}

	/** Lampe du repère : elle colore le sol (matière lue dans la capture). */
	void Pool(const FVector& Lamp, const FLinearColor& C, float Power, float RangeCm)
	{
		for (int Y = 0; Y < H; ++Y) for (int X = 0; X < W; ++X)
		{
			const FVector D = Fwd + Right * ((X + 0.5 - W * 0.5) / Focal) - UpV * ((Y + 0.5 - H * 0.5) / Focal);
			if (D.Z > -0.02) { continue; }
			const FVector G = Eye + D * (-Eye.Z / D.Z), L = Lamp - G;
			const float Dist = (float)L.Size();
			if (Dist > RangeCm) { continue; }
			const float F = Power * std::pow(1 - Dist * Dist / RangeCm / RangeCm, 2.f) * (float)(L.Z / Dist) / (Dist * Dist * 1e-4f + 0.4f);
			P3& O = Img[Y * W + X];
			const float Stone = 0.03f + 0.9f * (O.R + O.G + O.B) / 3.f, See = 1 - 0.6f * Hide[Y * W + X];
			O.R += Stone * C.R * F * See; O.G += Stone * C.G * F * See; O.B += Stone * C.B * F * See;
		}
	}
}

// Une ligne par image : sortie fond masque temps | hauteur_oeil tangage | porte|faille|parvis …
int main(int, char** Argv)
{
	FBSFlatJson Vfx;
	if (!BSVfxTestData::LoadVfx(Vfx)) { return 1; }
	FBSVfxSheet Gate, Tear;
	Gate.Take(Vfx, TEXT("gate_tear"), TEXT("gate_tear"));
	Tear.Take(Vfx, TEXT("match_rift.tear"), TEXT("match_rift.tear"));
	std::ifstream List(Argv[1]);
	std::string Line;
	while (std::getline(List, Line))
	{
		std::istringstream In(Line);
		std::string Out, Back, Mask, Kind;
		float High, Pitch;
		if (!(In >> Out >> Back >> Mask >> TimeS >> High >> Pitch)) { continue; }
		Img.assign(W * H, {}); Hide.assign(W * H, 0.f);
		FILE* F = std::fopen(Back.c_str(), "rb");
		if (!F || std::fread(Img.data(), 12, W * H, F) != (size_t)(W * H)) { return 1; }
		std::fclose(F);
		if ((F = std::fopen(Mask.c_str(), "rb"))) { (void)!std::fread(Hide.data(), 4, W * H, F); std::fclose(F); }
		const double A = Pitch * PI / 180.0;
		Eye = FVector(0, 0, High); Fwd = FVector(std::cos(A), 0, -std::sin(A)); Right = FVector(0, 1, 0); UpV = FVector(std::sin(A), 0, std::cos(A));
		const auto Ray = [&](float X, float Y) { return Fwd + Right * ((X - W * 0.5) / Focal) - UpV * ((Y - H * 0.5) / Focal); };
		FBSVfxMesh Glow, Dust;
		while (In >> Kind)
		{
			if (Kind == "parvis")
			{
				// centre et demi-axes à l'écran, distance (cm)
				float X, Y, Hw, Hh, Dist; In >> X >> Y >> Hw >> Hh >> Dist;
				BSHubPortal::FPortal P;
				P.Heart = Eye + Ray(X, Y) * Dist;
				P.Out = FVector(-1, 0, 0); P.Side = FVector(0, 1, 0);
				P.HalfWide = Hw / Focal * Dist; P.HalfTall = Hh / Focal * Dist; P.TimeS = TimeS;
				P.Color = FLinearColor(0.2f, 0.62f, 0.72f);
				BSHubPortal::Draw(Glow, Dust, P, Eye);
				continue;
			}
			// pied à l'écran ; ouverture (s, négatif : annonce) ; sortie (s, négatif : non) ; fermeture ; graine
			float X, Y, Open, Rush, Fade; int Seed; In >> X >> Y >> Open >> Rush >> Fade >> Seed;
			const FVector D = Ray(X, Y);
			BSAaaTear::FTear T;
			T.Foot = Eye + D * (-Eye.Z / D.Z);
			T.Toward = BSVfxMath::Flat(Eye - T.Foot);
			const FBSVfxSheet& Cfg = Kind == "faille" ? Tear : Gate;
			T.Color = BSVfxMath::HexToLinear(Kind == "porte" ? Gate.S(TEXT("color")) : FString("#A45CFF"), FLinearColor(1, 0, 0));
			T.TimeS = TimeS; T.Crack = BSAaaTear::CrackAt(Cfg, TimeS); T.Open = BSAaaTear::OpenAt(Cfg, Open); T.OpenS = Open; T.SurgeS = Rush; T.Fade = Fade; T.Seed = Seed;
			std::printf("%s : %s à %.1f m\n", Out.c_str(), Kind.c_str(), FVector2D(T.Foot.X, T.Foot.Y).Size() / 100);
			Pool(T.Foot + T.Toward * 60.0 + FVector(0, 0, 190), T.Color, (6.f + 26.f * T.Open + 24.f * BSAaaTear::Surge(Cfg, Rush)) * Fade, 720.f);
			BSAaaTear::Draw(Glow, Dust, Cfg, T, Eye);
		}
		std::printf("  sommets : lumière %d, poussière %d\n", Glow.Vertices.Num(), Dust.Vertices.Num());
		Draw(Dust, false); Draw(Glow, true);
		F = std::fopen(Out.c_str(), "wb"); std::fwrite(Img.data(), 12, W * H, F); std::fclose(F);
	}
	return 0;
}
