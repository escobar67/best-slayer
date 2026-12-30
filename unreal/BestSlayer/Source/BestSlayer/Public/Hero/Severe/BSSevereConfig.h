#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroBody.h"

class FBSFlatJson;

/**
 * Réglages de Sévère, lus dans les VRAIES données du jeu (jamais codés en dur) :
 *  - `heroes/severe.json` : attack, skill, ultimate, passive.braise, levitation (+ air_cast), combos, orbit, dash,
 *    dash_attack, sfx ;
 *  - `hero_controller.json` : dash, movement, jump, input, aim, read_dodge ;
 *  - `feedback.json` : hitstop_ms.hurt, shake.hurt (coup reçu) ;
 *  - `stats.json` : knockback_resist ;
 *  - `loot_items.json > special_params.crown_pyres` (bûchers de la Couronne).
 *
 * Les quelques nombres que Godot code en dur dans `severe_crescents.gd`, `roster_kit.gd`, `hero_*.gd` sont des
 * constantes nommées de FBSSevereConstants, chacune avec son fichier d'origine : elles sont listées comme écarts
 * « valeur hors données » dans la PR (à sortir dans severe.json côté Godot d'abord, pour ne pas diverger).
 */

/** Un motif d'orbite des croissants au repos (`orbit.patterns[i]`, repère Godot du modèle). */
struct BESTSLAYER_API FBSSevereOrbitPattern
{
	float RadiusX = 0.9f;
	float RadiusZ = 0.8f;
	float Height = 1.3f;
	float WaveAmp = 0.f;
	float WaveFreq = 1.f;
	float Lobes = 1.f;
	float TiltDeg = 0.f;
};

/** Orbite des croissants au repos (`orbit`). */
struct BESTSLAYER_API FBSSevereOrbit
{
	float Speed = 2.4f;
	float Gap = 0.55f;
	float PatternTime = 3.f;
	float BlendTime = 0.8f;
	float Spin = 0.f;
	/** Rendu : taille des deux premiers croissants et des suivants, roulis au repos (rad/s). */
	float SizeFirst = 1.65f;
	float SizeExtra = 1.25f;
	float RollSpeed = 1.5f;
	TArray<FBSSevereOrbitPattern> Patterns;
};

/** Sons de Sévère (`sfx` de sa fiche, repli sur le nom commun quand la clé manque, comme `_attack_sfx`). */
struct BESTSLAYER_API FBSSevereSounds
{
	FString Swing = TEXT("severe_swing");
	FString Finisher = TEXT("severe_couronne");
	FString Impact = TEXT("severe_coup");
	FString Thrust = TEXT("severe_coup");
	FString Plunge = TEXT("severe_onde");
	FString UltWindup = TEXT("ultimate");
	FString UltRelease = TEXT("severe_couronne");
	/** Son d'impact de la Comète (`_attack_sfx("impact", "hit")`). */
	FString DashImpact = TEXT("hit");
	/** Son d'impact d'un projectile (`_attack_sfx("impact")`, vide si absent). */
	FString BoltImpact;
	FString ChargeFull = TEXT("gem");
};

struct BESTSLAYER_API FBSSevereConfig
{
	// --- Corps (vie, armure, course, dash, saut, mémoire d'entrée, coups reçus) ---
	FBSHeroBodyConfig Body;
	/** Lissage de l'orientation du corps (`movement.turn_speed`). */
	float TurnSpeed = 14.f;
	/** Gravité du monde (m/s², `physics/3d/default_gravity` de Godot, non surchargée par le projet). */
	float Gravity = 9.8f;
	/** Viseur : hauteur de la poitrine et distance minimale du point de sol visé (`aim`). */
	float AimOriginHeight = 1.2f;
	float AimGroundMinM = 1.5f;

