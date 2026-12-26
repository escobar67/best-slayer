#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroBody.h"

class FBSFlatJson;

/**
 * Réglages de Demain-9, tous lus dans les JSON du jeu Godot (une seule source d'équilibrage) :
 * `heroes/demain_9.json` (stats, dash, attack, dash_attack, skill, ultimate, passive, combos), `hero_controller.json`
 * (dash commun, movement, jump, input, aim, read_dodge, super_armor), `feedback.json` (hitstop_ms, shake, shake.kick)
 * et `loot_items.json > special_params` (légendaires de Demain-9 : echo_marks, zero_point, unique_anchor_burst).
 * Les stats (crit_chance, skill_damage_mult, anchor_time_mult…) passent par FBSHeroStats (`stats.json`).
 * Unités des JSON : m, m/s, s, ticks de 60 Hz, ms. Lecture : FBSDemain9Config::Load (logique pure, testée dans le cloud).
 */
struct BESTSLAYER_API FBSDemain9Config
{
	/** Corps commun (PV, dash propre, déplacement, coups reçus). */
	FBSHeroBodyConfig Body;

	// --- attack (« Contretemps ») ---
	TArray<float> ComboDamage;
	TArray<float> ComboKnockback;
	float Range = 0.f;
	/** `attack.half_angle_deg` : lu, mais Godot ne s'en sert pour Demain-9 que pour le renvoi des orbes (+15°). */
	float HalfAngleDeg = 0.f;
	TArray<int32> Phases;
	TArray<int32> FinisherPhases;
	int32 ComboWindowTicks = 0;
	float AttackMoveFactor = 1.f;

	// --- dash_attack (« percée ») : la fiche est fusionnée sur les valeurs par défaut de player.gd ---
	float DashAttackDamage = 0.f;
	float DashAttackKnockback = 0.f;
	int32 DashAttackStrikeTicks = 0;
	float DashAttackStrikeSpeed = 0.f;
	float DashAttackHitRadius = 0.f;
	int32 DashAttackRecoverTicks = 0;
	/** Récupération d'une percée qui n'a rien touché (Demain-9 seulement, `hero_rush.gd`). */
	int32 DashAttackMissRecoverTicks = 0;
	/** Absent de la fiche : défaut de `player.gd > _dash_attack_cfg` (6). */
	int32 DashAttackWindowTicks = 6;

	// --- skill (« Aller-retour ») ---
	float SkillDamage = 0.f;
	float SkillRange = 0.f;
	float SkillCooldown = 0.f;
	float ReturnTime = 0.f;
	float MarkTime = 0.f;
	float MarkBonus = 0.f;
	/** La marque récoltée éclate : part du coup rendue aux autres ennemis, et rayon (`skill.mark_burst_*`) ; 0 : non, comme Godot. */
	float MarkBurstRatio = 0.f;
	/** L'écho qu'on n'a pas rappelé rentre seul et coupe quand même (`skill.echo_returns`, part des dégâts) ; 0 : l'ancre s'efface, comme Godot. */
	float EchoReturns = 0.f;
	/** Le rappel laisse au départ un écho qui frappe autour de lui (`skill.departure_echo`) ; 0 : non, comme Godot. */
	float DepartureEcho = 0.f;
	/** Écho mûr : rappeler une fois cette part de l'ancre écoulée (`skill.sweet_from`, 0 : jamais), avant qu'elle rentre
	 *  seule, multiplie l'écho du départ (`skill.sweet_mult`). Oubliée : l'écho simple. */
	float SweetFrom = 0.f;
	float SweetMult = 1.f;
	/** Rappelée avant l'heure : l'écho n'a pas eu le temps de se former (`skill.early_mult`). */
	float EarlyMult = 1.f;
	/** L'écho d'une ancre oubliée jusqu'au bout : entre le rappel pressé et le rappel mûr. */
	float LostMult = 1.f;
	float DepartureRadius = 2.8f;
	float MarkBurstRadius = 0.f;
	/** Plancher (s) des réductions de recharge (`cooldown_cut_floor`). */
	float CooldownCutFloor = 0.f;
	float OutboundDamageRatio = 0.f;

	// --- ultimate (« Trois secondes d'avance ») ---
	float UltDamage = 0.f;
	float UltDistance = 0.f;
	float UltWindup = 0.f;
	float UltInvulnerability = 0.f;
	int32 UltStrikes = 0;
	int32 UltMaxTargets = 0;
	float UltStrikeSpacing = 0.f;
	float UltEchoDelay = 0.f;
	float UltStepInterval = 0.f;
	float UltEchoInterval = 0.f;
	float UltRadius = 0.f;
	float UltChargeMax = 100.f;
	float UltGainHit = 0.f;
	float UltGainKill = 0.f;
	float UltGainInterrupt = 0.f;
	float UltGainPer5DamageTaken = 0.f;
	TArray<FString> UltTags;

	// --- vfx.aaa.ult_camera (`cast_camera.gd`) : plan d'ultime, degrés de champ de vision et mètres de recul ---
	bool bHasUltCamera = false;
	float UltCamZoomFovDeg = 0.f;
	float UltCamZoomDistanceM = 0.f;
	float UltCamSnapFovDeg = 0.f;
	float UltCamSnapDistanceM = 0.f;
	float UltCamSnapS = 0.f;
	float UltCamSettleS = 0.f;
	float UltCamMaxHoldS = 0.f;

