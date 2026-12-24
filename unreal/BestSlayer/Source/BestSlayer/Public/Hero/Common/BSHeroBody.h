#pragma once

#include "CoreMinimal.h"
#include "Combat/BSCombatConfig.h"
#include "Combat/BSDashModel.h"
#include "Combat/BSHeroCombat.h"
#include "Hero/Common/BSHeroDuelState.h"
#include "Hero/Common/BSHeroHurtHooks.h"

class FBSFlatJson;

/**
 * Corps commun des héros du roster (Sévère, Demain-9, Brèche) : PV, coups reçus, esquive lue, étourdissement, recul,
 * dash propre au héros, mémoires d'entrée (F7), déplacement et recharge de la compétence. Logique pure, 60 Hz.
 *
 * Portage des parties communes de `player.gd`, `hero_tick.gd`, `hero_hurt.gd` et `hero_rush.gd`. Le kit du héros
 * (FBSSevereKit…) garde ses propres états (attaque, compétence, ultime) et décrit au corps, coup par coup, ce qui le
 * protège (FBSHeroHitContext). Le combat du Fantassin (FBSHeroCombat) n'est pas modifié : BestSlayer.HeroCommon.Body.
 * MatchesFantassin prouve que ReceiveHit rend les mêmes résultats pour les mêmes entrées.
 */
struct BESTSLAYER_API FBSHeroBodyConfig
{
	// --- heroes/<id>.json > stats ---
	float MaxHealth = 100.f;
	float Armor = 0.f;
	float MoveSpeed = 7.f;
	float DashCooldown = 0.7f;

	// --- hero_controller.json, sauf `dash` propre au héros (heroes/<id>.json > dash : speed, ticks) ---
	float DashSpeed = 24.f;
	int32 DashDurationTicks = 9;
	float DashCooldownMultFloor = 0.3f;
	float DashCooldownMinExtraSeconds = 0.25f;
	int32 AirDashes = 1;
	float Acceleration = 60.f;
	float AirControl = 0.4f;
	float JumpVelocity = 8.f;
	float GravityMultiplier = 1.f;
	float InputBufferSeconds = 0.12f;

	// --- Coups reçus (feedback.json, hero_controller.json > read_dodge, stats.json, player.gd) ---
	int32 HurtIframesTicks = 36;
	int32 HurtStaggerTicks = 15;
	float ShakeHurt = 0.f;
	int32 HitstopHurtMs = 0;
	float KnockbackResist = 0.f;
	bool bReadDodge = false;
	float ReadRefillAfterDashS = 0.f;
	float ReadEmpoweredS = 0.f;
	float ReadDamageBonus = 0.f;

	/** Mémoire d'appui, Frappe au rebond, pas imposé (`Data/reglages/`). */
	FBSHeroReflexConfig Reflex;

	/** Mêmes réglages que ceux du Fantassin (FBSCombatConfig), pour la non-régression et un héros sans bloc propre. */
	static FBSHeroBodyConfig FromCombatConfig(const FBSCombatConfig& C);
	/** Dash propre au héros (`heroes/<id>.json > dash` : speed, ticks) ; garde la valeur commune si la clé manque. */
	void ApplyHeroDash(const FBSFlatJson& HeroJson);
	void ReadReflex(const FBSFlatJson& HeroJson, const FBSFlatJson& ControllerJson);

	int32 InputBufferTicks() const { return FMath::RoundToInt(InputBufferSeconds * 60.f); }
};

/** Coup d'un ennemi sur le héros, avec sa source (pour Brèche : ennemi connu ou orbe). */
struct BESTSLAYER_API FBSHeroIncomingHit : public FBSIncomingHit
{
	/** Ennemi qui frappe (0 = inconnu : piège, zone, brûlure). */
	uint64 SourceId = 0;
	/** Le coup vient d'un projectile (orbe du Tireur…), pas d'un corps à corps. */
	bool bFromProjectile = false;
};

