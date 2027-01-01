#include "Enemies/BSEnemyTypes.h"
#include "Audio/BSAudioSubsystem.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/SkeletalMeshComponent.h"
#include "TimerManager.h"
#include "Enemies/BSEnemyCues.h"
#include "Enemies/BSEnemyFx.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Vfx/BSAaaWorld.h"
#include "Vfx/BSVfxDanger.h"
#include "Vfx/BSVfxWorld.h"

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
	WindupSwell = 0.2f; // enemy.gd : il gonfle de 20 % en préparant son bond
	LateKind = EBSLateKind::LongReap;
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
	if (SweepHeroes(PrevLocation, GetActorLocation(), BSDangerRules::LungeSweepCm(Brain.T), Data.Damage, Brain.T.Knockback) > 0)
	{
		Brain.NotifyLungeHit();
		BP_OnLungeHit();
	}
}

// ---------------------------------------------------------------- Tank

ABSTank::ABSTank()
{
	EnemyId = TEXT("tank");
	LateKind = EBSLateKind::Recall;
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
	ABSVfxWorld::TankSlam(this, SlamReachCm(), GetSlamHalfAngleDeg());
	UBSAudioSubsystem::Cue(this, TEXT("tank.slam"), GetActorLocation(), EnemyId.ToString());
}

float ABSTank::GetSlamProgress() const
{
	return Phase == EBSEnemyPhase::Active ? 1.f
		: Phase == EBSEnemyPhase::Windup && WindupDuration > 0.f ? FMath::Clamp(PhaseTime / WindupDuration, 0.f, 1.f) : 0.f;
}

void ABSTank::OnIntent(const FBSEnemyIntent& Intent)
{
	if (!Intent.Enters(EBSEnemyPhase::Windup) || IsDead())
	{
		return;
	}
	bConeShown = true;
	ConeFloor.Close();
	ShowOmen(); // le cône naît avec la préparation (tank.gd > _show_mark) et tourne avec lui
	FBSEnemyCue Cue;
	Cue.Kind = EBSEnemyCue::SlamConeOpen;
	Cue.At = GetFeet();
	Cue.Dir = Forward();
	Cue.LengthCm = SlamReachCm();
	Cue.HalfAngleDeg = GetSlamHalfAngleDeg();
	Cue.Seconds = WindupDuration;
	SendCue(Cue);
}

void ABSTank::OnPhaseEntered(EBSEnemyPhase NewPhase)
{
	Super::OnPhaseEntered(NewPhase);
	if (bConeShown && NewPhase != EBSEnemyPhase::Windup && NewPhase != EBSEnemyPhase::Active)
	{
		bConeShown = false;
		HideOmen();
		FBSEnemyCue Cue;
		Cue.Kind = EBSEnemyCue::SlamConeClose;
		Cue.At = GetFeet();
		SendCue(Cue);
	}
}

TArray<FBSAttackZone> ABSTank::DangerZones() const
{
	TArray<FBSAttackZone> Out = Super::DangerZones();
	if (bConeShown && !IsDead())
	{
		Out.Add(FBSAttackZone::Arc(GetFeet(), Forward(), 0.f, SlamReachCm(), GetSlamHalfAngleDeg()));
	}
	return Out;
}

void ABSTank::DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const
{
	// Le coup part du centre du corps, comme WedgeHeroes : mêmes pieds, même axe, même portée, même angle
	const FVector Feet = GetFeet();
	if (!ConeFloor.IsAround(Feet))
	{
		ConeFloor.Open(Feet, SlamReachCm(), FloorProbe());
	}
	// Plusieurs Tanks à la fois : le prochain coup se détache, les voiles ne s'additionnent pas
	TArray<BSEnemyFx::FConeOmen> Cones;
	auto Announce = [&Cones](const ABSTank& Tank)
	{
		BSEnemyFx::FConeOmen Cone;
		Cone.Feet = Tank.GetFeet();
		Cone.Fwd = Tank.Forward();
		Cone.ReachCm = Tank.SlamReachCm();
		Cone.LeftS = Tank.WindupDuration * (1.f - Tank.GetSlamProgress());
		Cones.Add(Cone);
	};
	Announce(*this);
	for (TActorIterator<ABSTank> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->bConeShown)
		{
			Announce(**It);
		}
	}
	BSEnemyFx::SlamCone(Glow, ConeFloor, Feet, Forward(), SlamReachCm(), GetSlamHalfAngleDeg(), GetSlamProgress(), BSEnemyFx::FView{Camera, AIClock(), EnergyRef}, BSVfxDanger::Seen(TelegraphColor),
		BSEnemyFx::ShareCones(Cones, 0));
}

