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
	}
}
