#pragma once

#include "CoreMinimal.h"
#include "Data/BSGameDataTypes.h"

class FBSFlatJson;

/**
 * Boss adaptatifs (GDD design/gdd/boss-adaptatifs.md), repris de `src/gameplay/bosses/boss_adaptive.gd`. Logique pure,
 * sans hasard : compte les directions d'esquive de chaque joueur vues depuis sa caméra, les oublie peu à peu (F4), en
 * tire au plus deux habitudes (F1) et la force du contre de chacune (F2). Le boss multiplie alors le poids de
 * l'attaque-contre par (1 + force) à son tirage (F3). Seuls les poids changent : ni PV, ni dégâts, ni télégraphe.
 *
 * Exemple :
 *   FBSBossAdaptive Model(Config);
 *   Model.RecordDodge(1, FVector2D(-1, 0));                 // le joueur 1 esquive à gauche (X = droite, Y = arrière)
 *   Model.Advance(1.0 / 60.0);                              // temps de partie
 *   const TArray<FBSBossHabit> Habits = Model.Profile(1);   // {gauche, part 0,73, force 0,4}
 */
enum class EBSDodgeHabit : uint8 { None, Left, Right, Back, Forward };

/** Une habitude active du joueur, et la force de son contre (0 à 1). */
struct BESTSLAYER_API FBSBossHabit
{
	EBSDodgeHabit Habit = EBSDodgeHabit::None;
	double Share = 0.0;
	double Force = 0.0;
};

/** Contres d'un boss : attaque favorisée pour chaque habitude (`bosses.json > <boss> > adaptive > counters`). */
struct BESTSLAYER_API FBSBossCounters
{
	/** Attaque par habitude, indexée par EBSDodgeHabit ; NAME_None : aucun contre. */
	FName Attacks[5];

	FName Of(EBSDodgeHabit Habit) const { return Attacks[static_cast<int32>(Habit)]; }
	/** Faux : boss scripté pur. */
	bool HasAny() const;
	static FBSBossCounters Load(const FBSFlatJson& Bosses, const FString& BossKey);
};

/** Réglages communs (`bosses.json > adaptive`). */
struct BESTSLAYER_API FBSBossAdaptiveConfig
{
	/** Faux : tous les boss restent scriptés purs. */
	bool bEnabled = false;
	double MinObservations = 12.0;
	double Threshold = 0.55;
	double ForceMax = 1.0;
	/** Part de sa force que garde la seconde habitude. */
	double SecondForce = 0.6;
	int32 MaxHabits = 2;
	/** Tous les DecayPeriodS de partie, les compteurs sont multipliés par DecayFactor. */
	double DecayPeriodS = 180.0;
	double DecayFactor = 0.5;
	/** Sous cette longueur, aucune direction n'est tenue : l'esquive ne compte pas. */
	double DeadZone = 0.3;

	/** Bloc absent : adaptation coupée. */
	static FBSBossAdaptiveConfig Load(const FBSFlatJson& Bosses);
};

/** Esquives retenues d'une partie suspendue. */
struct BESTSLAYER_API FBSBossMemorySave
{
	struct FSeat
	{
		int32 Slot = 0;
		/** Par habitude, dans l'ordre d'EBSDodgeHabit (la case None reste à zéro). */
		TArray<double> Counts;
		TArray<int32> Announced;
	};
	double Clock = 0.0;
	TArray<FSeat> Seats;
};

class BESTSLAYER_API FBSBossAdaptive
{
public:
	FBSBossAdaptive() = default;
	explicit FBSBossAdaptive(const FBSBossAdaptiveConfig& InConfig) : Config(InConfig) {}

	/** Clé JSON d'une habitude (« dodge_left »…) ; vide pour None. */
	static const TCHAR* HabitKey(EBSDodgeHabit Habit);
	/** Direction tenue au moment du dash (X = droite, Y = arrière), None sous la zone morte. */
	static EBSDodgeHabit Classify(const FVector2D& Move, double DeadZone);
	/** Direction du monde vue depuis une caméra tournée de YawDeg : X = droite, Y = arrière (repère de Classify). */
	static FVector2D CameraMove(const FVector& WorldMove, float YawDeg);
	/** F2 : clamp((part − seuil) / (1 − seuil), 0, 1) × force max. */
	static double ForceFor(double Share, double Threshold, double ForceMax);
	/** F3 : multiplicateur du poids d'une attaque. Deux habitudes contrées par elle : la plus forte compte. */
	static double WeightMult(const TArray<FBSBossHabit>& Known, const FBSBossCounters& Counters, FName Attack);

	/** Compte une esquive ; renvoie l'habitude comptée. */
	EBSDodgeHabit RecordDodge(int32 Slot, const FVector2D& Move);
	/** Temps de partie : oubli (F4). */
	void Advance(double Seconds);
	/** Esquives comptées pour ce joueur, oubli compris. */
	double Total(int32 Slot) const;
	/** Habitudes actives, la plus marquée d'abord ; vide sous le minimum d'observations ou adaptation coupée. */
	TArray<FBSBossHabit> Profile(int32 Slot) const;
	/** Joueurs observés. */
	TArray<int32> Slots() const;
	/** Vrai la première fois seulement qu'une habitude de ce joueur est annoncée (R6). */
	bool TakeAnnouncement(int32 Slot, EBSDodgeHabit Habit);

	FBSBossMemorySave MakeSave() const;
	/** Reprend les esquives d'une partie suspendue ; une valeur absurde est ignorée. */
	void Restore(const FBSBossMemorySave& Save);

	const FBSBossAdaptiveConfig& GetConfig() const { return Config; }

private:
	struct FEntry
	{
		int32 Slot = 0;
		double Counts[5] = {0.0, 0.0, 0.0, 0.0, 0.0};
		bool bAnnounced[5] = {false, false, false, false, false};
	};
	const FEntry* Find(int32 Slot) const;
	FEntry& Entry(int32 Slot);

	FBSBossAdaptiveConfig Config;
	TArray<FEntry> Entries;
	double ClockS = 0.0;
};
