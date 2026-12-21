#include "Enemies/BSEnemyTypes.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Enemies/BSEnemyProjectile.h"

// Valeurs : enemies.json > types > <id>, lues par les FromData des cerveaux (BSEnemyBrains.h) ; les valeurs par défaut
// sont celles du jeu Godot (même repli). Les décisions sont dans les cerveaux ; ici, seulement ce qui touche le monde.

namespace
{
	/** Lecteur des nombres d'une fiche d'ennemi pour les FromData. */
	auto NumberGetter(const FBSEnemyData& D)
	{
		return [&D](const TCHAR* Key, float Default) { return D.GetNumber(FName(Key), Default); };
	}
}

// ---------------------------------------------------------------- Faucheur

ABSFaucheur::ABSFaucheur()
{
	EnemyId = TEXT("faucheur");
}

void ABSFaucheur::SetupFromData(const FBSEnemyData& D)
{
	Brain.T = FBSFaucheurTuning::FromData(NumberGetter(D));
}

void ABSFaucheur::PerformAction(const FBSEnemyIntent& Intent)
{
	if (Intent.Action != EBSEnemyAction::LungeSweep)
	{
		return;
	}
	// Capsule balayée entre l'ancienne et la nouvelle position (ADR-0004) ; un seul coup par bond.
	if (SweepHeroes(PrevLocation, GetActorLocation(), FMath::Max(Brain.T.HitRadius - 40.f, 30.f), Data.Damage, Brain.T.Knockback) > 0)
	{
		Brain.NotifyLungeHit();
	}
}

// ---------------------------------------------------------------- Tank

ABSTank::ABSTank()
{
	EnemyId = TEXT("tank");
}

void ABSTank::SetupFromData(const FBSEnemyData& D)
{
	Brain.T = FBSTankTuning::FromData(NumberGetter(D));
}

void ABSTank::PerformAction(const FBSEnemyIntent& Intent)
{
	if (Intent.Action != EBSEnemyAction::Slam)
	{
		return;
	}
	WedgeHeroes(Brain.T.SlamReach(), Brain.T.SlamHalfAngle, Data.Damage, Brain.T.SlamKnockback);
	BP_OnSlam();
}

float ABSTank::IncomingMultiplier(const FVector& From, bool bArea) const
{
	const float Mult = BSEnemyRules::ShieldMultiplier(Forward(), From - GetActorLocation(), bArea, IsShieldLowered(),
		Brain.T.ShieldHalfAngle, Brain.T.ShieldReduction);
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
	Brain.T = FBSPetardTuning::FromData(NumberGetter(D));
}

void ABSPetard::PerformAction(const FBSEnemyIntent& Intent)
{
	if (Intent.Action == EBSEnemyAction::Explode)
	{
		Explode();
	}
}

void ABSPetard::OnIntent(const FBSEnemyIntent& Intent)
{
	if (Intent.bFuseTick)
	{
		BP_OnFuseTick(Intent.bFirstFuseTick, Intent.FuseProgress);
	}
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
	Blast(At, Brain.T.Radius, Data.Damage, true, Brain.T.Knockback);
	BP_OnExplode(At, Brain.T.Radius);
}

// ---------------------------------------------------------------- Tireur

ABSTireur::ABSTireur()
{
	EnemyId = TEXT("tireur");
	ProjectileClass = ABSEnemyProjectile::StaticClass();
}

void ABSTireur::SetupFromData(const FBSEnemyData& D)
{
	Brain.T = FBSTireurTuning::FromData(NumberGetter(D));
	// Tirages de départ (sens de rotation, premier tir) sur le flux d'IA de cet ennemi : parties rejouables.
	FBSStreamDice Dice(Rng);
	Brain.Begin(Dice);
}

bool ABSTireur::SenseLineOfSight(bool bDecisionTick)
{
	if (bDecisionTick && Target.IsValid())
	{
		// Rayon buste à buste contre le décor seulement (enemy_ranged.gd > _has_line_of_sight, calque 1).
		const FVector Lift(0.f, 0.f, 100.f - GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		const FVector From = GetActorLocation() + Lift;
		const FVector To = Target->GetActorLocation() + FVector(0.f, 0.f, 100.f - Target->GetSimpleCollisionHalfHeight());
		FCollisionQueryParams Params(SCENE_QUERY_STAT(BSTireurSight), false, this);
		Params.AddIgnoredActor(Target.Get());
		bLineOfSight = !GetWorld()->LineTraceTestByObjectType(From, To, FCollisionObjectQueryParams(ECC_WorldStatic), Params);
	}
	return bLineOfSight;
}

void ABSTireur::PerformAction(const FBSEnemyIntent& Intent)
{
	if (Intent.Action != EBSEnemyAction::Fire || !ProjectileClass)
	{
		return;
	}
	const FVector Dir = FVector(Intent.ActionDir.X, Intent.ActionDir.Y, 0.f).GetSafeNormal();
	const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const FVector Muzzle = Feet + FVector(0.f, 0.f, MuzzleHeightCm) + Dir * MuzzleForwardCm;
	const FTransform Xf(Dir.Rotation(), Muzzle);
	ABSEnemyProjectile* Orb = GetWorld()->SpawnActorDeferred<ABSEnemyProjectile>(ProjectileClass, Xf, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Orb)
	{
		return;
	}
	FBSOrbState Shot;
	Shot.Direction = Dir;
	Shot.Speed = Brain.T.ProjectileSpeed;
	Shot.Damage = Data.Damage; // montée des vagues déjà comprise (BeginPlay)
	Shot.Lifetime = Brain.T.ProjectileLifetime;
	Shot.ReflectSpeedMult = Brain.T.ReflectSpeedMult;
	Shot.ReflectDamageMult = Brain.T.ReflectDamageMult;
	Orb->Launch(Shot, Data.DamageType, this);
	Orb->FinishSpawning(Xf);
	BP_OnFire(Orb, Muzzle, Dir);
}
