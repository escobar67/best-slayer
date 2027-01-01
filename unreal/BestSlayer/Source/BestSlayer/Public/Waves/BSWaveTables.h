#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"

/**
 * Réglages des vagues complètes, lus une fois dans les JSON du jeu Godot (GDD design/gdd/vagues-et-apparitions.md) :
 * `arena_waves.json` avec la difficulté appliquée (difficulty_rules.gd > apply), les réglages d'arène de la carte par-dessus
 * (`arena_maps.json` > arena_overrides, map_catalog.gd > arena_cfg) et les coûts et affixes de `enemies.json`.
 *
 * Unités des vagues pures : mètres et secondes, points au sol en repère Godot (FVector2D : X = x, Y = z), calculs en double
 * comme Godot. La conversion au monde Unreal est dans BSWaveWorld.
 * Limite du JSON aplati : un objet ou une liste VIDE ne laisse aucune clé. Une carte qui vide `gate_points` (« debordement »,
 * PvP, hors de ce portage) garderait donc les portes de base : couper `gates.enabled` à la place.
 */

/** Valeur nommée d'une table du JSON (poids, part, coût). */
struct BESTSLAYER_API FBSWaveValue
{
	FString Id;
	double Value = 0.0;
};

/** Vague spéciale (`specials`). */
struct BESTSLAYER_API FBSWaveSpecial
{
	FString Id;
	FString Label;
	FString Sub;
	/** Type qui doit être débloqué ; vide : aucun. */
	FString Requires;
	int32 MinWave = 0;
	double BudgetMult = 1.0;
	double AliveMult = 1.0;
	int32 ExtraElites = 0;
	bool bElitesFirst = false;
	/** Types propres à cette vague ; sans eux, tirage normal (type_weights et parts max). */
	bool bHasTypes = false;
	TArray<FBSWaveValue> Types;
	/** Part du budget réservée à certains types. */
	bool bHasShare = false;
	TArray<FBSWaveValue> Share;
};

/** Portes des vagues (`gates`). */
struct BESTSLAYER_API FBSWaveGateTuning
{
	bool bEnabled = false;
	int32 Count = 1;
	int32 CountLate = 1;
	int32 LateFromWave = 999;
	int32 CoopCount = 1;
	/** < 0 : pas de règle propre à la Faille. */
	int32 RiftCount = -1;
	int32 RiftCountLate = -1;
	int32 RiftLateFromWave = 999;
	int32 MaxCount = 4;
	double MinSeparation = 0.0;
	double MaxGapDeg = 360.0;
	int32 PickAttempts = 1;
	double PickHeroClearance = 0.0;
	double Spread = 3.0;
	int32 Attempts = 10;
};

/** Palier des portails tournants (`rotating_gates.by_wave`) ; −1 : valeur de base. */
struct BESTSLAYER_API FBSWavePortalStep
{
	int32 FromWave = 1;
	int32 ActiveMin = -1;
	int32 ActiveMax = -1;
	int32 MaxVisible = -1;
};

/** Portails tournants (`rotating_gates`, prototype de la carte cachée `proto_portails`). */
struct BESTSLAYER_API FBSWavePortalTuning
{
	bool bEnabled = false;
	int32 ActiveMin = 2;
	int32 ActiveMax = 3;
	int32 MaxVisible = 3;
	/** Plafond de `rotating_gates.max_count`, sinon `gates.max_count`. */
	int32 MaxCount = 4;
	int32 EndlessMaxCount = 4;
	int32 GroupsPerGate = 3;
	double WarnTime = 1.0;
	double CloseTime = 0.5;
	double MaxLife = 14.0;
	double MaxLifeJitter = 0.0;
	double HeroMinDistance = 7.0;
	double HeroWaitDistance = 7.0;
	double BlockedCloseTime = 4.0;
	double StallFallbackTime = 6.0;
	double MinSeparation = 0.0;
	TArray<FBSWavePortalStep> ByWave;
	TArray<FBSWavePortalStep> EndlessByWave;
	TArray<FVector2D> EndlessPoints;
};

