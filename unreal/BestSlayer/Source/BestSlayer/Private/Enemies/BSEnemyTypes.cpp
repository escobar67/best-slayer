#include "Enemies/BSEnemyTypes.h"

// Valeurs : enemies.json > types > <id>. Les valeurs par défaut de GetNumber sont celles du jeu Godot (même repli).

// ---------------------------------------------------------------- Faucheur

ABSFaucheur::ABSFaucheur()
{
	EnemyId = TEXT("faucheur");
}

void ABSFaucheur::SetupFromData(const FBSEnemyData& D)
{
	TriggerRangeCm = BSUnits::Meters(D.GetNumber(TEXT("attack_trigger_range"), 3.2f));
	StopDistanceCm = BSUnits::Meters(D.GetNumber(TEXT("stop_distance"), 1.2f));
	WindupBase = D.GetNumber(TEXT("windup"), 0.55f);
	LungeSpeedCm = BSUnits::Meters(D.GetNumber(TEXT("lunge_speed"), 14.f));
	LungeTime = D.GetNumber(TEXT("lunge_time"), 0.2f);
	HitRadiusCm = BSUnits::Meters(D.GetNumber(TEXT("hit_radius"), 1.3f));
	LungeKnockback = D.GetNumber(TEXT("knockback"), 9.f);
	Windup = WindupBase;
}

FVector ABSFaucheur::Think(float Dt)
{
	const FVector ToTarget = TargetOffset();
	const float Dist = ToTarget.Size();
	FVector Desired = FVector::ZeroVector;
	switch (Phase)
	{
	case EBSEnemyPhase::Move:
		if (!HasTarget())
		{
			return FVector::ZeroVector;
		}
		if (Dist > StopDistanceCm)
		{
			Desired = ToTarget / Dist * MoveSpeedCm;
		}
		Face(ToTarget, Dt);
		if (Dist < TriggerRangeCm && IsDecisionTick())
		{
			Windup = PrepTime(WindupBase);
			SetPhase(EBSEnemyPhase::Windup);
		}
		break;
	case EBSEnemyPhase::Windup:
		Face(ToTarget, Dt);
		SetTelegraph(PhaseTime / Windup);
		if (PhaseTime >= Windup)
		{
			LungeDir = Dist > 10.f ? ToTarget / Dist : Forward();
			bHasHit = false;
			SetPhase(EBSEnemyPhase::Active);
		}
		break;
	case EBSEnemyPhase::Active:
		Desired = LungeDir * LungeSpeedCm;
		// Capsule balayée entre l'ancienne et la nouvelle position (ADR-0004) ; un seul coup par bond.
		if (!bHasHit && HasTarget()
			&& SweepHeroes(PrevLocation, GetActorLocation(), FMath::Max(HitRadiusCm - 40.f, 30.f), Data.Damage, LungeKnockback) > 0)
		{
			bHasHit = true;
		}
		if (PhaseTime >= LungeTime)
		{
			SetPhase(EBSEnemyPhase::Recover);
		}
		break;
	case EBSEnemyPhase::Recover:
		if (PhaseTime >= Data.Recover)
		{
			SetPhase(EBSEnemyPhase::Move);
		}
		break;
	default:
		break;
	}
	return Desired;
}

// ---------------------------------------------------------------- Tank

ABSTank::ABSTank()
{
	EnemyId = TEXT("tank");
}

void ABSTank::SetupFromData(const FBSEnemyData& D)
{
	TriggerRangeCm = BSUnits::Meters(D.GetNumber(TEXT("trigger_range"), 2.6f));
	WindupBase = D.GetNumber(TEXT("windup"), 0.8f);
	SlamRangeCm = BSUnits::Meters(D.GetNumber(TEXT("slam_range"), 2.2f));
	SlamHitMarginCm = BSUnits::Meters(D.GetNumber(TEXT("slam_hit_margin"), 0.5f));
	SlamHalfAngle = D.GetNumber(TEXT("slam_half_angle"), 45.f);
	SlamKnockback = D.GetNumber(TEXT("slam_knockback"), 14.f);
	SlamTime = D.GetNumber(TEXT("slam_time"), 0.15f);
	ShieldHalfAngle = D.GetNumber(TEXT("shield_half_angle"), 60.f);
	ShieldReduction = D.GetNumber(TEXT("shield_reduction"), 0.8f);
	TurnLockFraction = FMath::Clamp(D.GetNumber(TEXT("turn_lock_fraction"), 0.55f), 0.f, 1.f);
	Windup = WindupBase;
}

