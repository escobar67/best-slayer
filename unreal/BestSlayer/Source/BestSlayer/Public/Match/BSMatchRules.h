#pragma once

#include "CoreMinimal.h"

class FBSFlatJson;
class FBSGameRng;

/**
 * Règles pures d'une partie (GDD Gestion de partie, F1 à F7), portées de `src/gameplay/match/match_math.gd` et de la
 * partie « boss » de `wave_manager.gd` et `boss_rules.gd`. Aucun moteur, aucun hasard caché : les flux sont passés en
 * paramètre. Unités du jeu Godot : secondes, ticks de 60 Hz, mètres. Les points au sol sont des FVector2D (X, Z de Godot),
 * relatifs au centre de l'arène ; le moteur les convertit par BSUnits::GodotXZToUE.
 */

/** Résultat d'une partie. */
enum class EBSMatchOutcome : uint8
{
	None,
	Victory,
	Defeat
};

/**
 * Règles d'un mode (`arena_waves.json > modes.<id>`). Une durée à 0 est désactivée. Le MOMENT des boss est dans
 * FBSWaveTables (Waves/) ; ici, leur identité, leurs PV et la fin de partie.
 */
struct BESTSLAYER_API FBSMatchModeRules
{
	FString Id;
	FString Label;
	int32 FinalWave = 0;
	/** Identifiant du boss final, ou « random » (tiré dans bosses.json > final_boss_pool). */
	FString FinalBoss;
	TArray<FString> MidBossPool;
	TArray<float> MidBossHealth;
	TArray<float> MidBossDamageMult;
	/** Tirage du boss final propre au mode ; vide = bosses.json > final_boss_pool. */
	TArray<FString> FinalBossPool;
	/** Boss final : PV et dégâts propres à ce créneau, par boss ; absent = les siens. */
	TMap<FString, float> FinalBossHealth;
	TMap<FString, float> FinalBossDamageMult;
	/** Part des PV d'un créneau de mi-parcours que prend ce boss (l'Astrarique se protège par sa garde) ; absent = 1. */
	TMap<FString, float> MidBossHealthShare;
	float EnrageStart = 0.f;
	float EnragePerMinute = 0.f;
	float EnrageMax = 1.f;
	float HardCap = 0.f;
	/** Minutes que vaut au moins une vague franchie, pour la foule et l'XP ; 0 : l'horloge seule. */
	float WaveMinutes = 0.f;
	/** Rage comptée depuis le début du boss final (s) ; 0 : à EnrageStart, quelle que soit la partie. */
	float RageAfterFinal = 0.f;
};

/** Réanimation par un allié (`arena_waves.json > revive`, GDD Multijoueur PVE M3 à M5). */
struct BESTSLAYER_API FBSReviveTuning
{
	float Time = 0.f;
	float TimeGrowth = 0.f;
	float TimeMax = 0.f;
	float Radius = 0.f;
	float Health = 1.f;
	float Invuln = 0.f;
	float HitPause = 0.f;
	float PhaseLock = 0.f;
};

/** Réglages d'une partie pour un mode et une difficulté donnés. */
struct BESTSLAYER_API FBSMatchConfig
{
	FBSMatchModeRules Mode;
	FString Difficulty;
	/** Boss selon la difficulté : PV, dégâts, patience au contact, enchaînements (`difficulties.<id>.boss_*`). */
	float BossHealthMult = 1.f;
	float BossDamageMult = 1.f;
	float BossPatienceMult = 1.f;
	/** Plafond du seuil d'étourdissement, en fois le premier, par boss, s'il est plus bas que le leur. Absent : le leur. */
	TMap<FString, float> BossStaggerCap;
	/** Recharge des ripostes de boss × ; part des PV max d'un héros qu'un coup de boss peut prendre (0 : sans plafond). */
	float BossRiposteCooldownMult = 1.f;
	float BossRecoverMult = 1.f;
	float BossHitCap = 0.f;
	bool bBossChains = false;
	/** Vies de réserve en solo (`difficulties.<id>.respawns`). */
	int32 SoloRespawns = 0;
	float RespawnDelay = 0.f;
	float RespawnInvulnerability = 0.f;
	float CoopBase = 0.f;
	float CoopPerMinute = 0.f;
	float CoopMax = 0.f;
	float CoopDifficultyMult = 1.f;
	bool bCoopAutoRespawn = true;
	FBSReviveTuning Revive;
	float ArenaHalfSize = 0.f;
	/** Rayon d'une arène ronde ; 0 = carrée. */
	float ArenaRadius = 0.f;
	/** Demi-côté du carré des boss (`boss_arena_edge` de la carte, sinon ArenaHalfSize + 3 ; wave_manager.gd). */
	float BossArenaEdge = 0.f;