/** Ce que le kit dit au corps au moment d'un coup reçu. */
struct BESTSLAYER_API FBSHeroHitContext
{
	/** Une attaque du combo est en cours (super-armure si le coup ne l'interrompt pas). */
	bool bAttacking = false;
	/** Invulnérabilité propre au kit (percée, préparation de l'ultime, lancer en l'air…). */
	bool bKitInvulnerable = false;
	/** Le kit esquive en plus du dash (percée qui prolonge un dash) : l'esquive lue reste possible. */
	bool bKitDodging = false;
	/** Multiplicateur des dégâts subis (posture, bouclier…), appliqué avant l'armure. 1 = aucun effet. */
	float IncomingMult = 1.f;
	/** Coup encaissé sans réaction : PV seulement, ni recul, ni interruption, ni gel, ni invulnérabilité courte (garde de Brèche). */
	bool bAbsorbNoReaction = false;
};

/** Résultat d'un coup reçu : celui du Fantassin, plus la valeur de base et la source. */
struct BESTSLAYER_API FBSHeroHurtResult : public FBSHurtResult
{
	/** Dégâts du coup après IncomingMult et avant l'armure (Brèche convertit cette valeur). */
	float BaseBeforeArmor = 0.f;
	uint64 SourceId = 0;
	bool bFromProjectile = false;
	/** Encaissé sans réaction (bAbsorbNoReaction). */
	bool bAbsorbed = false;
	/** Le coup a porté (ni esquivé, ni annulé par l'armure), même si un bouclier a tout absorbé (Taken = 0). */
	bool bLanded = false;
	/** Un modificateur a annulé la mort (PreventHeroDeath) : le coup s'arrête là, sans réaction. */
	bool bDeathPrevented = false;
	/** Dégâts entiers après l'armure, avant les modificateurs (`final` de Combat.apply) : ce que voit l'ennemi. */
	int32 AfterArmor = 0;
	/** Dégâts après armure et modificateurs, avant d'être bornés par les PV ; sans modificateur, égal à Taken (qui est son
	 *  arrondi au supérieur). C'est la valeur qui charge la jauge d'ultime. */
	float Damage = 0.f;
};

/** Mémoire d'une touche (F7) : un appui reste valable N ticks. */
struct BESTSLAYER_API FBSInputBuffer
{
	int32 TicksLeft = 0;
	void Press(int32 Ticks) { TicksLeft = FMath::Max(TicksLeft, Ticks); }
	/** Vrai et vidé si un appui est en attente. */
	bool Consume() { const bool bHad = TicksLeft > 0; TicksLeft = 0; return bHad; }
	bool IsPending() const { return TicksLeft > 0; }
	void Tick() { TicksLeft = FMath::Max(TicksLeft - 1, 0); }
};

class BESTSLAYER_API FBSHeroBody
{
public:
	static constexpr float TickSeconds = 1.f / 60.f;

	void Configure(const FBSHeroBodyConfig& InConfig);
	const FBSHeroBodyConfig& GetConfig() const { return Config; }
	/** Réapparition : PV pleins, timers à zéro. */
	void Reset();
	/** Réapparition (`hero_life.gd > respawn`) : Reset, part de PV (≥ 1 = pleins, sinon 0,01 au moins), invulnérabilité. */
	void Revive(float InvulnerabilitySeconds, float HealthRatio = 1.f);

	/**
	 * Début du tick (`hero_tick.gd`) : recul en attente, contact au sol, compteurs (recharge du dash, invulnérabilité,
	 * étourdissement, esquive lue, mémoires, compétence). Renvoie la vitesse de départ ; bOutOverrideZ si Z est imposée.
	 */
	FVector BeginTick(const FVector& Velocity, bool bGrounded, bool& bOutOverrideZ);

	// --- Mémoires d'entrée (F7) ---
	FBSInputBuffer AttackBuffer;
	FBSInputBuffer DashBuffer;
	FBSInputBuffer JumpBuffer;
	FBSInputBuffer SkillBuffer;
	/** Note les appuis du tick dans les mémoires. */
	void PressInputs(bool bAttack, bool bDash, bool bJump, bool bSkill);
	/** Dash et saut du tick : l'appui, ou celui que la mémoire unique garde. À rendre en fin de tick à SettleMoves. */
	void OfferMoves(bool bDashPressed, bool bJumpPressed);
	void SettleMoves(bool bDashPressed, bool bJumpPressed);