float ABSTank::IncomingMultiplier(const FVector& From, bool bArea) const
{
	const float Mult = BSEnemyRules::ShieldMultiplier(Forward(), From - GetActorLocation(), bArea, IsShieldLowered(),
		Brain.T.ShieldHalfAngle, Brain.T.ShieldReduction);
	if (Mult < 1.f)
	{
		BP_OnShieldBlock(From);
		ABSAaaWorld::ShieldBlock(this, From);
		UBSAudioSubsystem::Cue(this, TEXT("tank.shield_block"), GetActorLocation(), EnemyId.ToString());
	}
	return Mult;
}

// ---------------------------------------------------------------- Pétard

/** Temps où sa coque se voit encore dans la boule de feu (s) : deux à trois images. */
static constexpr float PetardBlownS = 0.045f;

ABSPetard::ABSPetard()
{
	EnemyId = TEXT("petard");
	WindupSwell = 0.3f; // petard.gd : il enfle de 30 % pendant la mèche
	LateKind = EBSLateKind::FourFuses;
}

void ABSPetard::SetupFromData(const FBSEnemyData& D)
{
	Brain.T = FBSPetardTuning::FromData(NumberGetter(D));
}

TArray<FBSAttackZone> ABSPetard::DangerZones() const
{
	TArray<FBSAttackZone> Out = Super::DangerZones();
	if (bFuseLit && !bCross && !IsDead())
	{
		Out.Add(BSDangerRules::OfBlast(GetFeet(), Brain.T.Radius));
	}
	return Out;
}

void ABSPetard::PerformAction(const FBSEnemyIntent& Intent)
{
	if (Intent.Action == EBSEnemyAction::Explode)
	{
		Explode(GetActorLocation(), false);
	}
}

void ABSPetard::OnIntent(const FBSEnemyIntent& Intent)
{
	if (Intent.bFuseTick && !Intent.bDie) // pas de tic après la détonation
	{
		BP_OnFuseTick(Intent.bFirstFuseTick, Intent.FuseProgress);
		UBSAudioSubsystem::Cue(this, FBSAudioRules::FuseCue(Intent.FuseProgress), GetActorLocation(), EnemyId.ToString());
	}
}

void ABSPetard::OnPhaseEntered(EBSEnemyPhase NewPhase)
{
	if (NewPhase != EBSEnemyPhase::Dead)
	{
		bFuseLit = NewPhase == EBSEnemyPhase::Windup;
		bCross = bFuseLit ? IsLateAttacking() : bCross && NewPhase == EBSEnemyPhase::Active;
	}
}

void ABSPetard::PerformLate(const FBSEnemyIntent& Intent)
{
	Explode(GetActorLocation(), false);
}

void ABSPetard::BurnCross(AActor* Credit)
{
	const TArray<FBSAttackZone> Arms = LateZones();
	ShowLateRelease();
	StrikeZones(Arms, LateDamage(), Late.T.KnockbackMS, false, NAME_None);
	// Comme sa boule de feu, la croix blesse les ennemis : on l'attire au milieu des siens, ou on l'y envoie
	TArray<ABSEnemyBase*> Burnt;
	for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
	{
		const FVector Feet = It->GetFeet();
		if (*It != this && !It->IsDead() && !It->IsInvulnerableNow()
			&& Arms.ContainsByPredicate([&Feet](const FBSAttackZone& Arm) { return Arm.Contains(Feet); })
			&& !BSEnemyWorld::CoveredFromArea(GetWorld(), AI.AreaCover, NAME_None, GetFeet(), Feet))
		{
			Burnt.Add(*It);
		}
	}
	for (ABSEnemyBase* Enemy : Burnt)
	{
		BlastEnemy(*Enemy, LateDamage(), Late.T.KnockbackMS, GetActorLocation(), Credit);
	}
}

