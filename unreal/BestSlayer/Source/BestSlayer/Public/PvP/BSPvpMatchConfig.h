#pragma once

#include "CoreMinimal.h"
#include "PvP/BSPvpConfig.h"

/**
 * Réglages du déroulé d'une partie de Débordement que BSPvpConfig ne lisait pas encore : fin de partie, garde du Fanal,
 * rattrapage des envois, cadeau, boss commun, confirmation, menu, barres de vie, salves et bots. Mêmes sources
 * (`pvp.json`, `arena_debordement.json`, `arena_waves.json`, `enemies.json`) et mêmes défauts que les `.get(clé, défaut)`
 * de Godot (debordement_director.gd, pvp_wave_pacer.gd, pvp_bot_brain.gd, pvp_hero_combat.gd).
 */

/** Un envoi de la suite tournante des bots (`bots.send.rotation`). */
struct BESTSLAYER_API FBSPvpRotationItem
{
	FString Kind;
	int32 Weight = 1;
};

/** Réglages des bots (`pvp.json > modes > debordement > bots`). Pressions en part du seuil, PV en part du maximum, m, s. */
struct BESTSLAYER_API FBSPvpBotConfig
{
	/** Faux si le bloc `bots` manque : les bots restent immobiles, comme dans Godot. */
	bool bLoaded = false;
	float ThinkEveryS = 0.25f;

	float DefendBase = 0.5f;
	float DefendPressure = 2.f;
	float Invade = 1.5f;
	float Boss = 1.7f;
	float Retreat = 10.f;
	float KeepBonus = 0.f;

	float InvadeMaxPressure = 0.45f;
	float InvadeAbortPressure = 0.8f;
	float InvadeMinHp = 0.6f;
	float InvadeHpAdvantage = 1.f;
	float InvadeAbortHpRatio = 0.f;
	float InvadeMinTimeLeftS = 20.f;
	float ChaseRadius = 12.f;

	float BossMaxPressure = 0.5f;
	float BossLeavePressure = 0.85f;
	float BossMinHp = 0.5f;
	float EscortMaxPressure = 0.2f;
	float EscortLeavePressure = 0.5f;
	float RiposteS = 4.f;
	float RiposteCooldownS = 8.f;
	float RiposteRadius = 8.f;

	float RetreatHp = 0.35f;
	float RetreatHpPerM = 0.f;
	float RetreatHpMax = 0.35f;
	float RecoverHp = 0.6f;

	float FanalWeight = 0.3f;
	float SelfWeight = 1.f;
	float WeightBonus = 0.f;
	float TargetKeepBonus = 0.f;
	float AllyMalus = 0.f;
	/** Danger par type d'ennemi ; « hero » = envahisseur. */
	TArray<FBSPvpNamed> Danger;

	float RangeShare = 0.8f;
	float FaceRangeMult = 2.f;
	float DefaultRange = 2.4f;
	float AttackEveryS = 0.3f;
	float SkillEveryS = 4.f;
	float UltimateEveryS = 6.f;
	int32 UltimateMinMonsters = 3;
	float UltimateRadius = 5.f;
	float DashGap = 9.f;
	float DashEveryS = 3.f;

	// Réglages propres à Unreal, lus dans `bots.duel` si pvp.json les donne un jour (DECISIONS V-35).
	/** Part des coups annoncés qu'un bot esquive, temps de réaction, repos entre deux esquives et après un coup laissé passer (s). */
	float DodgeChance = 0.4f;
	float DodgeReactS = 0.15f;
	float DodgeEveryS = 2.5f;
	float DodgeRetryS = 0.6f;
	/** Portée à laquelle un coup inquiète, au-delà du rayon de l'attaquant (m). */
	float DodgeRadius = 4.f;
	/** Un héros vient d'attaquer si son coup a moins de DodgeSeeS s ; le boss prépare le sien à partir de cette part. */
	float DodgeSeeS = 0.12f;
	float DodgeBossWindup = 0.6f;
	/** Pris dans le brouillard : part des esquives gardée, et délai allongé entre ses coups et ses compétences. */
	float FogDodge = 0.25f;
	float FogSlow = 2.f;
	/** Face à un héros : coups d'une série, puis souffle (s) pendant lequel il tourne autour de lui. */
	int32 BurstMin = 3;
	int32 BurstMax = 6;
	float BreatheMinS = 0.35f;
	float BreatheMaxS = 0.8f;
	/** Objets adverses visibles : coups au plus d'affilée sur un porteur de Garde brisée, et distance (m) où il souffle ensuite. */
	int32 BreakerBurst = 2;
	float BreakerClearM = 4.2f;

	float AvoidMargin = 1.f;
	float WaypointReach = 1.5f;
	float GapClear = 2.5f;
	float GuardDist = 7.f;
	float GuardSpread = 3.f;
	float StuckS = 0.8f;
	float StuckDist = 0.4f;
	float UnstickS = 0.5f;
	float AllyHomeHoldS = 1.5f;

	float SendMinIntervalS = 12.f;
	float SendReserve = 10.f;
	float MonstersPressure = 0.5f;
	float FinishPressure = 0.9f;
	TArray<FBSPvpRotationItem> Rotation;
	TArray<FString> PressureKinds;
	TArray<FString> DuelKinds;
	TArray<FString> FinishKinds;
	TArray<FString> SaveKinds;
	float SaveMaxWaitS = 45.f;
};

