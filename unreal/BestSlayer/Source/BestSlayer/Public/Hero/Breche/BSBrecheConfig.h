#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroBody.h"
#include "Hero/Common/BSUltimateGauge.h"

class FBSFlatJson;

/**
 * Réglages du kit de Brèche, tous lus dans les JSON du jeu Godot (une seule source d'équilibrage) :
 * `heroes/breche.json` (stats, attack, skill, ultimate, passive, dash, dash_attack, plunge, combos, stature),
 * `hero_controller.json` (dash commun, déplacement, saut, entrée, aide à la visée, esquive lue, super-armure),
 * `feedback.json` (hitstop_ms, shake, kick) et
 * `loot_items.json > special_params` (légendaires de Brèche). Unités des JSON : m, m/s, s, ticks de 60 Hz, ms.
 * Structure C++ simple (sans réflexion) : la logique se teste sans moteur. Lecture : FBSBrecheConfig::Parse.
 */
struct BESTSLAYER_API FBSBrecheConfig
{
	/**
	 * Corps commun (FBSHeroBody) : PV, armure, vitesse, recharge du dash et résistance au recul de `breche.json > stats`,
	 * dash du bélier (`breche.json > dash` : speed 19, ticks 6), reste de `hero_controller.json` et `feedback.json`.
	 */
	FBSHeroBodyConfig Body;
	/** Armure de base du héros (`stats.armor`) : le passif Acier résonant compte les points au-dessus. */
	float Armor = 0.f;

	// --- breche.json > attack (« Droite, gauche, rupture » : remparts lancés) ---
	TArray<float> ComboDamage;
	TArray<float> ComboKnockback;
	/** Portée d'un rempart du combo (m). */
	float Range = 0.f;
	TArray<int32> Phases;
	TArray<int32> FinisherPhases;
	int32 ComboWindowTicks = 0;
	float AttackMoveFactor = 0.f;
	/** Distance du point de convergence de la Rupture (m) et rayon de son onde. */
	float Convergence = 0.f;
	float ShockRadius = 0.f;

	// --- breche.json > skill (« Remparts impériaux » : garde puis lancer) ---
	float SkillDamage = 0.f;
	float SkillRange = 0.f;
	float SkillCooldown = 0.f;
	float GuardTime = 0.f;
	/** L'onde de la Rupture grandit avec la portée des remparts (`attack.shock_follows_range`) ; faux : comme Godot. */
	bool bShockFollowsRange = false;
	/** Après des remparts jetés, le clic donne tout de suite la Rupture pendant ce temps (`skill.rupture_ticks`) ; 0 : non, comme Godot. */
	int32 ThrowRuptureTicks = 0;
	/** Un clic en garde jette les remparts, passé ce temps (`skill.click_throws_s`, la parade d'abord), et la garde finit toujours par un lancer ; 0 : non, comme Godot. */
	float ClickThrowsS = 0.f;
	/** Crans de chaleur que le lancer rend à l'arme (`skill.rupture_heat`) : à trois, cette Rupture est une Trempe. */
	int32 ThrowRuptureHeat = 0;
	float GuardDamageMult = 1.f;
	float ImpactConversion = 0.f;
	float ImpactCap = 0.f;
	bool bAutoThrow = false;
	float GuardMoveMult = 1.f;
	float ParryWindowS = 0.f;
	float ParryStunS = 0.f;
	float GuardArmorStep = 0.f;
	float GuardArmorCap = 0.f;

	// --- breche.json > ultimate (« Citadelle de Faille ») ---
	float UltDamage = 0.f;
	float UltStockRatio = 0.f;
	float UltDistance = 0.f;
	float UltWindup = 0.f;
	float UltKnockback = 0.f;
	float UltWaveTime = 0.f;
	float UltChargedGuardTime = 0.f;
	/** Invulnérabilité de l'ultime (s, depuis le départ) : clé absente de breche.json, défaut Godot 0,5. */
	float UltInvulnerability = 0.5f;
	/** Jauge : charge_max, gains, étiquettes de l'ultime. */
	FBSUltimateGauge GaugeTemplate;

	// --- breche.json > passive (« Acier résonant ») ---
	float ArmorDamagePerPoint = 0.f;
	float ArmorDamageCap = 0.f;
	/** La Rupture, les remparts et la Citadelle montent à chaque ennemi déjà touché par le même coup (`passive.resonance_per_hit`, au plus `resonance_max` fois) ; 0 : comme Godot. */
	float ResonancePerHit = 0.f;
	int32 ResonanceMax = 0;

	// --- breche.json > dash (Bélier) et dash_attack (onde d'arrivée) ---
	float RamSpeed = 0.f;
	int32 RamTicks = 0;
	float RamDamage = 0.f;
	float RamKnockback = 0.f;
	float RamHitRadius = 0.f;
	float RamWaveDamage = 0.f;
	float RamWaveKnockback = 0.f;
	float RamWaveRadius = 0.f;
	int32 RamWaveRecoverTicks = 0;
	bool bRamCooldownAfterRecover = false;

