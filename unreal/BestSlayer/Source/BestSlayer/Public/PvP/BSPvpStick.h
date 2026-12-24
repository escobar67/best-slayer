#pragma once

#include "CoreMinimal.h"

/**
 * Stick de menu des écrans pleins du PvP, sans moteur. Il ne compte qu'après un vrai retour au neutre : un joueur qui
 * courait encore quand l'écran s'ouvre ne demande rien.
 *
 * Usage : poser X et Y à chaque valeur reçue, puis Step(Dt) à chaque image ; Way() vaut la direction à jouer.
 */
struct FBSPvpStick
{
	enum class EStep : uint8 { None, Press, Repeat };
	enum EWay : int32 { Neutral = -1, Up, Down, Left, Right };

	static constexpr float On = 0.55f;
	static constexpr float Off = 0.35f;
	static constexpr float FirstRepeatS = 0.38f;
	static constexpr float NextRepeatS = 0.12f;
	/** Durée au neutre qui l'arme : la première valeur d'un stick déjà penché arrive une image ou deux après l'ouverture. */
	static constexpr float ArmS = 0.12f;

	float X = 0.f;
	float Y = 0.f;

	int32 Way() const { return Held; }

	EStep Step(float Dt)
	{
		const float Threshold = Held != Neutral || !bArmed ? Off : On;
		int32 Now = Neutral;
		if (FMath::Max(FMath::Abs(X), FMath::Abs(Y)) > Threshold)
		{
			const bool bVertical = FMath::Abs(Y) >= FMath::Abs(X);
			Now = bVertical ? (Y > 0.f ? Up : Down) : (X > 0.f ? Right : Left);
		}
		if (!bArmed)
		{
			Calm = Now == Neutral ? Calm + Dt : 0.f;
			bArmed = Calm >= ArmS;
			return EStep::None;
		}
		if (Now == Neutral)
		{
			Held = Neutral;
			return EStep::None;
		}
		if (Now != Held)
		{
			Held = Now;
			Wait = FirstRepeatS;
			return EStep::Press;
		}
		Wait -= Dt;
		if (Wait > 0.f) { return EStep::None; }
		Wait = NextRepeatS;
		return EStep::Repeat;
	}

private:
	int32 Held = Neutral;
	float Wait = 0.f;
	float Calm = 0.f;
	bool bArmed = false;
};
