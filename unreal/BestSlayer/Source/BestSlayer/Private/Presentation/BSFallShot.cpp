#include "Presentation/BSFallShot.h"

namespace
{
	/** Durée de l'avancée lente vers le boss (s) : plus longue que la plus longue chute, elle ne s'arrête jamais à l'image. */
	constexpr float FallPushS = 6.f;

	float FallEase(float U)
	{
		const float K = FMath::Clamp(U, 0.f, 1.f);
		return K * K * (3.f - 2.f * K);
	}
}

TArray<FBSFallShot::FPlace> FBSFallShot::Places()
{
	TArray<FPlace> Out;
	for (const float Lift : {-5.f, 12.f, 26.f})
	{
		for (const float Swing : {32.f, -32.f, 55.f, -55.f, 80.f, -80.f, 115.f, -115.f, 150.f, -150.f})
		{
			FPlace One;
			One.SwingDeg = Swing;
			One.LiftDeg = Lift;
			Out.Add(One);
		}
	}
	return Out;
}

float FBSFallShot::Taste(const FPlace& Place)
{
	// Derrière le boss, le héros disparaît ; de haut, le géant perd sa taille
	return 1.f - 0.37f * FMath::Clamp((FMath::Abs(Place.SwingDeg) - 32.f) / 118.f, 0.f, 1.f) - 0.12f * FMath::Clamp((Place.LiftDeg + 5.f) / 31.f, 0.f, 1.f);
}

float FBSFallShot::Widened(const FRules& Rules, float Share)
{
	const float Half = FMath::Tan(FMath::DegreesToRadians(Rules.FovDeg) * 0.5f) / FMath::Clamp(Share, 0.05f, 1.f);
	return FMath::Min(FMath::RadiansToDegrees(FMath::Atan2(Half, 1.f)) * 2.f, FMath::Max(Rules.FovMaxDeg, Rules.FovDeg));
}

float FBSFallShot::Framed(const FRules& Rules, float Share)
{
	const float Near = FMath::Clamp(Share, 0.f, 1.f);
	const float Kept = Near * FMath::Tan(FMath::DegreesToRadians(Widened(Rules, Near)) * 0.5f) / FMath::Tan(FMath::DegreesToRadians(Rules.FovDeg) * 0.5f);
	// À cadrage égal, le plus de recul : un grand angle collé au corps le déforme
	return FMath::Min(Kept, 1.f) * (0.8f + 0.2f * Near);
}

FBSEndShot::FPose FBSFallShot::At(const FRules& Rules, const FScene& Scene, const FPlace& Place, float T, bool bStill)
{
	const float Tall = FMath::Clamp(Scene.TallCm, Rules.TallMinCm, Rules.TallMaxCm);
	const FVector Apart(Scene.Hero.X - Scene.Boss.X, Scene.Hero.Y - Scene.Boss.Y, 0.0);
	const float Gap = static_cast<float>(Apart.Size());
	const FVector ToHero = Gap > 1.f ? Apart / static_cast<double>(Gap) : FVector(1, 0, 0);
	const float Turn = FMath::DegreesToRadians(Place.SwingDeg);
	const FVector Out(ToHero.X * FMath::Cos(Turn) - ToHero.Y * FMath::Sin(Turn), ToHero.X * FMath::Sin(Turn) + ToHero.Y * FMath::Cos(Turn), 0.0);

	const float Half = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(Rules.FovDeg, 15.f, 100.f)) * 0.5f);
	const float Push = bStill ? 0.f : Rules.PushIn * FallEase(T / FallPushS);
	// Assez loin pour le boss debout, et le héros venu l'achever ne touche pas l'objectif
	// La visée glisse vers le héros : vu de l'autre côté, le boss s'en trouve plus près de l'objectif
	const float Aside = FMath::Min(Gap, 700.f) * 0.3f;
	const float Fit = Tall * 0.5f * Rules.Air / Half * (1.f - Push) + Aside * FMath::Max(-FMath::Cos(Turn), 0.f);
	const float Clear = FMath::Min(Gap, 900.f) * FMath::Max(FMath::Cos(Turn), 0.f) + Rules.HeroRoomCm;
	const float Far = FMath::Max(Fit, Clear);

	const float Down = bStill ? 0.35f : FallEase(T / FMath::Max(Rules.DropS, 0.1f));
	FBSEndShot::FPose Pose;
	Pose.FovDeg = Rules.FovDeg;
	// Un peu vers le héros : il reste dans l'image sans en prendre le milieu
	Pose.Aim = FVector(Scene.Boss.X, Scene.Boss.Y, static_cast<double>(Scene.GroundZ + Tall * FMath::Lerp(Rules.AimUp, Rules.AimDown, Down)))
		+ ToHero * static_cast<double>(Aside);
	const float Up = FMath::DegreesToRadians(Place.LiftDeg);
	Pose.Eye = Pose.Aim + (Out * static_cast<double>(FMath::Cos(Up)) + FVector(0, 0, static_cast<double>(FMath::Sin(Up)))) * static_cast<double>(Far);
	Pose.Eye.Z = FMath::Max(Pose.Eye.Z, static_cast<double>(Scene.GroundZ + Rules.FloorCm));
	return Pose;
}