	/** Réflexes partagés avec le Fantassin ; le kit y pose ses appuis, ses impacts et son pas. */
	FBSHeroReflex Reflex;
	/** Une esquive lue a eu lieu pendant ce dash ou la ruée qui le prolonge. */
	bool ReadThisDash() const { return bReadThisDash; }

	// --- Dash propre au héros ---
	/** Démarre le dash vers Dir (à plat) si la recharge, le sol et l'étourdissement le permettent. */
	bool TryDash(const FVector& Dir, bool bGrounded, float CooldownMult = 1.f);
	/** Tick du dash : vrai s'il vient de finir. bOnWall l'arrête net (mur devant, `hero_rush.gd`). */
	bool TickDash(bool bOnWall);
	bool IsDashing() const { return Dash.IsDashing(); }
	FVector DashVelocity() const { return Dash.DashVelocity(); }
	FBSDashModel& GetDash() { return Dash; }
	const FBSDashModel& GetDash() const { return Dash; }

	// --- Déplacement ---
	/**
	 * Vitesse horizontale vers MoveDir × MoveSpeed × SpeedFactor (accélération, contrôle en l'air), freinée à 30 m/s²
	 * pendant l'étourdissement et 20 m/s² à la mort, comme le Fantassin. Z est gardée.
	 */
	FVector Steer(const FVector& Velocity, const FVector& MoveDir, float SpeedFactor, bool bGrounded) const;

	// --- Compétence ---
	void StartSkillCooldown(float Seconds);
	/** Partie reprise : reste Left sur une recharge de Total, pour que le cadran reprenne où il en était. */
	void RestoreSkillCooldown(float Left, float Total);
	/** `HeroKit.cooldown_after_cut` : reste = max(reste − Cut, min(reste, Floor)) (secondes). */
	void CutSkillCooldown(float CutSeconds, float FloorSeconds = 0.f);
	int32 SkillTicks() const { return SkillTicksLeft; }
	bool SkillReady() const { return SkillTicksLeft <= 0; }
	float SkillCooldownLeft() const { return SkillTicksLeft * TickSeconds; }
	float SkillCooldownRatio() const { return SkillTicksTotal > 0 ? static_cast<float>(SkillTicksLeft) / SkillTicksTotal : 0.f; }
	/** `HeroKit.cooldown_after_cut` en secondes (pur) : coupe ≤ 0 sans effet, plancher borné à 0. */
	static float CooldownAfterCut(float Left, float Cut, float Floor);
	/** `player.gd > _cooldown_ticks` : secondes → ticks, arrondi au supérieur avec une marge (0,7 s = 42 ticks). */
	static int32 SecondsToCooldownTicks(float Seconds)
	{
		return FMath::Max(0, FMath::CeilToInt(Seconds * 60.f - 1e-4f));
	}

