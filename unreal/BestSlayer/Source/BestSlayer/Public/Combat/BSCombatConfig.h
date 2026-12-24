#pragma once

#include "CoreMinimal.h"
#include "Combat/BSFeedbackModels.h"
#include "Hero/Common/BSHeroReflex.h"

/**
 * Réglages du combat du héros, tous lus dans les JSON du jeu Godot (une seule source d'équilibrage) :
 * `heroes/<id>.json` (attack, dash_attack, plunge, combos.pause_finisher, stats), `hero_controller.json`
 * (dash, movement, jump, input, aim.assist), `feedback.json` (hitstop_ms, shake, shake.kick, budgets) et
 * `stats.json` (crit_chance, crit_damage, attack_speed_mult). Unités des JSON : m, m/s, ticks de 60 Hz, ms.
 * Structure C++ simple (sans réflexion) : la logique de combat se teste sans moteur. Lecture : FBSCombatDataLoader.
 */
struct BESTSLAYER_API FBSCombatConfig
{
	// --- heroes/<id>.json > attack ---
	TArray<float> ComboDamage;
	TArray<float> ComboKnockback;
	float Range = 0.f;
	float HalfAngleDeg = 0.f;
	TArray<int32> Phases;
	TArray<int32> FinisherPhases;
	int32 ComboWindowTicks = 0;
	/** Vitesse de marche pendant un coup (× vitesse de course). */
	float MoveFactor = 0.f;
	/** Rayon (m) touché dès le premier tick actif : cible collée au héros. */
	float CloseRange = 0.f;
	/** Élan donné au départ d'un coup / du finisher (m/s). */
	float StepForward = 0.f;
	float FinisherStepForward = 0.f;

	// --- heroes/<id>.json > dash_attack (percée) ---
	float DashAttackDamage = 0.f;
	float DashAttackKnockback = 0.f;
	int32 DashAttackStrikeTicks = 0;
	float DashAttackStrikeSpeed = 0.f;
	float DashAttackHitRadius = 0.f;
	int32 DashAttackRecoverTicks = 0;
	/** Ticks après la fin du dash pendant lesquels un clic lance encore la percée. */
	int32 DashAttackWindowTicks = 0;

	// --- heroes/<id>.json > plunge (estoc plongeant) ---
	float PlungeDamage = 0.f;
	float PlungeKnockback = 0.f;
	float PlungeRadius = 0.f;
	float PlungeFallSpeed = 0.f;
	int32 PlungeRecoverTicks = 0;
	int32 PlungeWindupTicks = 0;
	float PlungeWindupRise = 0.f;
	float PlungeStabOffset = 0.f;
	float PlungeStabRadius = 0.f;
	float PlungeStabDamage = 0.f;

	// --- heroes/<id>.json > combos > pause_finisher (Moulinet) ---
	int32 PauseMinTicks = 0;
	int32 PauseMaxTicks = 0;
	float PauseDamageMult = 1.f;
	float PauseKnockback = 0.f;
	float PauseRadiusMult = 1.f;

	// --- heroes/<id>.json > combos > charge (Estoc chargé) ; ChargeHoldTicks = 0 : ce héros ne charge pas ---
	/** Ticks de clic maintenu avant que la charge commence. */
	int32 ChargeHoldTicks = 0;
	/** Ticks de charge pour pouvoir relâcher, puis pour la pleine puissance. */
	int32 ChargeMinTicks = 0;
	int32 ChargeFullTicks = 0;
	/** Vitesse de marche pendant la charge (× vitesse de course). */
	float ChargeMoveFactor = 1.f;
	/** Valeurs [charge minimale, pleine charge]. */
	float ChargeDamageMin = 0.f;
	float ChargeDamageMax = 0.f;
	float ChargeKnockbackMin = 0.f;
	float ChargeKnockbackMax = 0.f;
	float ChargeStrikeTicksMin = 0.f;
	float ChargeStrikeTicksMax = 0.f;
	float ChargeStrikeSpeed = 0.f;
	float ChargeHitRadius = 0.f;
	int32 ChargeRecoverTicks = 0;

	// --- heroes/<id>.json > combos > jump_cancel (Lame montante) ; dégâts à 0 : pas de coup de saut ---
	float RisingDamage = 0.f;
	float RisingKnockback = 0.f;
	float RisingHalfAngleDeg = 0.f;
	/** Hauteur du saut de la Lame montante (× vitesse de saut). */
	float RisingJumpMult = 1.f;
	/** Dégâts après un finisher qui a touché (× RisingDamage) ; 0 = pas d'enchaînement depuis le finisher. */
	float RisingFinisherMult = 0.f;
	/** Le coup ne part que dans la fenêtre d'enchaînement, jamais pendant un coup. */
	bool bRisingWindowOnly = false;

	// --- heroes/<id>.json > combos > armed_thrust (Estoc chargé relâché dans la fenêtre de rappel) ---
	float ArmedThrustBonusMult = 0.f;
	int32 ArmedThrustInvulnerableTicks = 0;

