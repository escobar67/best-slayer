#include "Hub/BSHubWaveFx.h"
#include "Vfx/BSVfxRecipes.h"

namespace BSHubWaveFxDetail
{
	const FVector WaveUp(0.0, 0.0, 1.0);

	FBSVfxEmit Puff(int32 Count, float Speed, float Size, float RadiusCm, float DelayS = 0.f)
	{
		FBSVfxEmit E;
		E.Count = Count;
		E.Speed = Speed;
		E.Size = Size;
		E.Radius = RadiusCm;
		E.DelayS = DelayS;
		return E;
	}

	FVector Around(float Turn)
	{
		const float A = 2.f * PI * Turn;
		return FVector(FMath::Cos(A), FMath::Sin(A), 0.0);
	}

	FLinearColor Red(const FBSVfxConfig& Cfg) { return Cfg.TankSlam.Color(TEXT("light_color")); }
}

void BSHubWaveFx::Omen(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, float Seconds, int32 Id)
{
	using namespace BSHubWaveFxDetail;
	Sim.FloorZ = static_cast<float>(Center.Z);
	const FLinearColor Tint = Red(Cfg);
	constexpr int32 Rifts = 7;
	constexpr int32 Steps = 4;
	constexpr int32 Num = Rifts * Steps;
	for (int32 I = 0; I < Num; ++I)
	{
		// Sept fissures séparées par des vides, chacune part du mannequin et finit à la limite : jamais un cercle tracé
		const int32 Rift = I % Rifts;
		const float Along = static_cast<float>(I / Rifts + 1) / static_cast<float>(Steps);
		const float K = BSVfxMath::Hash(I, 71);
		const float Delay = Seconds * (0.5f * Along + 0.08f * K); // la menace court du centre vers le bord
		const FVector Out = Around((static_cast<float>(Rift) + 0.5f * BSVfxMath::Hash(Rift, 72) + 0.16f * BSVfxMath::Hash(I, 76)) / static_cast<float>(Rifts));
		FBSVfxSpike S;
		S.Base = Center + Out * (RadiusCm * FMath::Lerp(0.28f, 1.f, Along * Along) * FMath::Lerp(0.95f, 1.f, BSVfxMath::Hash(I, 73)));
		S.Dir = (WaveUp + Out * FMath::Lerp(0.25f, 0.6f, BSVfxMath::Hash(I, 74))).GetSafeNormal();
		S.HeightCm = FMath::Lerp(38.f, 62.f, BSVfxMath::Hash(I, 75)) * (0.6f + 1.f * Along);
		S.WidthCm = FMath::Lerp(11.f, 19.f, Along);
		S.Rise = 0.06f;
		S.Hold = FMath::Max(Seconds - Delay - 0.06f, 0.05f);
		S.Fall = 0.08f;
		S.Energy = 2.6f;
		S.Color = BSVfxMath::Mix(Tint, FLinearColor(1.f, 1.f, 1.f), 0.18f);
		S.DelayS = Delay;
		S.Omen = Id;
		Sim.Add(S);
	}
	// Le mannequin se charge : la paille et la poussière frémissent à son pied, de plus en plus fort
	for (int32 I = 0; I < 5; ++I)
	{
		const float K = static_cast<float>(I) / 5.f;
		Sim.Burst(Cfg.Bursts.Debris, Puff(2 + I, 0.35f + 0.25f * K, 0.6f, 45.f, Seconds * K), Center + WaveUp * 8.0, WaveUp, Cfg.Stone);
	}
}

void BSHubWaveFx::Strike(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, bool bBlocked)
{
	using namespace BSHubWaveFxDetail;
	Sim.FloorZ = static_cast<float>(Center.Z);
	const FLinearColor Tint = Red(Cfg);
	const float Reach = bBlocked ? 0.6f : 1.f;
	constexpr int32 Ways = 11;
	for (int32 I = 0; I < Ways; ++I)
	{
		const FVector Out = Around((static_cast<float>(I) + 0.6f * BSVfxMath::Hash(I, 81)) / static_cast<float>(Ways));
		// Trois volées qui s'éloignent : le front court du mannequin jusqu'à la limite
		for (int32 Step = 1; Step <= 3; ++Step)
		{
			const float K = static_cast<float>(Step) / 3.f;
			const FVector At = Center + Out * (RadiusCm * Reach * 0.85f * K) + WaveUp * 10.0;
			Sim.Burst(Cfg.Bursts.Smoke, Puff(1, 0.7f, 0.5f + 0.2f * K, 12.f, 0.05f * static_cast<float>(Step - 1)), At, Out + WaveUp * 0.25, Cfg.Soot);
			FBSVfxSpike S;
			S.Base = At;
			S.Dir = (WaveUp + Out * 1.1).GetSafeNormal();
			S.HeightCm = FMath::Lerp(45.f, 80.f, BSVfxMath::Hash(I * 4 + Step, 82)) * (1.15f - 0.35f * K);
			S.WidthCm = 11.f;
			S.Rise = 0.03f;
			S.Hold = 0.03f;
			S.Fall = 0.12f;
			S.Energy = 2.4f;
			S.Color = Tint;
			S.DelayS = 0.05f * static_cast<float>(Step - 1);
			Sim.Add(S);
		}
	}
	Sim.Burst(Cfg.Bursts.Debris, Puff(12, 0.9f, 0.9f, 50.f), Center + WaveUp * 15.0, WaveUp, Cfg.Stone);
	FBSVfxLight L;
	L.At = Center + WaveUp * 80.0;
	L.Color = Tint;
	L.Energy = Cfg.TankSlam.N(TEXT("light_energy"));
	L.RangeCm = RadiusCm * 1.6f;
	L.Rise = 0.02f;
	L.Life = 0.18f;
	Sim.Add(L);
}

void BSHubWaveFx::Straw(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Foot, const FVector& Push, float Power)
{
	using namespace BSHubWaveFxDetail;
	Sim.FloorZ = static_cast<float>(Foot.Z);
	const FLinearColor Wisp(0.50f, 0.41f, 0.25f);
	const FVector Side = FVector::CrossProduct(WaveUp, Push);
	// Deux gerbes de part et d'autre du coup, vers celui qui frappe, puis une plus rare qui suit la lame
	for (const float S : {-1.f, 1.f})
	{
		Sim.Burst(Cfg.Bursts.Debris, Puff(3 + FMath::RoundToInt(5.f * Power), 0.5f + 0.5f * Power, 0.45f, 9.f), At, (Side * S - Push * 0.6 + WaveUp * 0.7).GetSafeNormal(), Wisp);
	}
	Sim.Burst(Cfg.Bursts.Debris, Puff(2 + FMath::RoundToInt(4.f * Power), 0.8f + 0.5f * Power, 0.4f, 6.f), At, (Push + WaveUp * 0.5).GetSafeNormal(), Wisp);
	Sim.Burst(Cfg.Bursts.Smoke, Puff(1, 0.4f, 0.3f + 0.25f * Power, 10.f), At, WaveUp, FLinearColor(0.36f, 0.32f, 0.25f));
}