	// --- Attaque : croissants (`attack`) ---
	TArray<float> ComboDamage;
	TArray<float> ComboKnockback;
	float Range = 6.4f;
	TArray<int32> Phases;
	TArray<int32> FinisherPhases;
	int32 ComboWindowTicks = 24;
	float MoveFactor = 1.f;
	float HoldTime = 0.55f;
	float OutboundTime = 0.27f;
	float SplitTime = 0.24f;
	float SplitWidth = 3.4f;
	float ReturnTime = 0.25f;
	/**
	 * Vol des croissants pressé par la vitesse d'attaque : leurs temps sont divisés par elle, sans passer sous cette part.
	 * 0 : le vol garde ses temps, comme le jeu Godot (`attack.flight_haste_floor`).
	 */
	float FlightHasteFloor = 0.f;
	/** Les croissants visés vers le sol s'arrêtent à cette hauteur (`floor_clearance`, 0,35 par défaut). */
	float FloorClearance = 0.35f;
	float FinisherBonusPerExtra = 8.f;
	/** Rayon du retour qui rattrape les cibles manquées à l'aller (`attack.return_radius`, m). 0 : le retour ne coupe pas, comme Godot. */
	float ReturnRadius = 0.f;
	/** Bonus du finisher sur une cible prise au bout de la course (`attack.edge_bonus`), et la zone où elle s'y trouve (`attack.edge_zone`, m). */
	float EdgeBonus = 0.f;
	float EdgeFrom = 0.f;
	float EdgeTo = 0.f;
	float ShardDamage = 8.f;
	float ShardRange = 7.f;
	float ShardSpeed = 22.f;
	float ShardSpreadDeg = 50.f;
	float ShardStepDeg = 12.f;
	float ShardHitRadius = 0.45f;
	float ShardKnockback = 2.f;

	// --- Compétence : Sceau de braise (`skill`) ---
	float SkillDamage = 12.f;
	float SkillRange = 4.7f;
	float SkillCooldown = 3.6f;
	float SealRadius = 2.5f;
	int32 Pulses = 4;
	float PulseInterval = 0.35f;
	float DetonationDamage = 26.f;
	float DetonationPerPulse = 0.f;
	float DetonationRadiusBonus = 0.5f;
	float EmberDamage = 18.f;
	float EmberRange = 10.f;
	float EmberSpeed = 18.f;
	float EmberFlight = 15.f;
	float EmberHitRadius = 0.45f;
	float EmberKnockback = 0.f;
	/** Plancher des coupes de recharge (`skill.cooldown_cut_floor`, 0 pour Sévère). */
	float CooldownCutFloor = 0.f;

	// --- Ultime : Couronne ardente (`ultimate`) ---
	float UltDamage = 24.f;
	float UltDistance = 6.f;
	float UltKnockback = 5.f;
	float UltHalfAngleDeg = 33.f;
	float UltTravelTime = 0.34f;
	float UltWindup = 0.3f;
	float UltInvulnerability = 0.5f;
	float EchoWaveDelay = 0.5f;
	float EchoWaveReach = 1.f;
	float EchoBraises = 0.f;
	float UltChargeMax = 100.f;
	float UltGainHit = 0.f;
	float UltGainKill = 0.f;
	float UltGainBurst = 0.f;
	float UltGainInterrupt = 0.f;
	float UltGainPer5DamageTaken = 0.f;
	TArray<FString> UltTags;

	// --- Passif : Braise royale (`passive.braise`) ---
	bool bHasBraise = false;
	int32 BraiseMaxStacks = 3;
	float BraiseDuration = 4.f;
	float BraiseDamagePerStack = 10.f;
	TArray<FString> BraiseFromTags;

	// --- Lévitation et Frappe céleste (`levitation`, `levitation.air_cast`) ---
	float RiseVelocity = 5.4f;
	float LevitationGravityMultiplier = 1.f;
	float FallSpeedMax = 3.4f;
	/** Modèle flottant (`levitation.hover_height`, `bob_height`, m) : les croissants partent de lui. */
	float HoverHeight = 0.22f;
	float HoverBob = 0.035f;
	int32 AirCastHoverTicks = 26;
	int32 AirCastImpactTick = 13;
	float AirCastDamage = 28.f;
	float AirCastKnockback = 14.f;
	float AirCastRadius = 3.4f;
	float AirCastForwardOffset = 0.f;
	float AirCastDescentSpeed = 1.2f;
	float AirCastShake = 0.45f;
	float AirCastSealRefund = 1.f;

	// --- Combos (`combos`) : chaque bloc absent désactive le combo ---
	bool bHasCharge = false;
	int32 ChargeHoldTicks = 16;
	int32 ChargeMinTicks = 18;
	int32 ChargeFullTicks = 54;
	float ChargeMoveFactor = 0.4f;
	int32 ChargeBaseProjectiles = 2;
	int32 ChargeBonusPerProjectile = 1;
	/** 0 = sans plafond. */
	int32 ChargeMaxProjectiles = 0;
	/** Écart fixe entre deux éclats (`spread_step_deg`) ; sans lui, l'ouverture suit `spread_deg` [min, max]. */
	bool bChargeSpreadStep = false;
	float ChargeSpreadStepDeg = 0.f;
	float ChargeSpreadDeg[2] = {30.f, 70.f};
	float ChargeDamage[2] = {14.f, 28.f};
	float ChargeBlastDamage[2] = {12.f, 30.f};
	bool bChargeBlastOnContact = false;
	float ChargeBlastRadius = 1.5f;
	float ChargeRange = 9.f;
	float ChargeSpeed = 24.f;
	float ChargeHitRadius = 0.5f;
	float ChargeKnockback = 3.f;
	int32 ChargeRecoverTicks = 8;