	/**
	 * Lit `arena_waves.json` aplati. ModeId ou DifficultyId vides : `default_mode`, `default_difficulty`.
	 * Faux (erreurs nommées) si une donnée obligatoire manque ou si le mode ou la difficulté n'existent pas.
	 */
	bool Load(const FBSFlatJson& ArenaWaves, const FString& ModeId, const FString& DifficultyId, TArray<FString>& OutErrors);
};

/** Boss de mi-parcours tiré : identité et créneau. */
struct BESTSLAYER_API FBSMidBossPick
{
	FString Id;
	/** PV voulus du créneau (mid_boss_health) ; 0 = PV propres du boss. */
	float Health = 0.f;
	float DamageMult = 1.f;
};

namespace BSMatchRules
{
	constexpr int32 TicksPerSecond = 60;
	/** F5 : écart maximal entre deux éliminations d'une série (s). */
	constexpr float StreakGap = 4.f;
	/** F6 : distances minimales d'un point de réapparition (m). */
	constexpr float SafeEnemyDist = 10.f;
	constexpr float SafeHazardDist = 4.f;

	/** Secondes → ticks, au plus proche, jamais négatif. */
	BESTSLAYER_API int32 ToTicks(float Seconds);
	/** F2 : un tick d'attente de moins ; gelée tant qu'une offre est ouverte (solo). */
	BESTSLAYER_API int32 AdvanceRespawn(int32 RemainingTicks, bool bOfferOpen);
	/** F3 : délai coop (s) à TMinutes : min(base + par minute × t ; max) × difficulté ; −1 sans réapparition automatique. */
	BESTSLAYER_API float CoopRespawnSeconds(float TMinutes, const FBSMatchConfig& Cfg);
	/** F5 : série suivante : +1 si l'écart est ≤ 4 s, sinon 1. */
	BESTSLAYER_API int32 NextStreak(int32 Streak, double LastKill, double Now);
	BESTSLAYER_API bool StreakExpired(double LastKill, double Now);
	/** F5 : +1 % de dégâts par tranche de 10, au plus +10 %. Exemple : série 25 → 0,02. */
	BESTSLAYER_API float StreakDamageBonus(int32 Streak);
	/** F7 : rage du boss, ×(1 + par minute × minutes après enrage_start), plafonnée ; 1 si le mode n'en a pas. */
	/** FinalFrom : heure où le boss final est entré ; négatif : pas encore. */
	BESTSLAYER_API float EnrageMultiplier(double PaceClock, const FBSMatchModeRules& Mode, double FinalFrom = -1.0);
	/** Avancée de la partie (min) : l'horloge, ou les vagues franchies si le joueur va plus vite qu'elle. */
	BESTSLAYER_API double ProgressMinutes(double PaceClock, int32 Wave, const FBSMatchModeRules& Mode);
	/** Ordre du tick : victoire avant défaite. */
	BESTSLAYER_API EBSMatchOutcome ResolveTick(bool bFinalBossDead, bool bDefeatCondition);

	/** F6 : grille 5 × 5 des points de réapparition possibles, à 3 m du bord ; les coins d'une arène ronde sont écartés. */
	BESTSLAYER_API TArray<FVector2D> RespawnCandidates(const FBSMatchConfig& Cfg);
	/**
	 * F6 : indice du point de réapparition. Valide : ≥ 10 m des ennemis et ≥ 4 m des dangers ; le plus proche d'un allié,
	 * sinon du centre. Aucun valide : le plus loin des ennemis. Égalité : plus petit indice. −1 sans candidat.
	 */
	BESTSLAYER_API int32 ChooseSafePoint(const TArray<FVector2D>& Candidates, const TArray<FVector2D>& Enemies,
		const TArray<FVector2D>& Hazards, const TArray<FVector2D>& Allies);

	/** R1 : boss de mi-parcours sans répétition (liste triée, flux « boss ») ; tous déjà vus : liste complète. */
	BESTSLAYER_API FString PickMidBoss(const TArray<FString>& Pool, const TArray<FString>& Used, FBSGameRng& Rng);
	/** Créneau Index (0 = premier) d'un boss de mi-parcours : identité, PV et dégâts. */
	BESTSLAYER_API FBSMidBossPick MidBossSlot(int32 Index, const FBSMatchModeRules& Mode, const TArray<FString>& Used, FBSGameRng& Rng);
	/** Boss final : fixe, ou tiré de la graine maître (dérivée « final_boss », sans consommer les flux de jeu). */
	BESTSLAYER_API FString FinalBossFor(const FBSMatchModeRules& Mode, const TArray<FString>& FinalPool, uint64 MasterSeed);
}
