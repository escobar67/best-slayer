#include "Enemies/BSEnemyBrains.h"

// Logique pure des 4 ennemis de base : mêmes décisions que enemy.gd, tank.gd, petard.gd et enemy_ranged.gd.
// Compilée telle quelle par Unreal (PC) et par g++ dans le cloud (unreal/tools/cloud-tests/run.sh).

namespace
{
	/** Perpendiculaire au sol (tourner autour de la cible). Le sens est tiré au hasard, l'orientation importe peu. */
	FVector Perp(const FVector& Dir) { return FVector(-Dir.Y, Dir.X, 0.0); }

	/** Sous 10 cm, la direction vers la cible n'a plus de sens (Godot : 0,1 m). */
	constexpr float MinAimDistance = 10.f;
}

float FBSEnemyBrain::PrepTime(float Base, IBSEnemyDice& Dice) const
{
	const float U = Dice.Range(-AI.PrepJitter, AI.PrepJitter);
	return BSEnemyRules::PrepDuration(Base, 1.f, U, AI.MinTelegraph);
}

// ---------------------------------------------------------------- Faucheur

FBSEnemyIntent FBSFaucheurBrain::Step(const FBSEnemySense& S, float Dt, IBSEnemyDice& Dice)
{
	FBSEnemyIntent I;
	const FVector To = S.ToTarget;
	const float Dist = static_cast<float>(To.Size());
	switch (S.Phase)
	{
	case EBSEnemyPhase::Move:
		if (!S.bHasTarget)
		{
			return I;
		}
		if (Dist > T.StopDistance)
		{
			I.Velocity = To / Dist * S.MoveSpeed;
		}
		I.FaceDir = To;
		if (Dist < T.TriggerRange && S.bDecisionTick)
		{
			Windup = PrepTime(T.Windup, Dice);
			I.WindupDuration = Windup;
			I.Go(EBSEnemyPhase::Windup);
		}
		break;
	case EBSEnemyPhase::Windup:
		I.FaceDir = To;
		I.SetTelegraph(S.PhaseTime / Windup);
		if (BSEnemyRules::Reached(S.PhaseTime, Windup))
		{
			// Direction figée au départ du bond : esquiver sur le côté pendant la préparation est le contre prévu.
			LungeDir = Dist > MinAimDistance ? To / Dist : S.Forward;
			bHasHit = false;
			bSweepTail = false;
			I.Go(EBSEnemyPhase::Active);
		}
		break;
	case EBSEnemyPhase::Active:
		I.Velocity = LungeDir * T.LungeSpeed;
		if (!bHasHit && S.bHasTarget)
		{
			I.Action = EBSEnemyAction::LungeSweep;
			I.ActionDir = LungeDir;
		}
		if (BSEnemyRules::Reached(S.PhaseTime, T.LungeTime))
		{
			I.Go(EBSEnemyPhase::Recover);
			bSweepTail = true;
		}
		break;
	case EBSEnemyPhase::Recover:
		// Le balayage couvre le pas précédent : le dernier pas du bond se balaie ici, une seule fois
		if (bSweepTail)
		{
			bSweepTail = false;
			if (!bHasHit && S.bHasTarget)
			{
				I.Action = EBSEnemyAction::LungeSweep;
				I.ActionDir = LungeDir;
			}
		}
		if (BSEnemyRules::Reached(S.PhaseTime, S.Recover))
		{
			I.Go(EBSEnemyPhase::Move);
		}
		break;
	default:
		break;
	}
	return I;
}

// ---------------------------------------------------------------- Tank

