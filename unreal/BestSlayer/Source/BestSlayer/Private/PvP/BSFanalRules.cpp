#include "PvP/BSFanalRules.h"

namespace BSFanalRulesImpl
{
	int32 CountBelow(float Ratio, const TArray<float>& Steps)
	{
		int32 N = 0;
		for (const float At : Steps)
		{
			if (Ratio <= At) { ++N; }
		}
		return N;
	}

	float Toward(float From, float To, float MaxStep)
	{
		return From + FMath::Clamp(To - From, -MaxStep, MaxStep);
	}
}

float BSFanalRules::NotchHeight(int32 Notch, const FBSFanalLookConfig& Cfg)
{
	const float N = static_cast<float>(FMath::Max(1, Cfg.RiftNotches));
	return FMath::Lerp(Cfg.RiftMinM, Cfg.RiftMaxM, FMath::Clamp(static_cast<float>(Notch) / N, 0.f, 1.f));
}

int32 BSFanalRules::NotchFor(float Pressure, int32 Current, const FBSFanalLookConfig& Cfg)
{
	const int32 N = FMath::Max(1, Cfg.RiftNotches);
	const float X = FMath::Clamp(Pressure, 0.f, 1.f) * static_cast<float>(N);
	const int32 Up = FMath::FloorToInt(X + 0.0001f);
	if (Up > Current)
	{
		return FMath::Min(Up, N);
	}
	const int32 Down = FMath::CeilToInt(X + Cfg.NotchHysteresis - 0.0001f) - 1;
	return Down < Current ? FMath::Clamp(Down, 0, Current) : Current;
}

float BSFanalRules::FlameHeight(float HealthRatio, const FBSFanalLookConfig& Cfg)
{
	return FMath::Lerp(Cfg.FlameMinM, Cfg.FlameMaxM, FMath::Clamp(HealthRatio, 0.f, 1.f));
}

float BSFanalRules::FlameSize(float HealthRatio, const FBSFanalLookConfig& Cfg)
{
	return FMath::Lerp(Cfg.FlameSizeLow, Cfg.FlameSizeFull, FMath::Clamp(HealthRatio, 0.f, 1.f));
}

float BSFanalRules::Gutter(float HealthRatio, const FBSFanalLookConfig& Cfg)
{
	const float G = FMath::Max(Cfg.GutterBelow, 0.001f);
	return FMath::Clamp((G - HealthRatio) / G, 0.f, 1.f);
}

float BSFanalRules::Wear(float HealthRatio, const FBSFanalLookConfig& Cfg)
{
	return FMath::Clamp((Cfg.WearStart - HealthRatio) / FMath::Max(Cfg.WearStart - Cfg.WearFull, 0.001f), 0.f, 1.f);
}

int32 BSFanalRules::TornPanes(float HealthRatio, int32 Count, const FBSFanalLookConfig& Cfg)
{
	return FMath::Clamp(FMath::RoundToInt(Wear(HealthRatio, Cfg) * static_cast<float>(Count)), 0, Count);
}

int32 BSFanalRules::SmokeLevel(float HealthRatio, const FBSFanalLookConfig& Cfg)
{
	return BSFanalRulesImpl::CountBelow(HealthRatio, Cfg.SmokeAt);
}

int32 BSFanalRules::GaugeLit(float RiftM, const FBSFanalLookConfig& Cfg)
{
	int32 N = 0;
	for (const float F : Cfg.GaugeAt)
	{
		if (RiftM >= FMath::Lerp(Cfg.RiftMinM, Cfg.RiftMaxM, F) - 0.01f) { ++N; }
	}
	return N;
}

bool BSFanalRules::IsOverflowing(float Pressure)
{
	return Pressure >= 1.f;
}

int32 BSFanalRules::SilhouetteStage(float HealthRatio, const FBSFanalLookConfig& Cfg)
{
	return BSFanalRulesImpl::CountBelow(HealthRatio, Cfg.SilhouetteAt);
}

float BSFanalRules::FailleEnergy(float Pressure, const FBSFanalLookConfig& Cfg)
{
	return FMath::Lerp(Cfg.FailleEnergyLow, Cfg.FailleEnergyFull, FMath::Clamp(Pressure, 0.f, 1.f));
}

FBSFanalAnimator::FBSFanalAnimator(const FBSFanalLookConfig& InCfg) : Cfg(InCfg)
{
	Pose.FlameY = BSFanalRules::FlameHeight(1.f, Cfg);
	Pose.RiftY = BSFanalRules::NotchHeight(0, Cfg);
}

