#pragma once

#include "CoreMinimal.h"
#include "Match/BSMatchRules.h"

/**
 * État d'une partie (ADR-0006, ADR-0011), porté de `src/gameplay/match/match_server.gd`, `revive_rules.gd` et
 * `match_run_stats.gd` : horloge en ticks de 60 Hz, phase, éliminations, série, vies, réapparitions, réanimations,
 * résultat. Logique pure et déterministe, sans moteur : le moteur donne les héros et les faits du tick, lit les faits
 * produits (TakeEvents) et les applique. Personne d'autre ne modifie cet état.
 *
 * Phases et transitions :
 *   Prep → Wave, Over ; Wave → Break, Boss, Over ; Break → Wave, Boss, Over ; Boss → Break, Over ; Over : finale.
 *   Le directeur choisit la phase (SetPhase) ; Over ne vient que d'une fin de partie et n'est jamais quittée.
 *
 * Ordre d'un tick (GDD Gestion de partie CA-09, Multijoueur PVE M2) : horloge → réanimations et réapparitions (par
 * emplacement croissant) → défaite d'équipe (coop) → expiration de la série → limite de temps.
 *
 * Exemple :
 *   FBSMatchState Match;
 *   Match.Start(Config, EBSTeamMode::Solo);
 *   Match.Tick(Heroes);                                  // une fois par 1/60 s
 *   for (const FBSMatchEvent& E : Match.TakeEvents()) { ... }
 */

enum class EBSTeamMode : uint8
{
	Solo,
	Coop
};

enum class EBSMatchStage : uint8
{
	Prep,
	Wave,
	Break,
	Boss,
	Over
};

/** Ce qui empêche de suspendre la partie, None si rien. */
enum class EBSSuspendBar : uint8
{
	None,
	Wave,
	Boss,
	FinalBoss,
	HeroDown,
	/** Un choix de cartes est à l'écran. */
	Offer,
	/** Profil tenu par un autre jeu ou un autre programme. */
	Locked,
	/** Partie finie, en réseau ou sans profil : jamais. */
	Never
};

/** Un héros vu par la partie, relevé par le moteur au début du tick. */
struct BESTSLAYER_API FBSMatchHero
{
	/** Emplacement du joueur, à partir de 1. */
	int32 Slot = 1;
	bool bAlive = true;
	/** Faux : joueur coupé (ignoré par la défaite d'équipe). */
	bool bConnected = true;
	/** Position au sol (m, X et Z de Godot). */
	FVector2D Pos = FVector2D(0.0, 0.0);
};

enum class EBSMatchEventKind : uint8
{
	StageChanged,
	/** Héros à terre : Seconds avant son retour (−1 : aucun retour automatique), Count = vies restantes (solo). */
	HeroDown,
	/** Le héros revient à un point sûr, à choisir par le moteur (BSMatchRules::ChooseSafePoint). */
	HeroRespawn,
	/** Relevé par Other sur sa stèle, à Pos, avec HealthRatio de ses PV. */
	HeroRevived,
	/** Série : Count = longueur, Value = bonus de dégâts à poser sous la source « streak ». */
	StreakChanged,
	Ended
};

struct BESTSLAYER_API FBSMatchEvent
{
	EBSMatchEventKind Kind = EBSMatchEventKind::StageChanged;
	int32 Slot = 0;
	int32 Other = 0;
	int32 Count = 0;
	float Seconds = 0.f;
	float Value = 0.f;
	float HealthRatio = 1.f;
	FVector2D Pos = FVector2D(0.0, 0.0);
};

/** Stèle d'un héros à terre (GDD Multijoueur PVE M3 à M5, F10). */
struct BESTSLAYER_API FBSReviveState
{
	int32 Progress = 0;
	int32 Pause = 0;
	/** Sauveteur compté (0 = aucun). */
	int32 Rescuer = 0;
	int32 Duration = 1;
	bool bDone = false;

	/** Part remplie (0 à 1). */
	float Ratio() const;
};

namespace BSReviveRules
{
	/** F10 : durée (s) = min(time + time_growth × réanimations déjà reçues ; time_max). */
	BESTSLAYER_API float DurationSeconds(const FBSReviveTuning& Tuning, int32 RevivesReceived);
	/** Le sauveteur en cours tant qu'il reste dans le rayon, sinon le plus petit emplacement présent, 0 si personne. */
	BESTSLAYER_API int32 PickRescuer(int32 Current, const TArray<int32>& InRadius);
	/**
	 * Avance d'un tick. Changer de sauveteur remet le compteur à 0 ; chaque coup reçu par lui (RescuerHits(slot)) ajoute
	 * PausePerHit ticks de pause ; bLocked (changement de phase de boss) gèle sans remettre à 0.
	 */
	BESTSLAYER_API FBSReviveState Step(const FBSReviveState& State, const TArray<int32>& InRadius, int32 RescuerHits,
		int32 PausePerHit, bool bLocked);
}