FBSEnemyIntent FBSTankBrain::Step(const FBSEnemySense& S, float Dt, IBSEnemyDice& Dice)
{
	FBSEnemyIntent I;
	const FVector To = S.ToTarget;
	const float Dist = static_cast<float>(To.Size());
	switch (S.Phase)
	{
	case EBSEnemyPhase::Move:
		if (!S.bHasTarget)
		{
			return I;
		}
		I.FaceDir = To;
		if (Dist < T.TriggerRange && S.bDecisionTick)
		{
			Windup = PrepTime(T.Windup, Dice);
			I.WindupDuration = Windup;
			I.Go(EBSEnemyPhase::Windup);
			return I;
		}
		I.Velocity = To / FMath::Max(Dist, 1.f) * S.MoveSpeed;
		break;
	case EBSEnemyPhase::Windup:
		// Lourd : il pivote à mi-vitesse, puis son orientation est figée (on peut le contourner avant le coup).
		if (S.PhaseTime < Windup * T.TurnLockFraction)
		{
			I.FaceDir = To;
			I.FaceRate = 0.5f;
		}
		I.SetTelegraph(S.PhaseTime / Windup);
		if (BSEnemyRules::Reached(S.PhaseTime, Windup))
		{
			I.Go(EBSEnemyPhase::Active);
			I.Action = EBSEnemyAction::Slam;
			I.ActionDir = S.Forward;
		}
		break;
	case EBSEnemyPhase::Active:
		if (BSEnemyRules::Reached(S.PhaseTime, T.SlamTime))
		{
			I.Go(EBSEnemyPhase::Recover);
		}
		break;
	case EBSEnemyPhase::Recover:
		if (BSEnemyRules::Reached(S.PhaseTime, S.Recover))
		{
			I.Go(EBSEnemyPhase::Move);
		}
		break;
	default:
		break;
	}
	return I;
}

// ---------------------------------------------------------------- Pétard

float FBSPetardBrain::BeepInterval(float Progress)
{
	const float P = FMath::Clamp(Progress, 0.f, 1.f);
	return 0.3f + (0.08f - 0.3f) * P;
}

FBSEnemyIntent FBSPetardBrain::Step(const FBSEnemySense& S, float Dt, IBSEnemyDice& Dice)
{
	FBSEnemyIntent I;
	const FVector To = S.ToTarget;
	const float Dist = static_cast<float>(To.Size());
	switch (S.Phase)
	{
	case EBSEnemyPhase::Move:
		if (!S.bHasTarget)
		{
			return I;
		}
		I.FaceDir = To;
		if (Dist < T.FuseRange && S.bDecisionTick)
		{
			Fuse = PrepTime(T.Fuse, Dice);
			I.WindupDuration = Fuse;
			BeepCount = 0;
			BeepLeft = 0.f;
			I.Go(EBSEnemyPhase::Windup);
			return I;
		}
		I.Velocity = To / FMath::Max(Dist, 1.f) * S.MoveSpeed;
		break;
	case EBSEnemyPhase::Windup:
	{
		const float P = FMath::Clamp(S.PhaseTime / Fuse, 0.f, 1.f);
		// Clignotement qui accélère (petard.gd) : la surbrillance alterne plein / faible.
		const float Blink = FMath::Sin(S.PhaseTime * (10.f + 40.f * P));
		I.SetTelegraph(Blink > 0.f ? 1.f : 0.125f);
		BeepLeft -= Dt;
		if (BeepLeft <= 0.f)
		{
			BeepLeft = BeepInterval(P);
			I.bFuseTick = true;
			I.bFirstFuseTick = BeepCount == 0;
			I.FuseProgress = P;
			++BeepCount;
		}
		if (BSEnemyRules::Reached(S.PhaseTime, Fuse))
		{
			I.Go(EBSEnemyPhase::Active);
			I.Action = EBSEnemyAction::Explode;
			I.bDie = true;
		}
		break;
	}
	default:
		break;
	}
	return I;
}

// ---------------------------------------------------------------- Tireur

void FBSTireurBrain::Begin(IBSEnemyDice& Dice)
{
	StrafeSign = Dice.Chance(0.5f) ? 1.f : -1.f;
	FireCooldown = Dice.Range(T.FirstShotMin, T.FirstShotMax);
	Windup = T.Windup;
	LosBlockedTime = 0.f;
}

