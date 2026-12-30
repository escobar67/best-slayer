#include "Vfx/BSHubPortal.h"

namespace BSHubPortal
{
	namespace
	{
		constexpr float FullTurn = 6.2831853f;
		constexpr float DeepCm = 900.f;
		constexpr int32 Around = 48;
		const FVector2D Crisp(0.0, -1.0);
		const FVector2D Solid(0.5, 10.5);

		/** Trait déchiré par le bruit de la matière : travers, long, graine. */
		FVector2D Torn(float Across, float Along, int32 Seed) { return FVector2D(Across, FMath::Clamp(Along, 0.f, 0.999f) + 10.f * static_cast<float>(1 + Seed % 8)); }

		/** L'entonnoir plonge de plus en plus vite vers le cœur. */
		float DepthOf(float R) { return (1.f - R) * (1.f - R) * DeepCm; }
	}

	FVector Seen(const FPortal& Portal, float Angle, float Radius, float DepthCm, const FVector& Camera)
	{
		const FVector Rim = Portal.Heart + Portal.Side * static_cast<double>(FMath::Cos(Angle) * Radius * Portal.HalfWide)
			+ FVector(0, 0, static_cast<double>(FMath::Sin(Angle) * Radius * Portal.HalfTall));
		const double Eye = FVector::DotProduct(Camera - Portal.Heart, Portal.Out);
		if (Eye <= 50.0)
		{
			return Rim;
		}
		// De biais, l'entonnoir perd de la profondeur : son cœur glisse, sans jamais passer derrière l'anneau
		const double X = FVector::DotProduct(Camera - Portal.Heart, Portal.Side) / static_cast<double>(FMath::Max(Portal.HalfWide, 1.f));
		const double Z = (Camera.Z - Portal.Heart.Z) / static_cast<double>(FMath::Max(Portal.HalfTall, 1.f));
		const double Aside = FMath::Sqrt(X * X + Z * Z);
		constexpr double Slide = 0.42;
		const double Room = Aside > Slide ? Slide * Eye / (Aside - Slide) : static_cast<double>(DeepCm);
		const double Depth = static_cast<double>(DepthCm) * FMath::Min(Room / static_cast<double>(DeepCm), 1.0);
		return Camera + (Rim - Portal.Out * Depth - Camera) * (Eye / (Eye + Depth));
	}

