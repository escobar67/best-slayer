#include "Enemies/BSEnemyReaction.h"

float FBSFlinch::Take(const FBSHitReactionTuning& T, float Knockback, bool bFinal)
{
	if (!T.IsOn() || bSteady || Knockback < T.MinKnockback)
	{
		return 0.f;
	}
	const float Seconds = (bFinal ? T.HeavyS : T.LightS) * (1.f - Resist);
	Left = FMath::Max(Left, Seconds);
	Resist += bFinal ? T.GainHeavy : T.GainLight;
	if (Resist >= T.Steady)
	{
		Resist = T.Steady;
		bSteady = true;
	}
	return Seconds;
}

void FBSFlinch::Step(const FBSHitReactionTuning& T, float Dt)
{
	Left = FMath::Max(Left - Dt, 0.f);
	Resist = FMath::Max(Resist - T.DecayPerS * Dt, 0.f);
	if (bSteady && Resist <= T.Release)
	{
		bSteady = false;
	}
}

void FBSPoise::Begin(const FBSPoiseTuning& T)
{
	Tuning = T;
	Left = T.Max;
	Quiet = 0.f;
	Lock = 0.f;
}

bool FBSPoise::Take(float Knockback, bool bFinal, bool bGuarded)
{
	if (!IsOn() || Lock > 0.f || Knockback < Tuning.MinKnockback)
	{
		return false;
	}
	Quiet = 0.f;
	const float Raw = Tuning.HitCost + Knockback * Tuning.PerKnockback;
	const float Wear = bFinal ? FMath::Clamp(Raw, Tuning.FinalMin, Tuning.FinalMax) : FMath::Min(Raw, Tuning.LightMax);
	Left -= Wear * (bGuarded ? Tuning.GuardedShare : 1.f);
	if (Left > 0.f)
	{
		return false;
	}
	Left = 0.f;
	Lock = Tuning.BreakS + Tuning.LockS;
	return true;
}

void FBSPoise::Step(float Dt)
{
	if (!IsOn())
	{
		return;
	}
	Quiet += Dt;
	if (Lock > 0.f)
	{
		// Il se referme pendant le répit : la jauge est pleine quand elle redevient fragile
		Lock = FMath::Max(Lock - Dt, 0.f);
		if (Lock < Tuning.LockS)
		{
			Left = Tuning.Max * (1.f - Lock / FMath::Max(Tuning.LockS, 0.01f));
		}
		return;
	}
	if (Quiet >= Tuning.RegenDelay)
	{
		Left = FMath::Min(Left + Tuning.Max * Dt / Tuning.RegenS, Tuning.Max);
	}
}

int32 FBSPoise::LostPlates() const
{
	return IsOn() ? Plates - FMath::Clamp(FMath::CeilToInt(Share() * static_cast<float>(Plates) - 0.001f), 0, Plates) : 0;
}

bool BSEnemyRules::PushWins(const FVector& Current, const FVector& Fresh, bool bStrongest)
{
	return !bStrongest || Fresh.SizeSquared() >= Current.SizeSquared();
}

BSEnemyRules::EGait BSEnemyRules::GaitOf(const FVector& Velocity, const FVector& Forward, float YawRateDeg, EGait Was)
{
	const FVector Flat(Velocity.X, Velocity.Y, 0.0);
	const double Speed = Flat.Size();
	const bool bWasWalking = Was != EGait::Still && Was != EGait::TurnLeft && Was != EGait::TurnRight;
	if (Speed < (bWasWalking ? 25.0 : 45.0))
	{
		const bool bWasTurning = Was == EGait::TurnLeft || Was == EGait::TurnRight;
		if (FMath::Abs(YawRateDeg) < (bWasTurning ? 35.f : 70.f))
		{
			return EGait::Still;
		}
		return YawRateDeg > 0.f ? EGait::TurnRight : EGait::TurnLeft;
	}
	const double Along = FVector::DotProduct(Flat, Forward) / Speed;
	const double Side = (Forward.X * Flat.Y - Forward.Y * Flat.X) / Speed;
	// Frontière à 45°, repoussée de 8° environ pour la marche déjà en cours
	const bool bWasAlong = Was == EGait::Forward || Was == EGait::Back;
	const double Edge = !bWasWalking ? 0.71 : bWasAlong ? 0.6 : 0.8;
	if (FMath::Abs(Along) >= Edge)
	{
		return Along > 0.0 ? EGait::Forward : EGait::Back;
	}
	return Side > 0.0 ? EGait::Right : EGait::Left;
}