/** Vague de Faille (`rift`) : renforts seulement ; le portail et la récompense sont au déroulé de partie. */
struct BESTSLAYER_API FBSWaveRiftTuning
{
	double BudgetMult = 1.0;
	double HealthMult = 1.0;
	double DamageMult = 1.0;
	double EliteBonus = 0.0;
	double DecisionTime = 0.0;
};

/** Mode de partie (`modes.<id>`). */
struct BESTSLAYER_API FBSWaveMode
{
	FString Id;
	int32 FinalWave = 8;
	/** Boss de mi-parcours à l'heure (s d'horloge de rythme) et après une vague : le premier des deux. */
	TArray<double> MidBossTimes;
	TArray<int32> MidBossAfterWaves;
	/** Boss final au plus tard (s) ; 0 : jamais forcé. */
	double FinalBossDeadline = 0.0;
	bool bEndless = false;
};

/** Ce que la partie choisit au lancement. */
struct BESTSLAYER_API FBSWaveSelection
{
	/** « normal », « difficile », « cauchemar » ; inconnu ou vide : default_difficulty. */
	FString Difficulty;
	/** « fonderie », « radome »… ; vide ou inconnue : aucun réglage de carte. */
	FString Map;
	/** « complete », « tranche » ; vide ou inconnu : default_mode. */
	FString Mode;
	/**
	 * Types d'ennemis que le jeu sait faire apparaître ; vide : tous ceux de enemies.json. Unreal n'a que
	 * faucheur, tireur, tank et petard : les autres sont retirés du tirage, jamais remplacés après coup.
	 */
	TArray<FString> AvailableTypes;
	/** Graine de la partie : ordre d'arrivée des types de `type_unlock_shuffle`. 0 : ordre du fichier. */
	uint64 Seed = 0;
};

/**
 * Rythme propre à un mode (`modes.<id>.rhythm`, réglages d'Unreal) : une arène plus pleine, à progression égale. Le bloc peut
 * aussi porter les clés de vague qu'il remplace (budget_*, max_alive_*, break_time, elite_tail_share). Sans lui, tout est éteint.
 */
struct BESTSLAYER_API FBSWaveRhythm
{
	/** Budget de référence, celui du fichier sans le bloc : ce que valent l'XP et le butin d'une vague. */
	double PlainBase = 0.0;
	double PlainGrowth = 0.0;
	double PlainGrowthLate = 0.0;
	/** PV et dégâts des ennemis ordinaires × (référence / budget)^puissance. */
	double HealthPower = 0.0;
	double DamagePower = 0.0;
	/** PV des Élites : elles arrivent au milieu de la foule, plus à la fin de la vague. */
	double EliteHealth = 1.0;
	/** Sous cette part du plafond de vivants, les groupes sortent toutes les RefillInterval s. */
	double RefillBelow = 0.0;
	double RefillInterval = 0.0;
	/** File vide et TailCount ennemis au plus depuis TailSeconds s : la pause commence sans eux, ils restent dans l'arène. */
	int32 TailCount = 0;
	double TailSeconds = 0.0;
	/** Pause avant une vague qui apporte un nouvel ennemi (s) : le temps de lire sa leçon. */
	double LessonBreak = 0.0;
	/** Temps laissé au joueur quand il referme la forge (s). */
	double ForgeGrace = 0.0;
};

struct BESTSLAYER_API FBSWaveTables
{
	FString Difficulty;
	FString Map;
	FBSWaveMode Mode;

	double PrepTime = 5.0;
	double WaveDuration = 65.0;
	double BreakTime = 6.0;
	/** Pause à plusieurs ; bCoopBreak faux si le bloc manque. */
	bool bCoopBreak = false;
	double CoopBreakBase = 6.0;
	double CoopBreakHoldMax = 45.0;

	double BudgetBase = 12.0;
	double BudgetGrowth = 1.3;
	double BudgetGrowthLate = 0.0;
	int32 LateFromWave = 999;
	double HealthGrowth = 0.12;
	double HealthGrowthLate = 0.0;
	double DamageGrowth = 0.0;
	double EnemyHealthMult = 1.0;
	double EnemyDamageMult = 1.0;
	double CoopScalePerPlayer = 0.6;
	double CoopHealthPerPlayer = 0.0;
	double CoopSecondAffixPerPlayer = 0.0;

