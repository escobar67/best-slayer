#pragma once

#include "CoreMinimal.h"
#include "Enemies/BSEnemyRules.h"

/**
 * Décision des 4 ennemis de base en LOGIQUE PURE (sans acteur ni monde), portée de enemy.gd (Faucheur), tank.gd,
 * petard.gd et enemy_ranged.gd (Tireur). Un appel de Step = un pas d'IA de 1/60 s.
 *
 * Le cerveau ne voit que ce que l'acteur lui donne (FBSEnemySense : phase, cible, ligne de vue) et répond par une
 * intention (FBSEnemyIntent : vitesse voulue, orientation, télégraphe, changements de phase, action à jouer).
 * L'acteur (ABSFaucheur, ABSTank, ABSPetard, ABSTireur) applique l'intention : balayages, cônes, explosion, tir.
 * Les dégâts restent décidés par la cible (IBSHeroDamageable / IBSHittable), comme Combat.hit dans Godot.
 *
 * Unités : centimètres et cm/s (les JSON sont en m et m/s, convertis par FromData), secondes, X/Y au sol.
 * Le hasard passe par IBSEnemyDice (flux d'IA de l'acteur, graine posée par les vagues) : parties rejouables.
 */

/** Hasard d'IA (enemy_ai) : un flux par ennemi. Les tests en fournissent un scripté. */
class BESTSLAYER_API IBSEnemyDice
{
public:
	virtual ~IBSEnemyDice() = default;
	/** Tirage uniforme dans [Lo ; Hi]. */
	virtual float Range(float Lo, float Hi) = 0;
	/** Vrai avec la probabilité P. */
	virtual bool Chance(float P) = 0;
};

/** Réglages communs (enemies.json racine) utiles à la décision. */
struct BESTSLAYER_API FBSEnemyAITuning
{
	float PrepJitter = 0.15f;
	float MinTelegraph = 0.4f;

	template <typename FGetter>
	static FBSEnemyAITuning FromData(FGetter&& Root)
	{
		FBSEnemyAITuning T;
		T.PrepJitter = Root(TEXT("prep_jitter"), 0.15f);
		T.MinTelegraph = Root(TEXT("min_telegraph"), 0.4f);
		return T;
	}
};

/** Ce que l'ennemi perçoit à ce pas (fourni par l'acteur). */
struct BESTSLAYER_API FBSEnemySense
{
	EBSEnemyPhase Phase = EBSEnemyPhase::Move;
	/** Temps passé dans la phase, ce pas compris (s). */
	float PhaseTime = 0.f;
	bool bHasTarget = false;
	/** Vers la cible, au sol (cm). */
	FVector ToTarget = FVector::ZeroVector;
	/** Avant du corps, au sol, normé. */
	FVector Forward = FVector(1, 0, 0);
	/** R11 : un pas sur DecisionInterval (rayons, décisions d'attaque). */
	bool bDecisionTick = false;
	/** Ligne de vue vers la cible (Tireur), relevée par l'acteur aux pas de décision seulement. */
	bool bLineOfSight = true;
	/** Vitesse de marche (cm/s, enemies.json > speed). */
	float MoveSpeed = 0.f;
	/** Durée de récupération (s, enemies.json > recover). */
	float Recover = 0.f;

	// --- Types spéciaux (BSEnemySpecialBrains.h), en cm ; à zéro pour les autres ---
	/** Pieds de l'ennemi et du héros visé, centre de l'arène. */
	FVector Position = FVector::ZeroVector;
	FVector HeroPos = FVector::ZeroVector;
	FVector ArenaCenter = FVector::ZeroVector;
	/** Soigneur : centre des alliés proches, puis des blessés qu'il peut soigner maintenant. */
	bool bHasAllies = false;
	FVector AlliesCenter = FVector::ZeroVector;
	int32 NumPatients = 0;
	FVector PatientsCenter = FVector::ZeroVector;
	/** A touché le sol ou le décor depuis le pas précédent (piqué du Volant). */
	bool bTouched = false;
};

