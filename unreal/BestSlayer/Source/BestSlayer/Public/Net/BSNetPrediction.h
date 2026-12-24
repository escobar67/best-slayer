#pragma once

#include "CoreMinimal.h"

/** Accusé de l'hôte pour le héros prédit d'un invité (38 octets) : l'état du héros après le dernier tick d'entrée appliqué. */
struct BESTSLAYER_API FBSNetAck
{
	/** Drapeaux : au sol, à terre, percée qui a touché, protégé par le dernier coup reçu. */
	enum : int32 { Floor = 1, DeadHero = 2, Connected = 4, Shielded = 8 };
	/** Un octet de plus quand l'arme est chaude. */
	static constexpr int32 Bytes = 38;
	/** Bits hauts des drapeaux : numéro du dernier étourdissement (FBSNetHurtTeller). */
	static constexpr int32 HitShift = 4;
	static constexpr int32 HitCount = 16;

	uint32 Tick = 0;
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	/** Ticks d'étourdissement restants. */
	int32 Stagger = 0;
	int32 Flags = 0;
	/** Trames de l'invité en attente chez l'hôte (moyenne). */
	double Depth = 0.0;
	/** Ticks sans trame depuis l'accusé précédent. */
	int32 Starved = 0;
	/** Coup du combo (−1 : aucun). */
	int32 Combo = -1;
	/** Recharges, blocage et préparation de l'ultime, en ticks (préparation −1 : aucune). */
	int32 DashCd = 0;
	int32 SkillCd = 0;
	int32 Lock = 0;
	int32 UltWindup = -1;
	/** Crans de chaleur de la Frappe au rebond : l'hôte voit les esquives lues et les coups qui touchent vraiment. */
	int32 Heat = 0;

	int32 HitSerial() const { return (Flags >> HitShift) % HitCount; }
	void SetHitSerial(int32 Serial) { Flags |= (Serial % HitCount) << HitShift; }

	TArray<uint8> Encode() const;
	/** Faux si la taille est fausse ou une valeur n'est pas finie. */
	bool Decode(const TArray<uint8>& InBytes);
};

/** Pas simulé par le héros prédit, à noter à chaque tick. */
struct BESTSLAYER_API FBSNetPredictedStep
{
	uint32 Tick = 0;
	/** Position et vitesse à la fin du pas, vitesse demandée au déplacement. */
	FVector Pos = FVector::ZeroVector;
	FVector VelIn = FVector::ZeroVector;
	FVector VelOut = FVector::ZeroVector;
	/** Déplacements hors glissement (pas d'un kit), avant et après lui. */
	FVector Pre = FVector::ZeroVector;
	FVector Post = FVector::ZeroVector;
	int32 Combo = -1;
	int32 DashCd = 0;
	int32 SkillCd = 0;
	int32 Lock = 0;
	int32 Heat = 0;
	/** Fois où l'arme s'était vidée à ce tick (FBSHeroReflex::HeatSpills). */
	int32 HeatSpills = 0;
	/** Préparation de l'ultime (−1 : aucune, −2 : recalé, ne plus comparer). */
	int32 UltWindup = -1;
};

/** Corps qui rejoue les pas contre le décor (mêmes collisions que le héros). Sans lui, le rejeu est libre. */
class IBSNetGhostBody
{
public:
	virtual ~IBSNetGhostBody() = default;
	/** Pose le corps au point confirmé. */
	virtual void Place(const FVector& Pos, bool bOnFloor) = 0;
	/** Un pas : Pre contre les murs, glissement à VelIn pendant Dt, puis Post. Met à jour position, vitesse et sol. */
	virtual void Step(const FVector& Pre, const FVector& VelIn, const FVector& Post, float Dt, FVector& Pos, FVector& Vel, bool& bOnFloor) = 0;
};