	// --- passive (« Temps volé ») ---
	float Omnivamp = 0.f;
	float AreaOmnivamp = 0.f;
	float OmnivampRange = 0.f;
	float HealCapacity = 0.f;
	float HealRegen = 0.f;
	float ReserveBonusPerLevel = 0.f;
	float ReturnReserveIcd = 0.f;

	// --- combos > dive (« Piqué ») ---
	float DiveSpeedH = 0.f;
	float DiveSpeedV = 0.f;
	float DiveHitRadius = 0.f;
	float DiveDamage = 0.f;
	float DiveDamagePerBounce = 0.f;
	float DiveKnockback = 0.f;
	int32 DiveMaxTicks = 0;
	float DiveBounceUp = 0.f;
	float DiveBounceBack = 0.f;
	int32 DiveMaxBounces = 0;
	int32 DiveMissRecoverTicks = 0;

	// --- combos > charge (« Élan ») : [min, max] interpolés par la part de charge ---
	bool bHasCharge = false;
	int32 ChargeHoldTicks = 0;
	int32 ChargeMinTicks = 0;
	int32 ChargeFullTicks = 0;
	float ChargeMoveFactor = 1.f;
	float ChargeDamageMin = 0.f;
	float ChargeDamageMax = 0.f;
	float ChargeKnockbackMin = 0.f;
	float ChargeKnockbackMax = 0.f;
	float ChargeStrikeTicksMin = 0.f;
	float ChargeStrikeTicksMax = 0.f;
	float ChargeStrikeSpeed = 0.f;
	float ChargeHitRadius = 0.f;
	int32 ChargeRecoverTicks = 0;
	/** Écho de l'Élan chargé à fond (présent dans la fiche = actif). */
	bool bChargeEcho = false;
	int32 ChargeEchoDelayTicks = 0;
	float ChargeEchoDamageRatio = 0.f;
	FString ChargeFullSound;

	// --- combos > pause_finisher (« Talon à retardement ») ---
	bool bHasPause = false;
	int32 PauseMinTicks = 0;
	int32 PauseMaxTicks = 0;
	int32 HeelEchoDelayTicks = 0;
	float HeelEchoDamageRatio = 0.f;

	// --- Combos de l'audit des héros du 2026-12-05 (bloc présent = actif) ---
	bool bParadox = false;
	float ParadoxDamageRatio = 1.f;
	bool bAnchoredDive = false;
	int32 AnchoredDiveBounce = 3;
	float AnchoredDiveRefundS = 0.5f;
	bool bReverseElan = false;
	bool bCounterTime = false;
	bool bHeelRefund = false;
	float HeelRefundDash = 0.5f;
	float HeelRefundCooldownS = 2.f;

	// --- loot_items.json > special_params (légendaires de Demain-9) ---
	float EchoMarksDamageBonus = 0.f;
	float EchoMarksMarkTime = 0.f;
	float ZeroPointRadius = 0.f;
	float ZeroPointPoolRatio = 0.f;
	float AnchorBurstDamage = 0.f;
	float AnchorBurstRadius = 0.f;

	// --- hero_controller.json ---
	float MeleeSnapDeg = 0.f;
	float MeleeSnapRangeM = 0.f;
	float AimOriginHeight = 1.2f;
	bool bSuperArmor = false;
	TArray<FString> SuperArmorInterrupters;
	bool bBossesInterrupt = true;

	// --- feedback.json ---
	int32 HitstopHitMs = 0;
	int32 HitstopHeavyMs = 0;
	int32 HitstopCritMs = 0;
	int32 HitstopHeavyCritMs = 0;
	int32 HitstopFinisherMs = 0;
	/** Trempe (finisher à chaleur pleine) ; sans réglage, celui du finisher. */
	int32 HitstopTemperMs = 0;
	float ShakeTemper = 0.f;
	int32 HitstopUltimateMs = 0;
	float ShakeHit = 0.f;
	float ShakeCrit = 0.f;
	float ShakeFinisher = 0.f;
	float ShakeProjectile = 0.f;
	float ShakeUltimate = 0.f;
	float KickLightM = 0.f;
	float KickCritM = 0.f;
	float KickFinisherM = 0.f;

	/** Base de la chance de critique du héros (`stats.crit_chance`), posée sur la stat du même nom. */
	float CritChanceBase = 0.f;

	int32 ComboSize() const { return ComboDamage.Num(); }

	/**
	 * Lit tout depuis les JSON aplatis (FBSFlatJson). Une clé obligatoire absente ajoute « fichier > clé » à OutErrors.
	 * Loot peut être vide (pas d'objets légendaires) : les paramètres gardent alors 0.
	 */
	static bool Load(const FBSFlatJson& Hero, const FBSFlatJson& Controller, const FBSFlatJson& Feedback,
		const FBSFlatJson& Loot, FBSDemain9Config& Out, TArray<FString>& OutErrors);
};