void ABSPetard::OnDeath(bool bByDamage)
{
	// Godot : tout Pétard tué par des dégâts mèche allumée explose, aussi par l'explosion d'un autre (chaînes)
	if (!BSEnemyRules::PetardExplodesOnDeath(bFuseLit, bByDamage))
	{
		return;
	}
	// Explosion au pas suivant, à l'endroit de la mort (petard.gd) : jamais au milieu du coup du héros qui le tue,
	// et les chaînes de Pétards se propagent d'image en image au lieu de tout résoudre d'un coup.
	const FVector At = GetActorLocation();
	GetWorldTimerManager().SetTimerForNextTick([WeakThis = TWeakObjectPtr<ABSPetard>(this), At]()
	{
		if (WeakThis.IsValid())
		{
			WeakThis->Explode(At, true);
		}
	});
}

void ABSPetard::Explode(const FVector& At, bool bKilledDuringFuse)
{
	if (bExploded)
	{
		return;
	}
	bExploded = true;
	AActor* Credit = this;
	switch (BSEnemyRules::BlastCredit(Killer.IsValid(), bKilledDuringFuse, LastPusher.IsValid(), LastPushAt, AIClock(), Brain.T.CreditWindow))
	{
	case BSEnemyRules::EBlastCredit::Killer: Credit = Killer.Get(); break;
	case BSEnemyRules::EBlastCredit::Pusher: Credit = LastPusher.Get(); break;
	default: break;
	}
	if (bCross)
	{
		BurnCross(Credit);
		return;
	}
	Blast(At, Brain.T.Radius, Data.Damage, true, Brain.T.Knockback, Credit);
	BP_OnExplode(At, Brain.T.Radius);
	ABSVfxWorld::PetardExplode(this, At, Brain.T.Radius);
	// La boule de feu l'emporte : sinon il restait entier, posé devant les flammes, jusqu'à son retrait (0,23 s)
	FTimerHandle Gone;
	GetWorldTimerManager().SetTimer(Gone, [WeakThis = TWeakObjectPtr<ABSPetard>(this)]()
	{
		if (WeakThis.IsValid())
		{
			WeakThis->GetMesh()->SetVisibility(false, true);
		}
	}, PetardBlownS, false);
	UBSAudioSubsystem::Cue(this, TEXT("petard.explode"), At, EnemyId.ToString());
}

// ---------------------------------------------------------------- Tireur

ABSTireur::ABSTireur()
{
	EnemyId = TEXT("tireur");
	ProjectileClass = ABSEnemyProjectile::StaticClass();
	LateKind = EBSLateKind::GuardOrb;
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
		bLineOfSight = !BSEnemyWorld::DecorBlocks(GetWorld(), From, To, this, nullptr, DecorChannel);
	}
	return bLineOfSight;
}

void ABSTireur::PerformAction(const FBSEnemyIntent& Intent)
{
	if (Intent.Action == EBSEnemyAction::Fire)
	{
		Fire(Intent, 0.f);
	}
}

void ABSTireur::PerformLate(const FBSEnemyIntent& Intent)
{
	// L'orbe passe le héros, s'arrête dans son dos et revient sur lui : reculer ne suffit plus
	Fire(Intent, static_cast<float>(TargetOffset().Size()) + Late.T.Gap);
}

void ABSTireur::Fire(const FBSEnemyIntent& Intent, float GuardCm)
{
	if (!ProjectileClass)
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
	Shot.GuardTravel = FMath::Max(GuardCm - MuzzleForwardCm, 0.f);
	Shot.GuardHold = Late.T.HoldS;
	Shot.GuardReturnSpeed = Late.T.ReturnSpeed;
	if (GuardCm > 0.f)
	{
		Shot.Damage *= Late.T.DamageMult;
	}
	Orb->Launch(Shot, Data.DamageType, this);
	Orb->FinishSpawning(Xf);
	BP_OnFire(Orb, Muzzle, Dir);
}
