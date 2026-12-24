#pragma once

#include "CoreMinimal.h"

/** Horloge de l'hôte vue par un invité (portage de net_clock.gd). */
class BESTSLAYER_API FBSNetClock
{
public:
	static constexpr double TickMs = 1000.0 / 60.0;
	/** Au-delà de cet écart (ticks), l'horloge saute au lieu de glisser. */
	static constexpr double SnapTicks = 30.0;

	void OnSnapshot(int64 ServerTick, int64 NowMs);
	bool IsSynced() const { return bSynced; }
	/** Tick de l'hôte estimé maintenant. */
	double ServerTick(int64 NowMs) const { return static_cast<double>(NowMs) / TickMs + (bSynced ? Offset : 0.0); }
	/** Tick affiché par l'interpolation. */
	double RenderTick(int64 NowMs, double DelayTicks) const { return ServerTick(NowMs) - DelayTicks; }
	void Reset() { bSynced = false; Offset = 0.0; }
	/** Avance qu'un invité garde pour que son entrée arrive à temps. */
	static int32 LeadTicks(double RttMs, double JitterMs);
	/** Facteur de vitesse du compte de ticks, 1 % par tick d'écart, borné. */
	static double DilationFor(double ErrorTicks, double MaxDilation);

private:
	double Offset = 0.0;
	bool bSynced = false;
};

/** Identifiants réseau 1 à 65 535, jamais 0, réutilisés le plus tard possible (portage de net_ids.gd). */
class BESTSLAYER_API FBSNetIds
{
public:
	static constexpr int32 MaxId = 65535;
	/** Nouvel identifiant, 0 si tous sont pris. */
	int32 Take();
	void Release(int32 Id);
	int32 InUse() const { return Count; }

private:
	TArray<uint8> Used;
	int32 Next = 1;
	int32 Count = 0;
};

/** États reçus d'une entité, affichés avec un petit retard et sans extrapolation (portage d'interpolation_buffer.gd). */
class BESTSLAYER_API FBSNetInterpolation
{
public:
	static constexpr int32 Keep = 4;
	/** Ajoute un état ; ignoré s'il n'est pas plus récent. */
	void Push(int64 Tick, const FVector& Pos, double Yaw);
	/**
	 * État au tick fractionnaire T ; faux si rien n'a été reçu. MaxStepM : au-delà de cette distance au sol par tick (m), c'est un saut
	 * voulu (relève, monstre ramené) : l'ancienne place tient jusqu'à la nouvelle, sans glisser entre les deux. 0 : jamais.
	 */
	bool Sample(double T, FVector& OutPos, double& OutYaw, double MaxStepM = 0.0) const;
	bool IsEmpty() const { return States.Num() == 0; }
	int64 LatestTick() const { return States.Num() > 0 ? States.Last().Tick : -1; }
	void Reset() { States.Reset(); }

private:
	struct FState
	{
		int64 Tick = 0;
		FVector Pos = FVector::ZeroVector;
		double Yaw = 0.0;
	};
	TArray<FState> States;
};

/** Positions passées des entités chez l'hôte, pour la compensation de latence bornée (portage de position_history.gd). */
class BESTSLAYER_API FBSNetPositionHistory
{
public:
	struct FEntry
	{
		int32 Id = 0;
		FVector Pos = FVector::ZeroVector;
	};

	explicit FBSNetPositionHistory(double RewindMaxMs = 250.0, int32 Hz = 60);
	/** Note les positions d'un tick (croissant ; un tick répété remplace). */
	void Record(int64 Tick, const TArray<FEntry>& Positions);
	/** Position d'une entité au tick vu de Now (ramené au plafond) ; faux si elle n'y était pas. */
	bool PositionOf(int32 Id, int64 Tick, int64 Now, FVector& Out) const;
	int32 Kept() const { return TicksKept; }
	int64 OldestAllowed(int64 Now) const { return Now - (TicksKept - 1); }

private:
	struct FFrame
	{
		int64 Tick = 0;
		TArray<FEntry> Positions;
	};
	int32 TicksKept = 0;
	TArray<FFrame> Frames;
};

/** Pertes simulées et reproductibles, uniformes ou en rafales (portage de loss_model.gd). */
class BESTSLAYER_API FBSNetLossModel
{
public:
	explicit FBSNetLossModel(double InLoss = 0.0, bool bInBursty = false, int32 InMin = 3, int32 InMax = 8, uint32 InSeed = 2211);
	/** Vrai si le message suivant est perdu. */
	bool NextLost();
	/** Chance d'ouvrir une rafale de Lo à Hi messages pour une perte moyenne donnée. */
	static double BurstStartChance(double MeanLoss, int32 Lo, int32 Hi);

	int32 Seen = 0;
	int32 Lost = 0;
	int32 Bursts = 0;

private:
	double NextUnit();

	double Loss = 0.0;
	bool bBursty = false;
	int32 BurstMin = 3;
	int32 BurstMax = 8;
	uint32 State = 2211;
	int32 BurstLeft = 0;
};

/** Repli du débit d'instantanés quand la pire perte ou le pire ping de la seconde dépasse les seuils. */
struct BESTSLAYER_API FBSNetSendRate
{
	int32 Hz = 20;
	int32 BadSeconds = 0;
	int32 GoodSeconds = 0;
	/** À appeler une fois par seconde. */
	void OnSecond(double WorstLoss, int32 WorstRttMs, const struct FBSNetConfig& Config);
};