	int32 EliteFromWave = 3;
	/** Épreuve : chaque Élite est suivi d'un second, d'un autre type et d'un autre affixe. */
	bool bElitePairs = false;
	double EliteBase = 0.45;
	double EliteGrowth = 0.03;
	double EliteTailShare = 0.4;

	double MaxAliveStart = 6.0;
	double MaxAliveEnd = 30.0;
	double MaxAliveRampMinutes = 20.0;
	int32 MaxAliveCap = 60;
	FBSWaveRhythm Rhythm;

	int32 SpecialFromWave = 4;
	double SpecialChance = 0.25;
	int32 SpecialPity = 5;

	int32 GroupSizeMax = 4;
	double GroupInterval = 0.7;
	double GroupRadius = 1.4;
	int32 GroupAttempts = 6;
	double SpawnRingMin = 9.0;
	double SpawnRingMax = 22.0;
	double SpawnMinDistance = 8.0;
	double SpawnHazardDistance = 4.0;
	int32 SpawnAttempts = 25;
	double BossAddMinDistance = 0.0;
	int32 BossFrontAttempts = 10;
	double BossFrontHalfAngle = 0.42;
	double MarkerTime = 0.6;
	double MarkerEliteScale = 1.8;

	/** Test « sol libre » (BSWaveWorld). */
	double ClearanceRadius = 0.5;
	double ClearanceHeight = 1.8;
	double SpawnViewHeight = 1.5;
	double FreeProbeHeight = 0.5;
	double GroundTolerance = 0.15;
	double GroundMinNormalY = 0.98;

	/** > 0 : arène ronde (Radôme 12) ; sinon carré de demi-côté ArenaHalfSize. */
	double ArenaRadius = 0.0;
	double ArenaHalfSize = 27.0;
	double EscapeMargin = 4.0;
	double EscapeDelay = 2.0;

	bool bGroupSound = false;
	double GroupSoundMinGap = 0.6;
	double GroupSoundMergeRadius = 6.0;

	FBSWaveGateTuning Gates;
	FBSWavePortalTuning Portals;
	FBSWaveRiftTuning Rift;
	TArray<FVector2D> GatePoints;

	/** Tables triées par identifiant (ordre stable pour le hasard à graine). */
	TArray<FBSWaveValue> TypeCosts;
	TArray<FBSWaveValue> TypeWeights;
	TArray<FBSWaveValue> TypeMaxShare;
	TArray<FBSWaveValue> TypeUnlock;
	/** Types dont l'ordre d'arrivée change d'une partie à l'autre : chacun est garanti à la vague qui l'ouvre. Vide : aucun. */
	TArray<FString> Newcomers;
	TArray<FBSWaveSpecial> Specials;
	TArray<FString> Affixes;

	/** Types de enemies.json retirés parce que le jeu ne sait pas les faire apparaître (à journaliser une fois). */
	TArray<FString> MissingTypes;

	/** Vrai si les vagues arrivent par des portes fixes / par des portails tournants. */
	bool UsesGates() const { return Gates.bEnabled && GatePoints.Num() > 0; }
	bool UsesPortals() const { return Portals.bEnabled && GatePoints.Num() >= 2; }

	const FBSWaveSpecial* FindSpecial(const FString& Id) const;

	/**
	 * Construit les tables. Waves = arena_waves.json, Enemies = enemies.json, Maps = arena_maps.json (peut être vide).
	 * Faux, avec une erreur nommée, si un bloc indispensable manque (types, type_weights, modes).
	 */
	static bool Build(const FBSFlatJson& Waves, const FBSFlatJson& Enemies, const FBSFlatJson& Maps,
		const FBSWaveSelection& Selection, FBSWaveTables& Out, TArray<FString>& OutErrors);

	/** Difficultés proposées (`difficulties`, triées par identifiant). */
	static TArray<FString> DifficultyIds(const FBSFlatJson& Waves);

	/** Valeur d'Id dans une table ; Default si absent. */
	static double ValueOf(const TArray<FBSWaveValue>& Table, const FString& Id, double Default);
	static bool HasValue(const TArray<FBSWaveValue>& Table, const FString& Id);
	/** Identifiants des champs directs de l'objet Prefix, triés comme Godot. */
	static TArray<FString> ChildIds(const FBSFlatJson& Json, const FString& Prefix);
};