	// --- heroes/<id>.json > stats ---
	float MoveSpeed = 0.f;
	/** Vitesse sans aucun bonus : la sortie de percée ne glisse pas plus loin avec des bottes (`hero_rush.gd`). 0 : MoveSpeed. */
	float BaseMoveSpeed = 0.f;
	float DashCooldown = 0.f;

	// --- hero_controller.json ---
	float DashSpeed = 0.f;
	int32 DashDurationTicks = 0;
	float DashCooldownMultFloor = 0.f;
	float DashCooldownMinExtraSeconds = 0.f;
	int32 AirDashes = 0;
	float Acceleration = 0.f;
	float AirControl = 0.f;
	/** Rotation du corps vers la direction voulue (lissage par seconde, présentation). */
	float TurnSpeed = 0.f;
	float JumpVelocity = 0.f;
	float GravityMultiplier = 1.f;
	float InputBufferSeconds = 0.f;
	float MeleeSnapDeg = 0.f;
	float MeleeSnapRangeM = 0.f;

	// --- stats.json (valeurs de base, sans objet) ---
	float AttackSpeed = 1.f;
	float CritChance = 0.f;
	float CritDamage = 2.f;

	// --- feedback.json ---
	int32 HitstopHitMs = 0;
	int32 HitstopHeavyMs = 0;
	int32 HitstopCritMs = 0;
	int32 HitstopFinisherMs = 0;
	/** Trempe (finisher à chaleur pleine) ; sans réglage, celui du finisher. */
	int32 HitstopTemperMs = 0;
	float ShakeTemper = 0.f;
	/** Critique d'un coup lourd (percée, Estoc) ; sans réglage, celui des critiques. */
	int32 HitstopHeavyCritMs = 0;
	FBSImpactTuning Impact;
	int32 HitstopBudgetMsPerS = 0;
	float ShakeHit = 0.f;
	float ShakeCrit = 0.f;
	float ShakeFinisher = 0.f;
	float ShakeMaxOffset = 0.f;
	float ShakeMaxRollDeg = 0.f;
	float ShakeDecayPerS = 0.f;
	float KickLightM = 0.f;
	float KickCritM = 0.f;
	float KickFinisherM = 0.f;
	float KickInS = 0.f;
	float KickOutS = 0.f;
	float HitstopReturnS = 0.f;
	float HitstopReturnMaxM = 0.f;
	float FreezeShakeM = 0.f;
	float FreezeShakeHz = 0.f;
	float DashFovKickDeg = 0.f;
	/** Vitesse du lissage du champ de vision du dash (1/s, hero_controller.json > dash.fov_lerp_k). */
	float DashFovLerpK = 12.f;
	/** Coups reçus par le héros (feedback.json > hitstop_ms.hurt, shake.hurt). */
	int32 HitstopHurtMs = 0;
	float ShakeHurt = 0.f;

	// --- Héros blessé (heroes/<id>.json > stats ; hero_controller.json > super_armor, aim) ---
	float MaxHealth = 0.f;
	float Armor = 0.f;
	/** Super-armure du combo : en pleine attaque, seuls ces ennemis et les boss interrompent le héros. */
	bool bSuperArmor = false;
	TArray<FString> SuperArmorInterrupters;
	bool bBossesInterrupt = true;
	/** Hauteur (m) du pivot de l'inclinaison des coups vers le viseur (aim.origin_height). */
	float AimOriginHeight = 1.2f;
	/** Ticks d'invulnérabilité et d'étourdissement après un coup reçu : `player.gd` (@export, hors JSON côté Godot). */
	int32 HurtIframesTicks = 36;
	int32 HurtStaggerTicks = 15;

	// --- hero_controller.json > read_dodge (esquive lue) ---
	bool bReadDodge = false;
	/** Le dash redevient prêt ce délai (s) après la fin du dash qui a lu le coup (plancher : cooldown_min_extra_seconds). */
	float ReadRefillAfterDashS = 0.f;
	/** Durée (s) du coup renforcé après une esquive lue, et bonus de dégâts (+50 % = 0,5). */
	float ReadEmpoweredS = 0.f;
	float ReadDamageBonus = 0.f;

	// --- stats.json (bases, sans objet) ---
	/** Multiplicateur de dégâts du héros (stats.damage_mult.base), passé à la cible dans le paquet. */
	float DamageMult = 1.f;
	/** Portée de l'épée (stats.sword_reach_mult.base), × attack.range. */
	float SwordReachMult = 1.f;
	/** Résistance au recul du héros (stats.knockback_resist.base, plafonnée à 0,8). */
	float KnockbackResist = 0.f;

	/** Nombre de coups du combo (3 pour le Fantassin). */
	int32 ComboSize() const { return ComboDamage.Num(); }

	/** Mémoire d'appui, Frappe au rebond, pas imposé (`Data/reglages/`), communs aux quatre héros. */
	FBSHeroReflexConfig Reflex;

	/** Mémoire d'entrée (F7) en ticks de 60 Hz. */
	int32 InputBufferTicks() const { return FMath::RoundToInt(InputBufferSeconds * 60.f); }
};