	bool bHasJumpCancel = false;
	float JumpCancelRadius = 2.6f;
	float JumpCancelDamage = 10.f;
	float JumpCancelKnockback = 10.f;
	bool bJumpCancelWindowOnly = false;

	bool bHasSealCarry = false;
	float SealCarryDistance = 3.f;

	bool bHasBurningReturn = false;
	float BurningReturnDamage = 20.f;
	float BurningReturnHitRadius = 0.72f;

	bool bHasIgnitedShards = false;
	float IgnitedShardsRadius = 0.9f;
	float IgnitedShardsDamageMult = 1.5f;

	bool bHasSealedCrown = false;
	float SealedCrownDetonationMult = 1.5f;

	bool bHasCounterSpell = false;
	float CounterSpellRefundS = 0.5f;

	// --- Comète (attaque en dash, `dash_attack`) ---
	float DashAttackDamage = 20.f;
	float DashAttackKnockback = 10.f;
	float DashAttackStrikeSpeed = 26.f;
	int32 DashAttackStrikeTicks = 10;
	float DashAttackHitRadius = 1.3f;
	int32 DashAttackRecoverTicks = 8;
	/** Fenêtre après le dash (ticks) : `player.gd > _dash_attack_cfg.window_ticks` (6), absente de severe.json. */
	int32 DashAttackWindowTicks = 6;

	// --- Bûchers de la Couronne (`loot_items.json > special_params.crown_pyres`) ---
	int32 PyreMax = 3;
	float PyreRadius = 2.2f;
	float PyreDelay = 0.55f;
	float PyreDamageRatio = 0.75f;

	FBSSevereOrbit Orbit;
	FBSSevereSounds Sounds;

	/** Ouverture de l'Éventail (degrés, d'un bord à l'autre) : la même pour les coups et pour l'effet du départ. */
	float FanSpreadDeg(int32 Count, float Ratio) const;

	/** Phases [préparation, coup, récupération] du coup Step (le finisher a les siennes). */
	const TArray<int32>& PhasesFor(int32 Step) const { return Step == 2 ? FinisherPhases : Phases; }

	/**
	 * Lit les cinq fichiers (déjà aplatis). Renvoie faux et remplit Errors (« fichier > clé : nombre manquant ») si une
	 * valeur obligatoire manque ou si une liste est incohérente : un Sévère à moitié configuré ne doit pas jouer.
	 */
	static bool Load(const FBSFlatJson& Hero, const FBSFlatJson& Controller, const FBSFlatJson& Feedback,
		const FBSFlatJson& Stats, const FBSFlatJson& Loot, FBSSevereConfig& Out, TArray<FString>& Errors);
};

/**
 * Nombres codés en dur côté Godot (pas encore dans les données), recopiés à l'identique. Chacun cite son origine.
 */
