#pragma once

#include "CoreMinimal.h"

/**
 * Lampes des effets et du héros. En carré inverse, une lampe à une main du corps l'éclaire cent fois trop : tenue, crâne et
 * jambes viraient au blanc. Ici la lumière reste égale tout près puis s'éteint au bord de sa portée, comme dans le jeu Godot,
 * et le héros n'en reçoit jamais plus que HeroLux. Sans moteur : les réglages d'une lampe se posent avec Dress.
 */
namespace BSSoftLamp
{
	/** Exposant de la chute (1 − (d / portée)²) : 80 % à un mètre, 40 % à deux, 14 % à trois, quelle que soit la portée. */
	inline float Falloff(float RangeCm)
	{
		const float M = RangeCm * 0.01f;
		return FMath::Clamp(0.22f * M * M, 2.f, 24.f);
	}

	/** Éclairement le plus fort qu'une lampe d'effet pose sur le héros : une énergie Godot de 1,2 à un mètre. */
	constexpr float HeroLux = 14.f;
	/** Hauteur du corps du héros (cm), pour la distance à la lampe. */
	constexpr float BodyCm = 180.f;

	/** Part de lumière à DistCm. */
	inline float Share(float DistCm, float RangeCm)
	{
		const float K = FMath::Clamp(DistCm / FMath::Max(RangeCm, 1.f), 0.f, 1.f);
		return FMath::Pow(1.f - K * K, Falloff(RangeCm));
	}

	/** Intensité gardée pour que le héros debout sur Feet reste lisible ; loin de lui, celle demandée. */
	inline float Spare(float Intensity, const FVector& At, float RangeCm, const FVector& Feet)
	{
		const FVector Near(Feet.X, Feet.Y, FMath::Clamp(At.Z, Feet.Z, Feet.Z + static_cast<double>(BodyCm)));
		const float Lit = Intensity * Share(static_cast<float>((At - Near).Size()), RangeCm);
		return Lit > HeroLux ? Intensity * HeroLux / Lit : Intensity;
	}

	/** Quitte le carré inverse ; à appeler avant RegisterComponent. */
	template <typename TLamp>
	void Dress(TLamp& Lamp, float RangeCm)
	{
		Lamp.bUseInverseSquaredFalloff = false;
		Lamp.LightFalloffExponent = Falloff(RangeCm);
	}

	/** Portée et chute vont ensemble. */
	template <typename TLamp>
	void Reach(TLamp& Lamp, float RangeCm)
	{
		Lamp.SetAttenuationRadius(RangeCm);
		Lamp.SetLightFalloffExponent(Falloff(RangeCm));
	}
}
