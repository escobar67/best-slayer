#include "Enemies/BSEnemyRules.h"

#include "Data/BSGameDataTypes.h"

#include "Combat/BSCombatMath.h"

bool BSEnemyRules::CanTransition(EBSEnemyPhase From, EBSEnemyPhase To)
{
	using P = EBSEnemyPhase;
	switch (From)
	{
	case P::Spawn:   return To == P::Move || To == P::Stunned || To == P::Dead;
	case P::Move:    return To == P::Windup || To == P::Stunned || To == P::Dead;
	case P::Windup:  return To == P::Active || To == P::Recover || To == P::Stunned || To == P::Dead;
	case P::Active:  return To == P::Recover || To == P::Stunned || To == P::Dead;
	case P::Recover: return To == P::Move || To == P::Stunned || To == P::Dead;
	case P::Stunned: return To == P::Move || To == P::Stunned || To == P::Dead;
	case P::Dead:    return false;
	}
	return false;
}

bool BSEnemyRules::Reached(float Elapsed, float Duration)
{
	return Elapsed + 1e-4f >= Duration;
}

bool BSEnemyRules::IsActing(EBSEnemyPhase Phase)
{
	return Phase == EBSEnemyPhase::Move || Phase == EBSEnemyPhase::Windup
		|| Phase == EBSEnemyPhase::Active || Phase == EBSEnemyPhase::Recover;
}

bool BSEnemyRules::IsDecisionTick(int32 TicksAlive, int32 Interval)
{
	return Interval <= 1 || TicksAlive % Interval == 0;
}

float BSEnemyRules::PrepDuration(float Base, float AffixMult, float U, float MinTelegraph)
{
	const float Raw = Base * AffixMult * (1.f + U);
	const int32 Ticks = FMath::RoundToInt(Raw * TicksPerSecond);
	const int32 MinTicks = FMath::CeilToInt(MinTelegraph * TicksPerSecond - 0.0001f);
	return static_cast<float>(FMath::Max(Ticks, MinTicks)) / TicksPerSecond;
}

bool BSEnemyRules::Interrupts(bool bInWindup, float Knockback, float KnockbackResist, bool bElite, bool bInterruptible, float Threshold)
{
	if (!bInWindup || bElite || !bInterruptible)
	{
		return false;
	}
	// Même recul effectif que le combat (BSCombatMath::EffectiveKnockback : résistance bornée à 0,8).
	return BSCombatMath::EffectiveKnockback(Knockback, KnockbackResist) >= Threshold;
}

bool BSEnemyRules::CanInterruptWindup(bool bWindingUp, bool bElite, bool bBoss, bool bInterruptible)
{
	return bWindingUp && !bElite && !bBoss && bInterruptible;
}

float BSEnemyRules::ShieldMultiplier(const FVector& Forward, const FVector& ToSource, bool bIsArea, bool bLowered, float HalfAngleDeg, float Reduction)
{
	if (bIsArea || bLowered)
	{
		return 1.f;
	}
	const FVector F(Forward.X, Forward.Y, 0.f);
	const FVector T(ToSource.X, ToSource.Y, 0.f);
	// Seuils du jeu Godot en mètres (0,001 et 0,05 m) ; ici en centimètres.
	if (F.Size() < 0.001f || T.Size() < 5.f)
	{
		return 1.f;
	}
	const float AngleDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(F.GetSafeNormal(), T.GetSafeNormal()), -1.f, 1.f)));
	return AngleDeg <= HalfAngleDeg ? 1.f - Reduction : 1.f;
}

bool BSEnemyRules::InWedge(const FVector& Forward, const FVector& ToTarget, float Reach, float HalfAngleDeg)
{
	const FVector F = FVector(Forward.X, Forward.Y, 0.f).GetSafeNormal();
	const FVector T(ToTarget.X, ToTarget.Y, 0.f);
	return T.Size() <= Reach && FVector::DotProduct(T.GetSafeNormal(), F) >= FMath::Cos(FMath::DegreesToRadians(HalfAngleDeg));
}