/** Mesures d'une partie (écran de fin, objectifs) : sans effet sur le jeu. */
struct BESTSLAYER_API FBSMatchRunStats
{
	int32 Wave = 0;
	int32 MaxStreak = 0;
	int32 BossesKilled = 0;
	/** Boss vaincu le plus vite (s), 0 = aucun. */
	double BestBossTime = 0.0;
	/** Horloge d'apparition du boss en cours, −1 sans boss. */
	double BossStarted = -1.0;

	void NoteWave(int32 W);
	void NoteBossSpawn(double Clock);
	void NoteBossKill(double Clock);
};

/** Bilan d'un joueur. */
struct BESTSLAYER_API FBSMatchPlayerStats
{
	int32 Slot = 0;
	int32 Kills = 0;
	int32 Damage = 0;
	int32 Taken = 0;
};

/** Compteurs d'une partie solo suspendue entre deux vagues. */
struct BESTSLAYER_API FBSMatchStateSave
{
	int32 Tick = 0;
	int32 Kills = 0;
	int32 DamageDealt = 0;
	int32 DamageTaken = 0;
	int32 RespawnsUsed = 0;
	int32 Wave = 0;
	int32 MaxStreak = 0;
	int32 BossesKilled = 0;
	double BestBossTime = 0.0;
};

class BESTSLAYER_API FBSMatchState
{
public:
	void Start(const FBSMatchConfig& InConfig, EBSTeamMode InTeam);
	/** Reprise, juste après Start : compteurs et horloge rendus, préparation ou pause, série perdue. Slot reçoit les totaux. */
	void Restore(const FBSMatchStateSave& Save, int32 Slot);
	/** Avance d'un tick de 1/60 s. Sans effet une fois la partie finie. */
	void Tick(const TArray<FBSMatchHero>& Heroes);

	// --- Faits donnés par le moteur ---------------------------------------------------------------------------------
	/** Le héros Slot vient de mourir à Pos. Solo sans vie restante : défaite tout de suite. */
	void NoteHeroDied(int32 Slot, const FVector2D& Pos);
	/** Coup reçu par un héros ; bSoft (brûlure) ne coupe pas une réanimation. */
	void NoteHeroHurt(int32 Slot, int32 Damage, bool bSoft);
	/** Dégâts infligés par le héros Slot (0 : hors des héros, compté dans le seul total). */
	void NoteDamageDealt(int32 Slot, int32 Damage);
	/** Ennemi ou boss tué ; Slot = héros crédité (0 : aucun). */
	void NoteKill(int32 Slot);
	void NoteWaveStarted(int32 Wave) { Stats.NoteWave(Wave); }
	void NoteBossSpawned() { Stats.NoteBossSpawn(Clock()); }
	/** Boss vaincu : temps, élimination, et victoire si c'est le boss final. */
	void NoteBossKilled(int32 Slot, bool bFinalBoss);
	/** Changement de phase d'un boss : les réanimations gèlent revive.phase_lock secondes. */
	void LockRevives();
	/** Offre affichée : en solo, le délai de réapparition gèle. */
	void SetOfferOpen(bool bOpen) { bOfferOpen = bOpen; }
	/** Tick de pause coop au-delà de la pause du solo : retiré de l'horloge de rythme. */
	void NoteBreakBonusTick() { ++BreakBonusTicks; }

	/** Change de phase ; refusé (faux) si la partie est finie ou si la transition n'existe pas (voir la table). */
	bool SetStage(EBSMatchStage Next);
	void Lose(const FString& InReason) { End(EBSMatchOutcome::Defeat, InReason); }
	void Abandon() { End(EBSMatchOutcome::Defeat, TEXT("abandoned")); }