	// --- breche.json > plunge (Chute du rempart) ---
	float PlungeDamage = 0.f;
	float PlungeKnockback = 0.f;
	float PlungeRadius = 0.f;
	float PlungeFallSpeed = 0.f;
	int32 PlungeRecoverTicks = 0;

	// --- breche.json > combos ---
	/** Mur d'acier (clic maintenu) puis Poussée des remparts. */
	int32 ChargeHoldTicks = 0;
	int32 ChargeMinTicks = 0;
	int32 ChargeFullTicks = 0;
	float ChargeMoveFactor = 1.f;
	float ChargeFrontBlock = 0.f;
	float ChargeFrontHalfAngleDeg = 0.f;
	float PushReachMin = 0.f, PushReachMax = 0.f;
	float PushHalfAngleDeg = 0.f;
	float PushDamageMin = 0.f, PushDamageMax = 0.f;
	float PushKnockbackMin = 0.f, PushKnockbackMax = 0.f;
	int32 PushRecoverTicks = 0;
	/** Bond du bélier (clic puis saut). */
	float LeapSpeed = 0.f;
	float LeapMinForwardDot = 0.f;
	/** Chute du rempart : faille en ligne à la réception. */
	float LineLength = 0.f;
	float LineHalfWidth = 0.f;
	float LineDamage = 0.f;
	float LineKnockback = 0.f;
	/** Riposte de faille. */
	float RiposteWindowS = 0.f;
	float RiposteStunS = 0.f;
	/** Bélier blindé. */
	float ArmoredRamStockMult = 0.f;
	/** Rupture chargée. */
	int32 ChargedRuptureWindowTicks = 0;
	/** Ancre de rempart. */
	float AnchorWindowS = 0.f;
	float AnchorMaxDistance = 0.f;
	float AnchorDamageMult = 1.f;
	/** Bastion relevé. */
	float BastionMinStock = 0.f;
	int32 BastionWalls = 0;
	float BastionDurationS = 0.f;
	float BastionDistance = 0.f;
	float BastionWidth = 0.f;
	float BastionThickness = 0.f;

	/** breche.json > combos > charge > full_sound : son de la charge pleine. */
	FString ChargeFullSound;
	/** breche.json > sfx : clé logique (swing, finisher, impact, guard, skill_throw, quake…) → événement de audio.json. */
	TArray<FString> SfxKeys;
	TArray<FString> SfxEvents;
	/** Événement sonore d'une clé logique (`player._attack_sfx`) ; Fallback si la clé manque. */
	FString Sfx(const FString& Key, const FString& Fallback) const
	{
		for (int32 I = 0; I < SfxKeys.Num(); ++I)
		{
			if (SfxKeys[I] == Key)
			{
				return SfxEvents[I];
			}
		}
		return Fallback;
	}

	/** breche.json > stature > scale : taille du modèle (les remparts flottent à hauteur d'épaule de ce modèle). */
	float StatureScale = 1.f;

	// --- hero_controller.json (hors corps commun) ---
	float TurnSpeed = 0.f;
	bool bSuperArmor = false;
	bool bBossesInterrupt = true;
	TArray<FString> SuperArmorInterrupters;

	// --- feedback.json ---
	int32 HitstopHitMs = 0, HitstopHeavyMs = 0, HitstopUltimateMs = 0;
	float ShakeHit = 0.f, ShakeFinisher = 0.f, ShakeUltimate = 0.f;
	/** Trempe (Rupture à chaleur pleine) ; sans réglage, celle du coup lourd. */
	int32 HitstopTemperMs = 0;
	float ShakeTemper = 0.f;
	float KickLightM = 0.f, KickFinisherM = 0.f;
	/** Corps figé rendu en douceur (s, m) et tremblement des cibles pendant le gel (m, Hz). */
	float HitstopReturnS = 0.f, HitstopReturnMaxM = 0.f;
	float FreezeShakeM = 0.f, FreezeShakeHz = 0.f;
	/** Élargissement du champ de vision pendant le bélier (degrés) et son lissage (1/s, hero_controller.json). */
	float DashFovKickDeg = 0.f, DashFovLerpK = 0.f;

	// --- loot_items.json > special_params (légendaire « Citadelle inversée », Unique « Sursaut de garde ») ---
	float GravityDelayS = 0.f;
	float GravityForce = 0.f;
	float GravityPullRadiusMult = 1.f;
	float GravityReleaseKnockback = 0.f;
	float GravityStunS = 0.f;
	float GuardBurstDamage = 0.f;
	float GuardBurstRadius = 0.f;

	/**
	 * Lit tous les réglages depuis les fichiers aplatis (les stats d'augment, elles, passent par FBSHeroStats et
	 * `stats.json`). Une clé obligatoire absente est signalée par « fichier > clé » ; renvoie faux s'il en manque.
	 */
	static bool Parse(const FBSFlatJson& Hero, const FBSFlatJson& Controller, const FBSFlatJson& Feedback,
		const FBSFlatJson& Loot, FBSBrecheConfig& Out, TArray<FString>& OutErrors);
};