/** Action ponctuelle à jouer par l'acteur ce pas. */
enum class EBSEnemyAction : uint8
{
	None,
	/** Faucheur : capsule balayée sur le trajet du bond ; appeler NotifyLungeHit si un héros est touché. */
	LungeSweep,
	/** Tank : cône au sol (SlamReach, SlamHalfAngle). */
	Slam,
	/** Pétard : explosion de feu sur tous (héros et ennemis). */
	Explode,
	/** Tireur : orbe tiré dans ActionDir. */
	Fire,
	/** Fissureur : une fissure s'annonce dans l'axe ActionDir. */
	OpenFissure,
	/** Soigneur : les soins partent. */
	Heal,
	/** Volant : balayage du piqué sur le pas écoulé. */
	DiveSweep,
	/** Deuxième attaque, commune à tous les types (BSLateAttack.h). */
	Late,
	/** Bestiaire : le coup part dans ses zones (BSBestiaryBrains.h). */
	StrikeZones
};

/** Réponse du cerveau pour un pas. */
struct BESTSLAYER_API FBSEnemyIntent
{
	/** Vitesse voulue au sol (cm/s). */
	FVector Velocity = FVector::ZeroVector;
	/** Direction à regarder (zéro = garder l'orientation). */
	FVector FaceDir = FVector::ZeroVector;
	/** Vitesse de rotation relative (0,5 = moitié : le Tank lourd pendant sa préparation). */
	float FaceRate = 1.f;
	/** Surbrillance de télégraphe à poser (0..1) si bSetTelegraph. */
	bool bSetTelegraph = false;
	float Telegraph = 0.f;
	/** Phases à enchaîner dans l'ordre ; l'action se joue après la première (ordre du jeu Godot). */
	EBSEnemyPhase Phases[2] = {EBSEnemyPhase::Move, EBSEnemyPhase::Move};
	int32 NumPhases = 0;
	EBSEnemyAction Action = EBSEnemyAction::None;
	FVector ActionDir = FVector::ZeroVector;
	/** Pétard : tic de mèche (son, étincelle) ; bFirstFuseTick = la mèche s'allume. */
	bool bFuseTick = false;
	bool bFirstFuseTick = false;
	float FuseProgress = 0.f;
	/** Durée tirée de la préparation qui commence ce pas (s ; 0 sinon) : son de télégraphe, animation, cône au sol. */
	float WindupDuration = 0.f;
	/** L'ennemi meurt après l'action (le Pétard explose). */
	bool bDie = false;

	void Go(EBSEnemyPhase P)
	{
		if (NumPhases < 2)
		{
			Phases[NumPhases++] = P;
		}
	}
	bool Enters(EBSEnemyPhase P) const
	{
		for (int32 i = 0; i < NumPhases; ++i)
		{
			if (Phases[i] == P)
			{
				return true;
			}
		}
		return false;
	}
	void SetTelegraph(float Amount)
	{
		bSetTelegraph = true;
		Telegraph = FMath::Clamp(Amount, 0.f, 1.f);
	}
};

/** Base des cerveaux : préparation tirée (F2) et réglages communs. */
class BESTSLAYER_API FBSEnemyBrain
{
public:
	virtual ~FBSEnemyBrain() = default;

	/** Un pas de décision (Dt = 1/60 s). Les phases Apparition, Étourdi et Mort sont gérées par l'acteur. */
	virtual FBSEnemyIntent Step(const FBSEnemySense& Sense, float Dt, IBSEnemyDice& Dice) = 0;

	FBSEnemyAITuning AI;

protected:
	/** F2 : préparation tirée autour de Base, arrondie au tick, jamais sous min_telegraph. */
	float PrepTime(float Base, IBSEnemyDice& Dice) const;
};

// ---------------------------------------------------------------- Faucheur