const FBSFanalPose& FBSFanalAnimator::Tick(float Dt)
{
	using BSFanalRulesImpl::Toward;
	Time += Dt;
	Jolt = FMath::Max(Jolt - Dt / FMath::Max(Cfg.JoltS, 0.01f), 0.f);
	const float Ratio = bCollapsed ? 0.f : HealthRatio;
	if (bCollapsed)
	{
		CollapseT = FMath::Min(CollapseT + Dt / FMath::Max(Cfg.CollapseS, 0.01f), 1.f);
	}

	const float Flame = Vigil == 1 && !bCollapsed ? 1.f : Ratio;
	DouseT = Toward(DouseT, Vigil == 0 ? 1.f : 0.f, Dt / 0.7f);

	// Flamme : vitesse bornée, vacillement par deux sinus sans rapport entier (jamais un clignotement régulier)
	const float FallSpeed = bCollapsed ? Cfg.FlameSpeedMps * 4.f : Cfg.FlameSpeedMps;
	Pose.FlameY = Toward(Pose.FlameY, bCollapsed ? Cfg.CollapseCradleM : BSFanalRules::FlameHeight(Flame, Cfg), FallSpeed * Dt);
	const float Shake = 0.5f + 0.25f * (FMath::Sin(Time * 11.3f) + FMath::Sin(Time * 17.9f));
	const float Breath = 1.f - BSFanalRules::Gutter(Flame, Cfg) * 0.55f * Shake - 0.05f * FMath::Sin(Time * 7.1f);
	const float Lit = (bCollapsed ? FMath::Max(1.f - CollapseT * 2.f, 0.f) : 1.f) * (1.f - DouseT);
	Pose.FlameScale = BSFanalRules::FlameSize(Flame, Cfg) * Breath * Lit;
	Pose.FlameLight = FMath::Lerp(Cfg.FlameLightLow, Cfg.FlameLightFull, Flame) * Breath * Lit;
	Pose.FlameBend = Jolt;

	// Faille : un cran monte en NotchRiseS
	Notch = BSFanalRules::NotchFor(Pressure, Notch, Cfg);
	const float OneNotch = (Cfg.RiftMaxM - Cfg.RiftMinM) / static_cast<float>(FMath::Max(1, Cfg.RiftNotches));
	Pose.RiftY = Toward(Pose.RiftY, BSFanalRules::NotchHeight(Notch, Cfg), OneNotch * Dt / FMath::Max(Cfg.NotchRiseS, 0.01f));
	Pose.bOverflowing = BSFanalRules::IsOverflowing(Pressure) && !bCollapsed;
	const float Beat = Pose.bOverflowing ? 1.f + Cfg.OverflowPulse * FMath::Sin(Time * 2.f * PI * Cfg.OverflowPulseHz) : 1.f;
	Pose.RiftEnergy = BSFanalRules::FailleEnergy(Pressure, Cfg) * Beat;
	Pose.RiftLight = FMath::Lerp(Cfg.RiftLightLow, Cfg.RiftLightFull, FMath::Clamp(Pressure, 0.f, 1.f)) * Beat;
	Pose.GaugeLit = BSFanalRules::GaugeLit(Pose.RiftY, Cfg);

	// Usure, pinacles, flèche
	Pose.Stage = BSFanalRules::SilhouetteStage(Ratio, Cfg);
	Pose.SmokeLevel = BSFanalRules::SmokeLevel(Ratio, Cfg);
	Pose.Wear = BSFanalRules::Wear(Ratio, Cfg);
	Pose.SpireLeanDeg = Toward(Pose.SpireLeanDeg, Pose.Stage >= 3 ? Cfg.SpireLeanDeg : 0.f, 12.f * Dt);
	// `silhouette_pinnacles` [1, 2] cèdent l'un après l'autre en 0,8 s ; la tour tombée les emporte tous
	for (int32 I = 0; I < 3; ++I)
	{
		const bool bBroken = bCollapsed || (I > 0 && Pose.Stage >= I);
		Pose.Pinnacle[I] = Toward(Pose.Pinnacle[I], bBroken ? 1.f : 0.f, Dt / 0.8f);
	}
	// Chute : accélération puis arrêt net
	Pose.Collapse = CollapseT * CollapseT;
	return Pose;
}