FVector ABSTank::Think(float Dt)
{
	const FVector ToTarget = TargetOffset();
	const float Dist = ToTarget.Size();
	switch (Phase)
	{
	case EBSEnemyPhase::Move:
		if (!HasTarget())
		{
			return FVector::ZeroVector;
		}
		Face(ToTarget, Dt);
		if (Dist < TriggerRangeCm && IsDecisionTick())
		{
			Windup = PrepTime(WindupBase);
			SetPhase(EBSEnemyPhase::Windup);
			return FVector::ZeroVector;
		}
		return ToTarget / FMath::Max(Dist, 1.f) * MoveSpeedCm;
	case EBSEnemyPhase::Windup:
		if (PhaseTime < Windup * TurnLockFraction)
		{
			Face(ToTarget, Dt * 0.5f);
		}
		SetTelegraph(PhaseTime / Windup);
		if (PhaseTime >= Windup)
		{
			SetPhase(EBSEnemyPhase::Active);
			WedgeHeroes(SlamReachCm(), SlamHalfAngle, Data.Damage, SlamKnockback);
			BP_OnSlam();
		}
		break;
	case EBSEnemyPhase::Active:
		if (PhaseTime >= SlamTime)
		{
			SetPhase(EBSEnemyPhase::Recover);
		}
		break;
	case EBSEnemyPhase::Recover:
		if (PhaseTime >= Data.Recover)
		{
			SetPhase(EBSEnemyPhase::Move);
		}
		break;
	default:
		break;
	}
	return FVector::ZeroVector;
}

float ABSTank::IncomingMultiplier(const FVector& From, bool bArea) const
{
	const float Mult = BSEnemyRules::ShieldMultiplier(Forward(), From - GetActorLocation(), bArea, IsShieldLowered(),
		ShieldHalfAngle, ShieldReduction);
	if (Mult < 1.f)
	{
		BP_OnShieldBlock(From);
	}
	return Mult;
}

// ---------------------------------------------------------------- Pétard

ABSPetard::ABSPetard()
{
	EnemyId = TEXT("petard");
}

void ABSPetard::SetupFromData(const FBSEnemyData& D)
{
	FuseRangeCm = BSUnits::Meters(D.GetNumber(TEXT("fuse_range"), 2.5f));
	FuseTime = D.GetNumber(TEXT("fuse"), 1.f);
	RadiusCm = BSUnits::Meters(D.GetNumber(TEXT("radius"), 3.f));
	BlastKnockback = D.GetNumber(TEXT("knockback"), 9.f);
	Fuse = FuseTime;
}

FVector ABSPetard::Think(float Dt)
{
	const FVector ToTarget = TargetOffset();
	const float Dist = ToTarget.Size();
	switch (Phase)
	{
	case EBSEnemyPhase::Move:
		if (!HasTarget())
		{
			return FVector::ZeroVector;
		}
		Face(ToTarget, Dt);
		if (Dist < FuseRangeCm && IsDecisionTick())
		{
			Fuse = PrepTime(FuseTime);
			BeepCount = 0;
			BeepLeft = 0.f;
			SetPhase(EBSEnemyPhase::Windup);
			return FVector::ZeroVector;
		}
		return ToTarget / FMath::Max(Dist, 1.f) * MoveSpeedCm;
	case EBSEnemyPhase::Windup:
	{
		const float T = FMath::Clamp(PhaseTime / Fuse, 0.f, 1.f);
		// Clignotement qui accélère (petard.gd) : la surbrillance alterne plein / faible.
		const float Blink = FMath::Sin(PhaseTime * (10.f + 40.f * T));
		SetTelegraph(Blink > 0.f ? 1.f : 0.125f);
		BeepLeft -= Dt;
		if (BeepLeft <= 0.f)
		{
			BeepLeft = FMath::Lerp(0.3f, 0.08f, T);
			BP_OnFuseTick(BeepCount == 0, T);
			++BeepCount;
		}
		if (PhaseTime >= Fuse)
		{
			SetPhase(EBSEnemyPhase::Active);
			Explode();
			Die(false);
		}
		break;
	}
	default:
		break;
	}
	return FVector::ZeroVector;
}

void ABSPetard::OnPhaseEntered(EBSEnemyPhase NewPhase)
{
	if (NewPhase != EBSEnemyPhase::Dead)
	{
		bFuseLit = NewPhase == EBSEnemyPhase::Windup;
	}
}

void ABSPetard::OnDeath(bool bKilledByHero)
{
	if (BSEnemyRules::PetardExplodesOnDeath(bFuseLit, bKilledByHero))
	{
		Explode();
	}
}

void ABSPetard::Explode()
{
	if (bExploded)
	{
		return;
	}
	bExploded = true;
	const FVector At = GetActorLocation();
	Blast(At, RadiusCm, Data.Damage, true, BlastKnockback);
	BP_OnExplode(At, RadiusCm);
}