/** enemies.json > types > faucheur (m → cm). */
struct BESTSLAYER_API FBSFaucheurTuning
{
	float TriggerRange = 320.f;
	float StopDistance = 120.f;
	float Windup = 0.55f;
	float LungeSpeed = 1400.f;
	float LungeTime = 0.2f;
	float HitRadius = 130.f;
	float Knockback = 9.f;

	template <typename FGetter>
	static FBSFaucheurTuning FromData(FGetter&& Get)
	{
		FBSFaucheurTuning T;
		T.TriggerRange = Get(TEXT("attack_trigger_range"), 3.2f) * 100.f;
		T.StopDistance = Get(TEXT("stop_distance"), 1.2f) * 100.f;
		T.Windup = Get(TEXT("windup"), 0.55f);
		T.LungeSpeed = Get(TEXT("lunge_speed"), 14.f) * 100.f;
		T.LungeTime = Get(TEXT("lunge_time"), 0.2f);
		T.HitRadius = Get(TEXT("hit_radius"), 1.3f) * 100.f;
		T.Knockback = Get(TEXT("knockback"), 9.f);
		return T;
	}
};

/** Faucheur : poursuit, prévient (rouge), bondit. Un seul coup par bond (ADR-0004). */
class BESTSLAYER_API FBSFaucheurBrain : public FBSEnemyBrain
{
public:
	FBSFaucheurTuning T;

	virtual FBSEnemyIntent Step(const FBSEnemySense& Sense, float Dt, IBSEnemyDice& Dice) override;
	/** Le balayage du bond a touché un héros : plus de balayage jusqu'au prochain bond. */
	void NotifyLungeHit() { bHasHit = true; }

	float CurrentWindup() const { return Windup; }
	const FVector& GetLungeDir() const { return LungeDir; }

private:
	float Windup = 0.55f;
	FVector LungeDir = FVector(1, 0, 0);
	bool bHasHit = false;
	/** Le dernier pas du bond reste à balayer (au 1er pas de récupération). */
	bool bSweepTail = false;
};

// ---------------------------------------------------------------- Tank

/** enemies.json > types > tank (m → cm). */
struct BESTSLAYER_API FBSTankTuning
{
	float TriggerRange = 260.f;
	float Windup = 0.8f;
	float SlamRange = 220.f;
	float SlamHitMargin = 50.f;
	float SlamHalfAngle = 45.f;
	float SlamKnockback = 14.f;
	float SlamTime = 0.15f;
	float ShieldHalfAngle = 60.f;
	float ShieldReduction = 0.8f;
	float TurnLockFraction = 0.55f;

	/** Portée réelle du coup (cm) : celle du cône touché et du télégraphe au sol. */
	float SlamReach() const { return SlamRange + SlamHitMargin; }

	template <typename FGetter>
	static FBSTankTuning FromData(FGetter&& Get)
	{
		FBSTankTuning T;
		T.TriggerRange = Get(TEXT("trigger_range"), 2.6f) * 100.f;
		T.Windup = Get(TEXT("windup"), 0.8f);
		T.SlamRange = Get(TEXT("slam_range"), 2.2f) * 100.f;
		T.SlamHitMargin = Get(TEXT("slam_hit_margin"), 0.5f) * 100.f;
		T.SlamHalfAngle = Get(TEXT("slam_half_angle"), 45.f);
		T.SlamKnockback = Get(TEXT("slam_knockback"), 14.f);
		T.SlamTime = Get(TEXT("slam_time"), 0.15f);
		T.ShieldHalfAngle = Get(TEXT("shield_half_angle"), 60.f);
		T.ShieldReduction = Get(TEXT("shield_reduction"), 0.8f);
		T.TurnLockFraction = FMath::Clamp(Get(TEXT("turn_lock_fraction"), 0.55f), 0.f, 1.f);
		return T;
	}
};

/** Tank : avance face au héros, lève le bouclier puis frappe en cône ; orientation figée en fin de préparation. */
class BESTSLAYER_API FBSTankBrain : public FBSEnemyBrain
{
public:
	FBSTankTuning T;