	// --- Coups reçus ---
	/** `hero_hurt.gd > on_damage` : mêmes règles et mêmes nombres que FBSHeroCombat::ReceiveHit. */
	FBSHeroHurtResult ReceiveHit(const FBSHeroIncomingHit& Hit, const FBSHeroHitContext& Ctx);
	/**
	 * Branche un modificateur de coup reçu (objet, carte, augment : IBSHeroHurtHook). Sans modificateur, ReceiveHit ne
	 * change en rien. Il reste branché après une réapparition ; à retirer avant sa destruction.
	 */
	void AddHurtHook(IBSHeroHurtHook* Hook, int32 Order = 0) { HurtHooks.Add(Hook, Order); }
	void RemoveHurtHook(IBSHeroHurtHook* Hook) { HurtHooks.Remove(Hook); }
	/**
	 * À appeler depuis PreventHeroDeath : HealthLeft PV (1 au moins, sans dépasser le maximum) et une invulnérabilité de
	 * InvulnerabilitySeconds, qui ne raccourcit jamais celle en cours.
	 */
	void SurviveLethalHit(float HealthLeft, float InvulnerabilitySeconds);
	/** Invulnérable par le corps seul : dash, juste après un coup reçu, mort. */
	bool IsInvulnerable() const { return Dash.IsDashing() || HurtTicks > 0 || bDead; }
	bool IsDead() const { return bDead; }
	bool IsStaggered() const { return StaggerTicks > 0; }
	int32 HurtIframesLeft() const { return HurtTicks; }
	/** Invulnérabilité d'au moins Ticks (fin d'un ultime) ; ne raccourcit jamais celle en cours. */
	void GrantIframes(int32 Ticks) { HurtTicks = FMath::Max(HurtTicks, Ticks); }
	/** Ce que les règles d'un duel ont besoin de savoir ; le kit complète avec ses propres états. */
	void DescribeDuel(FBSHeroDuelState& Out) const;
	/** Retire la protection en cours (réapparition rompue par une attaque, PvP). */
	void ClearIframes() { HurtTicks = 0; }
	/** Part des soins reçus (blessure entre héros, PvP) ; 1 = tout. */
	void SetHealMult(float Value) { HealMult = FMath::Max(Value, 0.f); }
	float GetHealth() const { return Health; }
	float GetMaxHealth() const { return Config.MaxHealth; }
	/** Soin borné au maximum ; renvoie le soin réel. */
	float Heal(float Amount);
	/** Partie reprise : PV exacts d'avant (1 au moins, sans dépasser le maximum) ; sans effet sur un mort. */
	void RestoreHealth(float Value) { if (!bDead) { Health = FMath::Clamp(Value, 1.f, FMath::Max(Config.MaxHealth, 1.f)); } }
	/** Armure du moment (garde de Brèche, objets « armor ») : lue par le prochain ReceiveHit, sans remise à zéro. */
	void SetArmor(float Value) { Config.Armor = FMath::Max(Value, 0.f); }
	float GetArmor() const { return Config.Armor; }
	/** PV max du moment (objets) ; bKeepRatio garde la part de PV, sinon les PV sont seulement bornés au maximum. */
	void SetMaxHealth(float Value, bool bKeepRatio);
	/** Résistance au recul du moment (objets), bornée au moment du coup. */
	void SetKnockbackResist(float Value) { Config.KnockbackResist = Value; }
	/** Vitesse de course du moment (move_speed × move_speed_mult). */
	void SetMoveSpeed(float Value) { Config.MoveSpeed = FMath::Max(Value, 0.f); }

	// --- Esquive lue ---
	bool IsEmpowered() const { return ReadTicks > 0; }
	float EmpoweredDamageFactor() const { return IsEmpowered() ? 1.f + Config.ReadDamageBonus : 1.f; }
	void SpendEmpowered() { if (ReadTicks > 0) { bReadSpent = true; } }
	bool IsEmpoweredUnspent() const { return ReadTicks > 0 && !bReadSpent; }

	// --- Sol ---
	int32 TicksSinceFloor() const { return SinceFloor; }
	bool JumpedSinceFloor() const { return bJumpedSinceFloor; }
	void MarkJumped() { bJumpedSinceFloor = true; }

private:
	/** Coup porté avec au moins un modificateur branché ; faux si le coup s'arrête là (mort annulée ou déjà rendue). */
	bool ApplyHookedDamage(const FBSHeroIncomingHit& Hit, int32 AfterArmor, FBSHeroHurtResult& R);

	FBSHeroBodyConfig Config;
	FBSDashModel Dash;
	FBSHeroHurtHooks HurtHooks;
	float Health = 0.f;
	float HealMult = 1.f;
	bool bDead = false;
	int32 HurtTicks = 0;
	int32 StaggerTicks = 0;
	bool bKnockPending = false;
	bool bKnockHasDir = false;
	FVector KnockVelocity = FVector(0, 0, 0);
	bool bReadThisDash = false;
	int32 ReadTicks = 0;
	bool bReadSpent = false;
	bool bOfferedDash = false;
	bool bOfferedJump = false;
	int32 SkillTicksLeft = 0;
	int32 SkillTicksTotal = 0;
	int32 SinceFloor = 0;
	bool bJumpedSinceFloor = false;
};