/** Aspect du Fanal (`fanal_look`) : les nombres que lisent les règles de BSFanalRules. */
struct BESTSLAYER_API FBSFanalLookConfig
{
	FVector LookScale = FVector(1.0, 1.0, 1.0);
	float FlameMinM = 1.25f;
	float FlameMaxM = 7.75f;
	float FlameSizeLow = 0.55f;
	float FlameSizeFull = 1.f;
	float FlameSpeedMps = 1.6f;
	float GutterBelow = 0.25f;
	float LanternFloorM = 7.f;
	FString FlameCore = TEXT("#F2E6CC");
	FString FlameEdge = TEXT("#E8D2B4");
	FString FlameLightColor = TEXT("#FFE6C4");
	float FlameLightLow = 2.4f;
	float FlameLightFull = 5.4f;
	float FlameLightRangeM = 16.f;
	float RiftMinM = 0.5f;
	float RiftMaxM = 7.2f;
	int32 RiftNotches = 10;
	float NotchHysteresis = 0.35f;
	float NotchRiseS = 0.4f;
	float JoltS = 0.45f;
	float FailleEnergyLow = 0.4f;
	float FailleEnergyFull = 2.6f;
	float RiftLightLow = 0.6f;
	float RiftLightFull = 4.f;
	float RiftLightRangeM = 7.f;
	TArray<float> GaugeAt = {0.25f, 0.5f, 0.75f, 1.f};
	float OverflowPulse = 0.4f;
	float OverflowPulseHz = 1.6f;
	float WearStart = 0.9f;
	float WearFull = 0.15f;
	TArray<float> SilhouetteAt = {0.75f, 0.5f, 0.25f};
	float SpireLeanDeg = 9.f;
	float PinnacleDeg = 95.f;
	float PinnacleDropM = 4.6f;
	TArray<float> SmokeAt = {0.75f, 0.5f, 0.25f};
	float CollapseS = 1.6f;
	float CollapseCradleM = 0.95f;
	float CollapseHeadTiltDeg = 24.f;
	float CollapseHeadDropM = 2.f;
};

/** Déroulé d'une partie de Débordement. */
struct BESTSLAYER_API FBSPvpMatchConfig
{
	// breaches, end, fanal
	float ReturnGraceS = 3.f;
	float TimeoutS = 1500.f;
	float DefendedRadius = 8.f;
	int32 FanalHitsPerS = 3;
	// rattrapage des envois, par palier (0, 1, 2)
	float CatchupHp[3] = {1.f, 1.25f, 1.5f};
	float CatchupDmg[3] = {1.f, 1.1f, 1.2f};
	/** Un allié bot confirme un envoi cher après ce délai (s). */
	float BotConfirmDelayS = 1.f;
	/** Menu des envois, dans l'ordre des touches 1 à 9 ; un envoi absent est refusé. */
	TArray<FString> Menu;
	// curses.curse_heavy.move_mult : saut et dash
	float HeavyMoveMult = 0.8f;
	// cadeau empoisonné
	float GiftFuseS = 20.f;
	float GiftRadius = 3.f;
	float GiftOpenRadius = 1.2f;
	float GiftPetardSpread = 1.8f;
	float GiftLookScale = 1.3f;
	float PetardDamage = 30.f;
	float PetardKnockback = 9.f;
	/** XP de base par type d'ennemi (`enemies.json > types > <type> > xp`), pour la Rancune d'un kill. */
	TArray<FBSPvpNamed> EnemyXp;
	// boss commun
	FString CentreBossId = TEXT("contremaitre");
	float CentreEdgeShare = 0.7f;
	float CentreVanishS = 0.8f;
	FString CentreSpotColor = TEXT("#cfe3ff");
	float CentreSpotAngleDeg = 32.f;
	float CentreSpotEnergy = 6.f;
	// rythme des vagues (arena_waves.json > modes > debordement)
	bool bTeamPaced = false;
	float EarlyBreakS = 6.f;
	float MaxWaveTimeS = 71.f;
	float GroupIntervalS = 0.7f;
	int32 GroupSizeMax = 4;
	int32 MaxAlivePerHalf = 30;
	// réapparition (arena_waves.json > pvp_respawn)
	float RespawnBase = 6.f;
	float RespawnPerLevel = 0.6f;
	float RespawnPerMinute = 0.3f;
	float RespawnMax = 30.f;
	// salves (pvp.json > combat)
	float SalvoWindowS = 1.f;
	float SalvoWindowUltS = 1.f;
	float CritDamageRatio = 1.f;
	bool bFractionalHealth = true;
	// couleurs relatives et barres de vie
	FString AllyColor = TEXT("#BCD0E6");
	FString EnemyColor = TEXT("#E8A25A");
	FString BarFill = TEXT("#A89F92");
	FString BarTrail = TEXT("#EDE4D3");
	FString BarEmpty = TEXT("#15131A");
	bool bBarSentTeamColor = true;

	FBSPvpBotConfig Bots;
	FBSFanalLookConfig FanalLook;
};

namespace BSPvpMatchConfig
{
	/** Pvp = pvp.json, Waves = arena_waves.json, Enemies = enemies.json. */
	BESTSLAYER_API FBSPvpMatchConfig Load(const IBSPvpNumbers& Pvp, const IBSPvpNumbers& Waves, const IBSPvpNumbers& Enemies);
}