	virtual FBSEnemyIntent Step(const FBSEnemySense& Sense, float Dt, IBSEnemyDice& Dice) override;
	float CurrentWindup() const { return Windup; }

private:
	float Windup = 0.8f;
};

// ---------------------------------------------------------------- Pétard

/** enemies.json > types > petard (m → cm). */
struct BESTSLAYER_API FBSPetardTuning
{
	float FuseRange = 250.f;
	float Fuse = 1.f;
	float Radius = 300.f;
	float Knockback = 9.f;
	/** Un héros qui l'a poussé depuis moins de credit_window s est crédité des victimes de l'explosion. */
	float CreditWindow = 2.f;

	template <typename FGetter>
	static FBSPetardTuning FromData(FGetter&& Get)
	{
		FBSPetardTuning T;
		T.CreditWindow = Get(TEXT("credit_window"), 2.f);
		T.FuseRange = Get(TEXT("fuse_range"), 2.5f) * 100.f;
		T.Fuse = Get(TEXT("fuse"), 1.f);
		T.Radius = Get(TEXT("radius"), 3.f) * 100.f;
		T.Knockback = Get(TEXT("knockback"), 9.f);
		return T;
	}
};

/** Pétard : fonce, s'arrête à portée de mèche, clignote de plus en plus vite, explose sur tous. */
class BESTSLAYER_API FBSPetardBrain : public FBSEnemyBrain
{
public:
	FBSPetardTuning T;

	virtual FBSEnemyIntent Step(const FBSEnemySense& Sense, float Dt, IBSEnemyDice& Dice) override;
	float CurrentFuse() const { return Fuse; }

	/** Intervalle entre deux tics de mèche (s) à l'avancement T (0..1) : 0,3 s → 0,08 s (petard.gd). */
	static float BeepInterval(float Progress);

private:
	float Fuse = 1.f;
	float BeepLeft = 0.f;
	int32 BeepCount = 0;
};

// ---------------------------------------------------------------- Tireur

/** enemies.json > types > tireur (m → cm). */
struct BESTSLAYER_API FBSTireurTuning
{
	float MinDistance = 700.f;
	float MaxDistance = 1200.f;
	float FireInterval = 2.4f;
	float Windup = 0.6f;
	float ProjectileSpeed = 1100.f;
	float FirstShotMin = 1.f;
	float FirstShotMax = 2.f;
	float FireJitter = 0.2f;
	float StrafeFlipChance = 0.3f;
	float LosRepositionAfter = 3.f;
	float ProjectileLifetime = 4.f;
	float ReflectSpeedMult = 1.8f;
	float ReflectDamageMult = 2.f;
	/** Marge au-delà de la distance max où il tire encore (enemy_ranged.gd : max + 4 m). */
	float FireRangeMargin = 400.f;

	/** Tire seulement si la cible est à moins de cette distance (cm). */
	float FireRange() const { return MaxDistance + FireRangeMargin; }

	template <typename FGetter>
	static FBSTireurTuning FromData(FGetter&& Get)
	{
		FBSTireurTuning T;
		T.MinDistance = Get(TEXT("min_distance"), 7.f) * 100.f;
		T.MaxDistance = Get(TEXT("max_distance"), 12.f) * 100.f;
		T.FireInterval = Get(TEXT("fire_interval"), 2.4f);
		T.Windup = Get(TEXT("windup"), 0.6f);
		T.ProjectileSpeed = Get(TEXT("projectile_speed"), 11.f) * 100.f;
		// Tableau [min, max] du JSON : le lecteur range chaque élément sous « <clé>_<index> ».
		T.FirstShotMin = Get(TEXT("first_shot_delay_0"), 1.f);
		T.FirstShotMax = Get(TEXT("first_shot_delay_1"), 2.f);
		T.FireJitter = Get(TEXT("fire_jitter"), 0.2f);
		T.StrafeFlipChance = Get(TEXT("strafe_flip_chance"), 0.3f);
		T.LosRepositionAfter = Get(TEXT("los_reposition_after"), 3.f);
		T.ProjectileLifetime = Get(TEXT("projectile_lifetime"), 4.f);
		T.ReflectSpeedMult = Get(TEXT("reflect_speed_mult"), 1.8f);
		T.ReflectDamageMult = Get(TEXT("reflect_damage_mult"), 2.f);
		return T;
	}
};