namespace FBSSevereConstants
{
	/** `severe_crescents.gd > _advance` : rayon des balayages des croissants (ennemis et orbes). */
	constexpr float CrescentSweepRadius = 0.72f;
	/** Hauteur visée au-dessus des pieds d'un ennemi pour la ligne de vue (`enemy + UP × 0.65`, partout). */
	constexpr float TargetAimHeight = 0.65f;
	/** `severe_crescents.gd > cast` : départ des lancers au-dessus des pieds. */
	constexpr float CastOriginHeight = 1.05f;
	/** `severe_crescents.gd > cast` : écart latéral de base et par rang, portée perdue par rang. */
	constexpr float CastSpreadBase = 0.55f;
	constexpr float CastSpreadPerRank = 0.45f;
	constexpr float CastReachLossPerRank = 0.25f;
	/** Propre à Unreal : cône visé et vitesse d'allumage du signe de bonne distance. */
	constexpr float EdgeHalfAngleDeg = 14.f;
	constexpr float EdgeFadeSpeed = 6.f;
	/**
	 * `severe_crescents.gd > cast` : point de contrôle de la courbe (avance 2 m, écart de base + 0,3 m par rang).
	 * Écart voulu avec Godot (3,05 m) : là-bas les croissants contournent une cible immobile droit devant entre 2,5 et
	 * 4,5 m. À 1 m, la courbe reste visible et passe dans la cible (unreal/DECISIONS.md, D-03).
	 */
	constexpr float CastControlForward = 2.f;
	constexpr float CastControlLateral = 1.0f;
	constexpr float CastControlLateralPerRank = 0.3f;
	/** `severe_crescents.gd > reserve` : marge ajoutée au temps de pose des croissants posés. */
	constexpr float ReserveMargin = 0.10f;
	/** `severe_crescents.gd > _start_split` : avance de l'écart, contrôle (avance, écart). */
	constexpr float SplitForward = 0.8f;
	constexpr float SplitControlForward = 1.25f;
	constexpr float SplitControlLateral = 0.65f;
	/** `severe_crescents.gd > _begin_return` : bosse du retour. */
	constexpr float ReturnArcHeight = 0.7f;
	/** `severe_crescents.gd > slam` : bosse, écart latéral (base, par rang), hauteur d'arrivée, durée minimale. */
	constexpr float SlamArcHeight = 1.1f;
	constexpr float SlamControlLateral = 0.5f;
	constexpr float SlamSpreadBase = 0.55f;
	constexpr float SlamSpreadPerRank = 0.35f;
	constexpr float SlamLandHeight = 0.12f;
	constexpr float SlamMinTime = 0.05f;
	/** `severe_crescents.gd > tick (CHARGING)` : rotation des croissants pendant la charge de l'ultime. */
	constexpr float ChargeSpinBase = 9.f;
	constexpr float ChargeSpinAccel = 4.f;
	constexpr float ChargeHeight = 1.20f;
	constexpr float ChargeForward = 1.45f;
	constexpr float ChargeRadius = 0.64f;
	constexpr float ChargeGatherTime = 0.15f;
	/** `severe_crescents.gd > release_ultimate` : éventail (±0,78 × demi-angle), hauteur des arrivées, bosse. */
	constexpr float UltimateFan = 0.78f;
	constexpr float UltimateFinishHeight = 1.1f;
	constexpr float UltimateArcHeight = 0.30f;
	/** `severe_crescents.gd > _tick_cone` : origine du recul de la vague, 0,25 m derrière son origine. */
	constexpr float ConeKnockbackBack = 0.25f;
	/** `roster_kit.gd > _hit` : recul de toutes les zones du kit (Sceau, détonation, flammes, bûchers, retour). */
	constexpr float KitAreaKnockback = 5.f;
	/** `roster_kit.gd > on_dash_hit` : braise de la Comète (rayon, dégâts). */
	constexpr float DashBraiseRadius = 1.4f;
	constexpr float DashBraiseDamage = 7.f;
	/** `roster_kit.gd > _launch_embers` : départ des flammèches au-dessus du Sceau. */
	constexpr float EmberOriginHeight = 0.7f;
	/** `hero_moves.gd > _release_fan` : départ des éclats (hauteur, avance) et ouverture maximale. */
	constexpr float FanOriginHeight = 1.2f;
	constexpr float FanOriginForward = 0.6f;
	constexpr float FanMaxSpreadDeg = 180.f;
	/** `hero_rush.gd > process_strike` : hauteur de la ruée, sortie à la moitié de la vitesse de course. */
	constexpr float StrikeChestHeight = 0.9f;
	constexpr float StrikeExitSpeedFactor = 0.5f;
	/** `hero_attack.gd > request` : ticks d'envol avant la Frappe céleste (1 après un vrai saut, 4 sinon). */
	constexpr int32 AirborneTicksAfterJump = 1;
	constexpr int32 AirborneTicks = 4;
	/** `hero_tick.gd` : freinage du héros mort (m/s²). */
	constexpr float DeathDecel = 20.f;
	/** Secousses codées en dur : écart des croissants, sortie de l'ultime, seconde vague. */
	constexpr float SplitShake = 0.42f;
	constexpr float UltimateShake = 0.6f;
	constexpr float EchoWaveShake = 0.35f;
	/** Hauteur maximale du rayon vers le sol sous la poitrine (`player.gd > aim_ground_distance`, 50 m). */
	constexpr float AimFloorProbe = 50.f;
	/** `roster_animator.gd` : balancement du modèle flottant (rad/s) et vitesse à laquelle il rejoint sa hauteur. */
	constexpr float HoverBobSpeed = 2.4f;
	constexpr float HoverFollow = 8.f;
}