FBSEnemyIntent FBSTireurBrain::Step(const FBSEnemySense& S, float Dt, IBSEnemyDice& Dice)
{
	FBSEnemyIntent I;
	const FVector To = S.ToTarget;
	const float Dist = static_cast<float>(To.Size());
	// Il garde la cible en joue dans toutes les phases (enemy_ranged.gd > face en tête de _think).
	I.FaceDir = To;
	if (Dist < MinAimDistance || !S.bHasTarget)
	{
		return I;
	}
	const FVector Dir = To / Dist;
	switch (S.Phase)
	{
	case EBSEnemyPhase::Move:
	{
		FireCooldown -= Dt;
		LosBlockedTime = S.bLineOfSight ? 0.f : LosBlockedTime + Dt;
		if (FireCooldown <= 0.f && Dist < T.FireRange() && S.bDecisionTick && S.bLineOfSight)
		{
			Windup = PrepTime(T.Windup, Dice);
			I.WindupDuration = Windup;
			I.Go(EBSEnemyPhase::Windup);
			return I;
		}
		if (!S.bLineOfSight)
		{
			// Pas de ligne de vue : il contourne à pleine vitesse, puis se rapproche franchement.
			I.Velocity = LosBlockedTime >= T.LosRepositionAfter ? Dir * S.MoveSpeed : Perp(Dir) * StrafeSign * S.MoveSpeed;
		}
		else if (Dist > T.MaxDistance)
		{
			I.Velocity = Dir * S.MoveSpeed;
		}
		else if (Dist < T.MinDistance)
		{
			I.Velocity = Dir * -S.MoveSpeed;
		}
		else
		{
			I.Velocity = Perp(Dir) * StrafeSign * S.MoveSpeed * 0.5f;
		}
		break;
	}
	case EBSEnemyPhase::Windup:
		I.SetTelegraph(S.PhaseTime / Windup);
		if (BSEnemyRules::Reached(S.PhaseTime, Windup))
		{
			// Visée au moment du tir : se décaler pendant la préparation reste le contre.
			I.Go(EBSEnemyPhase::Active);
			I.Action = EBSEnemyAction::Fire;
			I.ActionDir = Dir;
			I.Go(EBSEnemyPhase::Recover);
		}
		break;
	case EBSEnemyPhase::Recover:
		if (BSEnemyRules::Reached(S.PhaseTime, S.Recover))
		{
			FireCooldown = T.FireInterval * Dice.Range(1.f - T.FireJitter, 1.f + T.FireJitter);
			if (Dice.Chance(T.StrafeFlipChance))
			{
				StrafeSign = -StrafeSign;
			}
			I.Go(EBSEnemyPhase::Move);
		}
		break;
	default:
		break;
	}
	return I;
}

// ---------------------------------------------------------------- Orbe

FVector FBSOrbState::Advance(float Dt, bool& bAlive)
{
	bStopped = false;
	bReleased = false;
	if (bHolding)
	{
		bAlive = true;
		HoldLeft -= Dt;
		if (BSEnemyRules::Reached(0.f, HoldLeft))
		{
			bHolding = false;
			bReleased = true;
			Speed = GuardReturnSpeed;
		}
		return FVector::ZeroVector;
	}
	Lifetime -= Dt;
	bAlive = !BSEnemyRules::Reached(0.f, Lifetime); // même tolérance d'arrondi que les phases
	if (bAlive && GuardTravel > 0.f)
	{
		const float Leap = FMath::Min(Speed * Dt, GuardTravel);
		GuardTravel -= Leap;
		if (GuardTravel <= 0.01f)
		{
			GuardTravel = 0.f;
			bHolding = true;
			bStopped = true;
			HoldLeft = GuardHold;
		}
		return Direction * Leap;
	}
	return bAlive ? Direction * Speed * Dt : FVector::ZeroVector;
}

void FBSOrbState::AimBack(const FVector& Aim)
{
	const FVector Flat = Aim.GetSafeNormal2D();
	Direction = Flat.IsNearlyZero() ? Direction * -1.0 : Flat;
}

bool FBSOrbState::Reflect(const FVector& NewDirection)
{
	if (bReflected)
	{
		return false;
	}
	const FVector Flat = NewDirection.GetSafeNormal2D();
	Direction = Flat.IsNearlyZero() ? Direction * -1.0 : Flat;
	GuardTravel = 0.f;
	bHolding = false;
	Speed *= ReflectSpeedMult;
	Damage *= ReflectDamageMult;
	Lifetime = ReflectedLifetime;
	bReflected = true;
	return true;
}
