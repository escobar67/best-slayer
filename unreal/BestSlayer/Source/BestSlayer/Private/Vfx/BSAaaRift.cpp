#include "Vfx/BSAaaRift.h"

#include "Presentation/BSArrivalFx.h"

namespace BSAaaRift
{
	namespace
	{
		/** Ajoute From à To en le ramenant à K autour du pied. */
		void Shrink(const FBSVfxMesh& From, FBSVfxMesh& To, const FVector& Foot, double K)
		{
			const int32 Base = To.Vertices.Num();
			for (const FVector& V : From.Vertices) { To.Vertices.Add(Foot + (V - Foot) * K); }
			for (const int32 I : From.Triangles) { To.Triangles.Add(Base + I); }
			for (const FLinearColor& C : From.Colors) { To.Colors.Add(C); }
			for (const FVector2D& U : From.UVs) { To.UVs.Add(U); }
		}

		float ScaleOf(const FBSVfxSheet& Cfg, float SizeK) { return FMath::Max(Cfg.N(TEXT("draw_scale"), 0.42f) * SizeK, 0.01f); }
	}

	float Opening(const FBSVfxSheet& Cfg, float AgeS, float Fade)
	{
		const float Wake = FMath::Clamp(AgeS / FMath::Max(Cfg.N(TEXT("open_s"), 0.7f), 0.05f), 0.f, 1.f);
		const float Breath = 1.f - Cfg.N(TEXT("breath"), 0.06f) * (0.5f + 0.5f * FMath::Sin(AgeS * 2.6f));
		return Wake * Wake * (3.f - 2.f * Wake) * Breath * FMath::Clamp(Fade, 0.f, 1.f);
	}

	float HeightCm(const FBSVfxSheet& Cfg, float SizeK)
	{
		return (Cfg.N(TEXT("portal.length"), 9.f) + Cfg.N(TEXT("portal.lift"), 0.5f)) * 100.f * ScaleOf(Cfg, SizeK);
	}

	float Turn(const FBSVfxSheet& Cfg, float YawDeg, float WantedDeg, float Dt)
	{
		float Off = FMath::Fmod(WantedDeg - YawDeg, 360.f);
		if (Off > 180.f) { Off -= 360.f; }
		if (Off < -180.f) { Off += 360.f; }
		return YawDeg + Off * (1.f - FMath::Exp(-Cfg.N(TEXT("turn_speed"), 2.2f) * FMath::Max(Dt, 0.f)));
	}

	void Draw(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FBSVfxSheet& Cfg, const FTear& Tear, const FVector& Camera)
	{
		const float Open = Opening(Cfg, Tear.AgeS, Tear.Fade);
		if (Open <= 0.002f)
		{
			return;
		}
		const double K = static_cast<double>(ScaleOf(Cfg, Tear.SizeK));
		BSArrivalFx::FRift Big;
		Big.Foot = Tear.Foot;
		Big.Toward = Tear.Toward;
		Big.Open = Open;
		Big.TimeS = Tear.AgeS;
		Big.EnergyRef = Tear.EnergyRef;
		FBSVfxMesh BigGlow, BigDust;
		// Même réduction pour l'œil : les traits tournés vers la caméra le restent
		BSArrivalFx::DrawRift(BigGlow, BigDust, Cfg, Big, Tear.Foot + (Camera - Tear.Foot) * (1.0 / K));
		Shrink(BigGlow, Glow, Tear.Foot, K);
		Shrink(BigDust, Dust, Tear.Foot, K);
		// Trait vers le ciel, né de la pointe : la Faille se repère de l'autre bout de l'arène
		const FVector Top = Tear.Foot + FVector(0, 0, static_cast<double>(HeightCm(Cfg, Tear.SizeK) * 0.97f));
		const float High = Cfg.N(TEXT("beam_height"), 15.f) * 100.f;
		const FVector Side = FVector::CrossProduct(FVector(0, 0, 1), Top - Camera).GetSafeNormal();
		const FLinearColor Violet = Cfg.Color(TEXT("color"));
		constexpr int32 Steps = 10;
		for (int32 Layer = 0; Layer < 2; ++Layer)
		{
			const double Wide = static_cast<double>(Cfg.N(Layer == 0 ? TEXT("beam_width") : TEXT("beam_core"), Layer == 0 ? 0.42f : 0.09f) * 50.f);
			const float Power = Cfg.N(Layer == 0 ? TEXT("beam_energy") : TEXT("beam_core_energy"), Layer == 0 ? 0.35f : 1.4f) * Open / FMath::Max(Tear.EnergyRef, 0.1f);
			for (int32 I = 0; I < Steps; ++I)
			{
				const float A = static_cast<float>(I) / static_cast<float>(Steps), B = static_cast<float>(I + 1) / static_cast<float>(Steps);
				// Il naît fin dans la déchirure, s'ouvre, puis se perd en montant
				const auto Shape = [&](float T) { return Side * (Wide * static_cast<double>(FMath::Min(0.25f + 5.f * T, 1.f))); };
				const auto Lit = [&](float T) { return BSVfxMath::WithAlpha(Violet, FMath::Clamp(Power * (1.f - T) * (1.f - T) * FMath::Min(0.3f + 6.f * T, 1.f), 0.f, 1.f)); };
				const FVector Pa = Top + FVector(0, 0, static_cast<double>(High * A)), Pb = Top + FVector(0, 0, static_cast<double>(High * B));
				const FVector Wa = Shape(A), Wb = Shape(B);
				const FLinearColor Ca = Lit(A), Cb = Lit(B);
				const float Slide = FMath::Fmod(Tear.AgeS * 0.35f + 0.1f * static_cast<float>(I), 0.89f);
				const double V0 = 10.0 * (3 + Layer) + static_cast<double>(Slide), V1 = V0 + 0.1;
				Glow.Quad(Pa - Wa, Pa + Wa, Pb + Wb, Pb - Wb, Ca, Ca, Cb, Cb, FVector2D(-1.0, V0), FVector2D(1.0, V0), FVector2D(1.0, V1), FVector2D(-1.0, V1));
			}
		}
	}
}