	void Draw(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FPortal& Portal, const FVector& Camera)
	{
		if (FVector::DotProduct(Camera - Portal.Heart, Portal.Out) <= 0.0)
		{
			return;
		}
		const float T = Portal.TimeS;
		const FLinearColor Body = Portal.Color;
		const FLinearColor Pale = BSVfxMath::Mix(Body, FLinearColor(1.f, 1.f, 1.f), 0.6f);
		const FLinearColor Deep(Body.R * 0.16f, Body.G * 0.2f, Body.B * 0.34f);
		const auto Lit = [&Portal](const FLinearColor& C, float Energy) { return BSVfxMath::WithAlpha(C, FMath::Clamp(Energy / FMath::Max(Portal.EnergyRef, 0.1f), 0.f, 1.f)); };
		const auto At = [&](float A, float R) { return Seen(Portal, A, R, DepthOf(R), Camera); };

		// 1. Le gouffre : presque noir au fond, teinté vers le bord ; les astres du décor restent devinés derrière
		const float Rings[] = {0.f, 0.3f, 0.62f, 1.f};
		const float Veil[] = {0.95f, 0.92f, 0.8f, 0.55f};
		for (int32 K = 0; K < 3; ++K)
		{
			const FLinearColor In = BSVfxMath::WithAlpha(BSVfxMath::Mix(FLinearColor(0.002f, 0.004f, 0.01f), Deep, 0.08f * static_cast<float>(K)), Veil[K]);
			const FLinearColor Rim = BSVfxMath::WithAlpha(BSVfxMath::Mix(FLinearColor(0.002f, 0.004f, 0.01f), Deep, 0.08f * static_cast<float>(K + 1)), Veil[K + 1]);
			for (int32 I = 0; I < Around; I += 2)
			{
				const float A0 = FullTurn * static_cast<float>(I) / static_cast<float>(Around), A1 = FullTurn * static_cast<float>(I + 2) / static_cast<float>(Around);
				Dust.Quad(At(A0, Rings[K]), At(A1, Rings[K]), At(A1, Rings[K + 1]), At(A0, Rings[K + 1]), In, In, Rim, Rim, Solid, Solid, Solid, Solid);
			}
		}

		// 2. Les bras : larges au bord, ils s'enroulent, s'affinent et s'éteignent vers le fond. Forces et largeurs très inégales : un remous, pas une hélice
		constexpr int32 Arms = 11;
		constexpr int32 Steps = 18;
		for (int32 Arm = 0; Arm < Arms; ++Arm)
		{
			const float Start = FullTurn * (static_cast<float>(Arm) + 0.95f * BSVfxMath::Hash(Arm, 13)) / static_cast<float>(Arms) - T * 0.24f;
			const float Thick = FMath::Lerp(0.025f, 0.17f, FMath::Pow(BSVfxMath::Hash(Arm, 15), 1.6f));
			const float Power = FMath::Lerp(0.1f, 0.62f, BSVfxMath::Hash(Arm, 16)) * (1.f + 0.18f * FMath::Sin(T * 0.7f + 2.f * static_cast<float>(Arm)));
			const FLinearColor Tone = BSVfxMath::Mix(BSVfxMath::Mix(Deep, Body, 0.75f), Pale, 0.3f * BSVfxMath::Hash(Arm, 17));
			for (int32 K = 0; K < Steps; ++K)
			{
				FVector P[2][2];
				FLinearColor C[2];
				float Along[2];
				for (int32 E = 0; E < 2; ++E)
				{
					const float U = static_cast<float>(K + E) / static_cast<float>(Steps);
					const float R = FMath::Lerp(1.f, 0.06f, FMath::Pow(U, 0.8f));
					const float A = Start - FMath::Lerp(2.5f, 3.9f, BSVfxMath::Hash(Arm, 18)) * U - 1.6f * U * U;
					const float H = Thick * (0.25f + 0.75f * R);
					P[E][0] = At(A, FMath::Max(R - H, 0.f));
					P[E][1] = At(A, FMath::Min(R + H * 0.6f, 1.f));
					C[E] = Lit(Tone, Power * (0.1f + 0.9f * R) * FMath::Clamp(U * 7.f, 0.f, 1.f) * FMath::Clamp((1.f - U) * 4.f, 0.f, 1.f));
					Along[E] = U;
				}
				Glow.Quad(P[0][0], P[0][1], P[1][1], P[1][0], C[0], C[0], C[1], C[1], Torn(-1.f, Along[0], Arm), Torn(1.f, Along[0], Arm), Torn(1.f, Along[1], Arm), Torn(-1.f, Along[1], Arm));
			}
		}

		// 3. L'autre bout : une lueur lointaine, qui glisse quand on se déplace
		const FLinearColor Hot = Lit(Pale, 0.8f + 0.1f * FMath::Sin(T * 0.9f));
		const FLinearColor None = BSVfxMath::WithAlpha(Body, 0.f);
		for (int32 I = 0; I < Around; I += 4)
		{
			const float A0 = FullTurn * static_cast<float>(I) / static_cast<float>(Around), A1 = FullTurn * static_cast<float>(I + 4) / static_cast<float>(Around);
			Glow.Tri(At(0.f, 0.f), At(A0, 0.3f), At(A1, 0.3f), Hot, None, None, Crisp, Crisp, Crisp);
		}

		// 4. Poussières d'astres : elles tournent, remontent du fond et grossissent en approchant
		constexpr int32 Motes = 34;
		const FVector Up(0, 0, 1);
		for (int32 I = 0; I < Motes; ++I)
		{
			const float Run = T * FMath::Lerp(0.06f, 0.13f, BSVfxMath::Hash(I, 22)) + BSVfxMath::Hash(I, 23);
			const float U = Run - static_cast<float>(FMath::FloorToInt(Run));
			const float R = FMath::Lerp(0.08f, 0.93f, U * U * 0.6f + 0.4f * U);
			const float A = FullTurn * BSVfxMath::Hash(I, 24) + 3.4f * (1.f - U) - T * 0.12f;
			const double Size = static_cast<double>(FMath::Lerp(1.6f, 7.f, R) * FMath::Lerp(0.5f, 1.3f, BSVfxMath::Hash(I, 25)));
			const FVector C = At(A, R);
			const FLinearColor Shine = Lit(Pale, 2.6f * FMath::Clamp(U * 5.f, 0.f, 1.f) * FMath::Clamp((1.f - U) * 6.f, 0.f, 1.f));
			Glow.Quad(C - Portal.Side * Size, C + Up * Size, C + Portal.Side * Size, C - Up * Size, Shine, Shine, Shine, Shine, Crisp, Crisp, Crisp, Crisp);
		}

		// 5. Le bord : la lumière lèche la pierre par vagues inégales, et retombe vers l'intérieur. Jamais un anneau régulier
		for (int32 I = 0; I < Around; ++I)
		{
			const auto Wave = [&](int32 J)
			{
				const float A = FullTurn * static_cast<float>(J) / static_cast<float>(Around);
				return FMath::Clamp(0.5f + 0.32f * FMath::Sin(3.f * A + T * 0.5f) + 0.26f * FMath::Sin(5.f * A - T * 0.8f + 1.3f), 0.06f, 1.f);
			};
			const float A0 = FullTurn * static_cast<float>(I) / static_cast<float>(Around), A1 = FullTurn * static_cast<float>(I + 1) / static_cast<float>(Around);
			const float W0 = Wave(I), W1 = Wave(I + 1);
			const auto Flat = [&](float A, float R) { return Seen(Portal, A, R, 0.f, Camera); };
			Glow.Quad(Flat(A0, 0.975f - 0.03f * W0), Flat(A1, 0.975f - 0.03f * W1), Flat(A1, 1.f), Flat(A0, 1.f), Lit(Pale, 1.5f * W0), Lit(Pale, 1.5f * W1), Lit(Body, 0.6f * W1), Lit(Body, 0.6f * W0), Crisp, Crisp, Crisp, Crisp);
			Glow.Quad(Flat(A0, 0.9f - 0.22f * W0), Flat(A1, 0.9f - 0.22f * W1), Flat(A1, 0.97f - 0.03f * W1), Flat(A0, 0.97f - 0.03f * W0), None, None, Lit(Body, 0.3f * W1), Lit(Body, 0.3f * W0), Crisp, Crisp, Crisp, Crisp);
		}
	}
}
