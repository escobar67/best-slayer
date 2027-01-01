#include "Vfx/BSAaaRift.h"

namespace BSAaaRift
{
	// Naît avec AgeS : l'éclair tombe (crack_s), puis les lèvres claquent
	float Opening(const FBSVfxSheet& Cfg, float AgeS, float Fade)
	{
		return BSAaaTear::OpenAt(Cfg, AgeS - Cfg.N(TEXT("crack_s"), 0.25f)) * FMath::Clamp(Fade, 0.f, 1.f);
	}

	float HeightCm(const FBSVfxSheet& Cfg, float SizeK) { return BSAaaTear::HeightCm(Cfg, SizeK); }

	float Turn(const FBSVfxSheet& Cfg, float YawDeg, float WantedDeg, float Dt)
	{
		float Off = FMath::Fmod(WantedDeg - YawDeg, 360.f);
		if (Off > 180.f) { Off -= 360.f; }
		if (Off < -180.f) { Off += 360.f; }
		return YawDeg + Off * (1.f - FMath::Exp(-Cfg.N(TEXT("turn_speed"), 2.2f) * FMath::Max(Dt, 0.f)));
	}

	BSAaaTear::FTear AsGate(const FBSVfxSheet& Cfg, const FBSVfxSheet& Rip, const FTear& Tear)
	{
		BSAaaTear::FTear Big;
		Big.Foot = Tear.Foot;
		Big.Toward = Tear.Toward;
		Big.Color = Cfg.Color(TEXT("color"));
		Big.TimeS = Tear.AgeS;
		Big.Crack = BSAaaTear::CrackAt(Rip, Tear.AgeS);
		Big.Open = Opening(Rip, Tear.AgeS, 1.f);
		Big.OpenS = Tear.AgeS - Rip.N(TEXT("crack_s"), 0.25f);
		Big.Fade = Tear.Fade;
		Big.SizeK = Tear.SizeK;
		Big.EnergyRef = Tear.EnergyRef;
		Big.Seed = 2;
		Big.bCalm = Tear.bCalm;
		return Big;
	}

	void Draw(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FBSVfxSheet& Cfg, const FBSVfxSheet& Rip, const FTear& Tear, const FVector& Camera)
	{
		const FLinearColor Violet = Cfg.Color(TEXT("color"));
		if (!Tear.bBeamOnly) { BSAaaTear::Draw(Glow, Dust, Rip, AsGate(Cfg, Rip, Tear), Camera); }
		const float Open = FMath::Clamp(Opening(Rip, Tear.AgeS, Tear.Fade), 0.f, 1.f);
		if (Open <= 0.002f)
		{
			return;
		}
		// Trait vers le ciel, né de la pointe : la Faille se repère de l'autre bout de l'arène
		const FVector Top = Tear.Foot + FVector(0, 0, static_cast<double>(HeightCm(Rip, Tear.SizeK) * 0.97f));
		const float High = Cfg.N(TEXT("beam_height"), 15.f) * 100.f;
		const FVector Side = FVector::CrossProduct(FVector(0, 0, 1), Top - Camera).GetSafeNormal();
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