BSEnemyRules::EBlastCredit BSEnemyRules::BlastCredit(bool bKillerValid, bool bKilledDuringFuse, bool bPusherValid, float PushedAt, float Now, float Window)
{
	if (bKilledDuringFuse && bKillerValid)
	{
		return EBlastCredit::Killer;
	}
	if (bPusherValid && Now - PushedAt <= Window)
	{
		return EBlastCredit::Pusher;
	}
	return EBlastCredit::None;
}

void BSEnemyRules::ScaleAttackCooldown(FBSEnemyData& Data, float Scale)
{
	if (Scale == 1.f)
	{
		return;
	}
	Data.Recover *= Scale;
	if (float* FireInterval = Data.Numbers.Find(FName(TEXT("fire_interval")))) { *FireInterval *= Scale; }
}

bool BSEnemyRules::PetardExplodesOnDeath(bool bFuseLit, bool bKilledByDamage)
{
	return bFuseLit && bKilledByDamage;
}

bool BSEnemyRules::WallSlamArms(const FWallSlam& Cfg, float EffectiveKnockback, bool bFromHero)
{
	return Cfg.bEnabled && bFromHero && EffectiveKnockback >= Cfg.MinKnockback;
}

float BSEnemyRules::WallImpactSpeed(const FVector& Knockback, const FVector& Normal, float MaxNormalZ)
{
	if (FMath::Abs(Normal.Z) > MaxNormalZ)
	{
		return 0.f;
	}
	const FVector N(Normal.X, Normal.Y, 0.0);
	if (N.SizeSquared() < 0.0001)
	{
		return 0.f;
	}
	const FVector Flat(Knockback.X, Knockback.Y, 0.0);
	return static_cast<float>(FMath::Max(-FVector::DotProduct(Flat, N.GetSafeNormal()), 0.0));
}

float BSEnemyRules::WallSlamStun(const FWallSlam& Cfg, float ImpactSpeed, bool bElite)
{
	return ImpactSpeed < Cfg.MinSpeed ? 0.f : (bElite ? Cfg.EliteStun : Cfg.Stun);
}

float BSEnemyRules::StunAfter(bool bAlreadyStunned, float Left, float NewSeconds)
{
	return bAlreadyStunned ? FMath::Max(Left, NewSeconds) : NewSeconds;
}

void FBSSkirt::Touch(const FVector& Desired, const FVector& Normal, const FVector& Position)
{
	const FVector N = FVector(Normal.X, Normal.Y, 0.0).GetSafeNormal();
	const double Speed = FVector(Desired.X, Desired.Y, 0.0).Size();
	if (N.IsNearlyZero() || Speed < 1.0 || Desired.X * N.X + Desired.Y * N.Y >= 0.0)
	{
		return;
	}
	// Nouvelle face, ou contact perdu depuis longtemps : on choisit un côté ; sinon on garde le même
	if (Quiet > MemoryTicks * 3 || N.X * Face.X + N.Y * Face.Y < 0.7)
	{
		const double Along = -N.Y * Desired.X + N.X * Desired.Y;
		if (FMath::Abs(Along) > Speed * 0.1)
		{
			Side = Along > 0.0 ? 1.0 : -1.0;
		}
		else
		{
			const int32 Cell = FMath::FloorToInt(static_cast<float>(Position.X * 0.03 + Position.Y * 0.07));
			Side = (Cell % 2 + 2) % 2 == 0 ? 1.0 : -1.0;
		}
	}
	Face = N;
	TicksLeft = MemoryTicks;
	Quiet = 0;
}

FVector FBSSkirt::Step(const FVector& Desired)
{
	const double Speed = FVector(Desired.X, Desired.Y, 0.0).Size();
	if (Speed < 1.0)
	{
		return Desired;
	}
	++Quiet;
	if (TicksLeft <= 0)
	{
		return Desired;
	}
	--TicksLeft;
	if (Desired.X * Face.X + Desired.Y * Face.Y >= 0.0)
	{
		TicksLeft = 0; // la cible n'est plus derrière l'obstacle
		return Desired;
	}
	return FVector(-Face.Y * Side * Speed, Face.X * Side * Speed, Desired.Z);
}