	// --- Lecture ----------------------------------------------------------------------------------------------------
	const FBSMatchConfig& GetConfig() const { return Config; }
	EBSTeamMode GetTeam() const { return Team; }
	bool IsSolo() const { return Team == EBSTeamMode::Solo; }
	EBSMatchStage GetStage() const { return Stage; }
	bool IsOver() const { return Outcome != EBSMatchOutcome::None; }
	EBSMatchOutcome GetOutcome() const { return Outcome; }
	/** Motif d'une défaite : no_lives, team_wiped, time, abandoned, boss_missing. */
	const FString& GetReason() const { return Reason; }
	int32 GetTick() const { return TickCount; }
	double Clock() const { return static_cast<double>(TickCount) / BSMatchRules::TicksPerSecond; }
	/** Horloge de rythme (boss à l'heure, rage, limite de temps). Solo : Clock. */
	double PaceClock() const { return static_cast<double>(FMath::Max(TickCount - BreakBonusTicks, 0)) / BSMatchRules::TicksPerSecond; }
	int32 GetKills() const { return Kills; }
	int32 GetDamageDealt() const { return DamageDealt; }
	int32 GetStreak() const { return Streak; }
	/** Part du temps qui reste pour prolonger la série (1 = élimination à l'instant). */
	float StreakLeft() const { return Streak > 0 ? FMath::Clamp(1.f - static_cast<float>(Clock() - LastKillClock) / BSMatchRules::StreakGap, 0.f, 1.f) : 0.f; }
	int32 RespawnsLeft() const { return FMath::Max(Config.SoloRespawns - RespawnsUsed, 0); }
	int32 GetRespawnsUsed() const { return RespawnsUsed; }
	bool IsDown(int32 Slot) const;
	/** Secondes avant le retour de Slot ; −1 s'il est debout ou sans retour automatique. */
	float SecondsToRespawn(int32 Slot) const;
	/** Part de réanimation de Slot (0 à 1). */
	float ReviveRatio(int32 Slot) const;
	/** Pour le bilan de l'équipe : alliés relevés par ce joueur, et ses chutes. */
	int32 RevivesGivenBy(int32 Slot) const { return CountOf(RevivesGiven, Slot); }
	int32 FallsOf(int32 Slot) const { return CountOf(Falls, Slot); }
	float EnrageMult() const { return BSMatchRules::EnrageMultiplier(PaceClock(), Config.Mode, FinalFrom); }
	/** Le boss final est entré : la rage compte à partir de là. */
	void NoteFinalBoss() { if (FinalFrom < 0.0) { FinalFrom = PaceClock(); } }
	const FBSMatchRunStats& GetRunStats() const { return Stats; }
	FBSMatchPlayerStats PlayerStats(int32 Slot) const;

	/** Faits produits depuis le dernier appel, dans l'ordre. */
	TArray<FBSMatchEvent> TakeEvents();

	/** Table des transitions de phase. */
	static bool CanEnter(EBSMatchStage From, EBSMatchStage To);

private:
	struct FDown
	{
		int32 Slot = 0;
		/** Ticks avant le retour automatique ; −1 = aucun. */
		int32 Ticks = -1;
		FVector2D Pos = FVector2D(0.0, 0.0);
		bool bCanRevive = false;
		FBSReviveState Revive;
	};
	struct FSlotCount
	{
		int32 Slot = 0;
		int32 Count = 0;
	};

	void End(EBSMatchOutcome NewOutcome, const FString& InReason);
	void TickDowns(const TArray<FBSMatchHero>& Heroes);
	/** Avance la stèle ; vrai si le héros vient d'être relevé. */
	bool StepRevive(FDown& Down, const TArray<FBSMatchHero>& Heroes);
	void ApplyStreak();
	FBSMatchEvent& Emit(EBSMatchEventKind Kind, int32 Slot = 0);
	const FDown* FindDown(int32 Slot) const;
	FBSMatchPlayerStats& StatsOf(int32 Slot);
	static int32 CountOf(const TArray<FSlotCount>& List, int32 Slot);
	static void AddCount(TArray<FSlotCount>& List, int32 Slot);

	FBSMatchConfig Config;
	EBSTeamMode Team = EBSTeamMode::Solo;
	EBSMatchStage Stage = EBSMatchStage::Prep;
	EBSMatchOutcome Outcome = EBSMatchOutcome::None;
	FString Reason;
	int32 TickCount = 0;
	/** Heure d’entrée du boss final (s, PaceClock) ; négatif : pas encore. Une reprise la note à nouveau. */
	double FinalFrom = -1.0;
	int32 BreakBonusTicks = 0;
	int32 Kills = 0;
	int32 DamageDealt = 0;
	int32 Streak = 0;
	double LastKillClock = -100.0;
	int32 RespawnsUsed = 0;
	int32 ReviveLockTicks = 0;
	bool bOfferOpen = false;
	/** Triés par emplacement. */
	TArray<FDown> Downs;
	TArray<FSlotCount> HitsThisTick;
	TArray<FSlotCount> RevivesReceived;
	TArray<FSlotCount> RevivesGiven;
	TArray<FSlotCount> Falls;
	TArray<FBSMatchPlayerStats> Players;
	FBSMatchRunStats Stats;
	TArray<FBSMatchEvent> Events;
};