/**
 * Tireur : garde ses distances (recule, avance ou tourne autour à mi-vitesse), s'illumine en vert acide puis crache
 * un orbe lent. Sans ligne de vue, il tourne à pleine vitesse puis se rapproche franchement après los_reposition_after.
 * Premier tir après first_shot_delay, puis tous les fire_interval ± fire_jitter. Vise au moment du tir.
 */
class BESTSLAYER_API FBSTireurBrain : public FBSEnemyBrain
{
public:
	FBSTireurTuning T;

	/** Tirages de départ (sens de rotation, délai du premier tir), à appeler une fois à l'apparition. */
	void Begin(IBSEnemyDice& Dice);

	virtual FBSEnemyIntent Step(const FBSEnemySense& Sense, float Dt, IBSEnemyDice& Dice) override;

	float GetFireCooldown() const { return FireCooldown; }
	float GetStrafeSign() const { return StrafeSign; }
	float CurrentWindup() const { return Windup; }
	float GetLosBlockedTime() const { return LosBlockedTime; }

private:
	float FireCooldown = 1.5f;
	float StrafeSign = 1.f;
	float Windup = 0.6f;
	float LosBlockedTime = 0.f;
};

// ---------------------------------------------------------------- Orbe du Tireur

/**
 * Orbe du Tireur (projectile.gd) en logique pure : vole tout droit, s'éteint au bout de sa durée de vie ;
 * un coup d'épée le RENVOIE une fois (vitesse × reflect_speed_mult, dégâts × reflect_damage_mult, 3 s de vie),
 * il ne touche alors plus que les ennemis.
 */
struct BESTSLAYER_API FBSOrbState
{
	FVector Direction = FVector(1, 0, 0);
	/** cm/s */
	float Speed = 1100.f;
	float Damage = 10.f;
	float Lifetime = 4.f;
	float ReflectSpeedMult = 1.8f;
	float ReflectDamageMult = 2.f;
	bool bReflected = false;

	/**
	 * Orbe de garde (Tireur, deuxième attaque) : elle file GuardTravel cm, s'arrête GuardHold s, vise, puis repart à
	 * GuardReturnSpeed. GuardTravel à 0 : une orbe ordinaire. Un renvoi du héros annule tout.
	 */
	float GuardTravel = 0.f;
	float GuardHold = 0.f;
	float GuardReturnSpeed = 0.f;
	/** Arrêtée en l'air ; temps restant avant qu'elle reparte. */
	bool bHolding = false;
	float HoldLeft = 0.f;
	bool IsGuard() const { return GuardTravel > 0.f || bHolding; }
	/** Elle s'arrête et vise dans Aim (au moment où Advance rend bStopped). */
	void AimBack(const FVector& Aim);

	/** Durée de vie après un renvoi (s, projectile.gd). */
	static constexpr float ReflectedLifetime = 3.f;
	/** Recul de l'orbe sur le héros (m/s) et sur un ennemi une fois renvoyé (projectile.gd). */
	static constexpr float HeroKnockback = 5.f;
	static constexpr float EnemyKnockback = 6.f;

	/** Avance d'un pas ; renvoie le déplacement (cm). Faux dans bAlive quand la durée de vie est écoulée. */
	FVector Advance(float Dt, bool& bAlive);
	/** Ce pas : l'orbe de garde vient de s'arrêter, ou de repartir. */
	bool bStopped = false;
	bool bReleased = false;

	/** Renvoi (une seule fois) vers NewDirection, mise à plat ; faux si déjà renvoyé. */
	bool Reflect(const FVector& NewDirection);
};