/** Ce que le héros doit appliquer après un accusé. */
struct BESTSLAYER_API FBSNetCorrection
{
	/** Faux : rien à changer. */
	bool bApply = false;
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	/** Écart au tick confirmé et déplacement imposé au héros. */
	FVector Error = FVector::ZeroVector;
	FVector Move = FVector::ZeroVector;
	int32 Stagger = 0;
	int32 Replayed = 0;
	/** Vrai : poser d'un coup ; faux : gommer l'écart à l'image. */
	bool bSnap = false;
	/** Le rejeu a suivi la vitesse verticale de l'hôte : le héros la reprend. */
	bool bCarried = false;
};

/**
 * Prédiction du héros local d'un invité (portage de prediction.gd, ADR-0015 point 6). L'hôte garde l'autorité : la
 * prédiction ne touche qu'au mouvement et au rythme des gestes, jamais aux dégâts. Mètres, repère du protocole.
 */
class BESTSLAYER_API FBSNetPrediction
{
public:
	/** Compteurs du journal réseau. */
	struct FCounters
	{
		int32 Acks = 0;
		int32 Unmatched = 0;
		int32 Aligned = 0;
		int32 Replays = 0;
		int32 Smooth = 0;
		int32 Snaps = 0;
		int32 Knockbacks = 0;
		int32 Starved = 0;
		int32 ErrorCount = 0;
		double ErrorSum = 0.0;
		double ErrorMax = 0.0;
	};

	static constexpr double Dt = 1.0 / 60.0;
	/** Décélération d'un recul (m/s², GDD Combat F5). */
	static constexpr double KnockbackDecel = 30.0;
	/** Écart de vitesse verticale (m/s) au-delà duquel le rejeu suit l'élan de l'hôte jusqu'au sol. */
	static constexpr double VerticalCarryMin = 1.0;
	static constexpr int32 HistoryMax = 120;

	// net.json > prediction_*
	double DeadzoneM = 0.01;
	double SmoothMaxM = 0.5;
	double KnockbackSmoothMaxM = 3.0;
	double BufferTarget = 2.0;
	double DilationGain = 4.0;
	double DilationMax = 0.05;
	/** Gravité et freinages (m/s²) du héros, posés par lui à chaque accusé. */
	double Gravity = 0.0;
	double LockDecelFloor = 0.0;
	double LockDecelAir = 0.0;
	/** Corps de rejeu (nul : rejeu libre). */
	IBSNetGhostBody* Ghost = nullptr;
	/** Facteur du compte de ticks de l'invité (1 ± DilationMax), jamais du temps du jeu. */
	double Dilation = 1.0;
	FCounters Counters;

	void Record(const FBSNetPredictedStep& Step);
	/** Applique un accusé ; Current : position actuelle du héros. */
	FBSNetCorrection Reconcile(const FBSNetAck& Ack, const FVector& Current);
	/** Pas noté au tick (nul : inconnu), pour comparer combo et recharges à l'hôte. */
	const FBSNetPredictedStep* StepAt(uint32 Tick) const;
	/** Après un recalage au tick : décale tout ce qui a été noté depuis, pour ne pas recaler deux fois. */
	void ShiftDiscrete(uint32 Tick, int32 ComboDelta, int32 ComboLen, int32 DashDelta, int32 SkillDelta, int32 LockDelta, int32 HeatDelta = 0, int32 HeatMax = 0);
	/** Après un ultime recalé : l'historique depuis ce tick ne le compare plus. */
	void MarkUlt(uint32 Tick);
	/** Règle Dilation d'après la profondeur du tampon chez l'hôte. */
	double OnDepth(double Depth, int32 Starved);
	bool IsAligned() const { return bAligned; }
	int32 Pending() const { return History.Num(); }
	double MeanError() const { return Counters.ErrorSum / static_cast<double>(FMath::Max(Counters.ErrorCount, 1)); }
	/** Écart visuel restant après un tick (sous 1 mm : 0). */
	static FVector DecayOffset(const FVector& Offset, double Keep);

private:
	TArray<FBSNetPredictedStep> History;
	bool bAligned = false;
	bool bLastDead = false;
};
