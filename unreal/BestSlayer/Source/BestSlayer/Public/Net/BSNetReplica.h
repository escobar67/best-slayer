#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetEvents.h"
#include "Net/BSNetProps.h"
#include "Net/BSNetSnapshot.h"
#include "Net/BSNetTime.h"

struct FBSNetConfig;

/** Ce que le moteur montre d'une partie en réseau chez un invité. Mètres, repère du protocole. */
class IBSNetReplicaView
{
public:
	virtual ~IBSNetReplicaView() = default;
	/** Entité ou décor à créer. bLive faux : image de reprise, sans son ni effet d'apparition. */
	virtual void SpawnReplica(int32 Id, const FBSNetEvent& Create, bool bLive) = 0;
	/** Entité à retirer (une victime en pleine animation de mort finit la sienne : bDying). */
	virtual void RemoveReplica(int32 Id, bool bDying) = 0;
	/** Une image complète arrive : ce qui durait (dangers au sol) est renvoyé par elle. */
	virtual void ImageStarts() {}
	/** Entité que l'image ne connaît plus : effacée sans effet de disparition, elle est partie pendant la coupure. */
	virtual void ForgetReplica(int32 Id) = 0;
	/** Killer : emplacement du joueur qui l'a tuée ; 0 : aucun. */
	virtual void KillReplica(int32 Id, int32 Killer, EBSNetKill How) = 0;
	/** Position et cap au tick d'affichage ; Vel nulle après un saut (pas de course d'animation). */
	virtual void PlaceReplica(int32 Id, const FVector& Pos, double Yaw, const FVector& Vel) = 0;
	/** PV (0 à 1) ou phase d'une entité ont changé. */
	virtual void UpdateReplica(int32 Id, float HpRatio, int32 State) = 0;
	virtual void MoveProp(const FBSNetPropState& State) = 0;
	virtual void PlaceHero(int32 Slot, const FVector& Pos, double Yaw, const FVector& Vel) = 0;
	/** PV, drapeaux et jauges d'un héros : tout de suite pour le sien, à l'heure d'affichage pour les autres. */
	virtual void UpdateHero(const FBSNetHeroState& State) = 0;
	/** Trame d'un autre joueur : sa réplique rejoue ses gestes, en présentation seulement. */
	virtual void PuppetFrame(int32 Slot, const FBSNetInputFrame& Frame) = 0;
	/** Geste d'un héros qui n'est ni prédit ici ni rejoué d'après ses trames. */
	virtual void HeroAct(int32 Slot, EBSNetHeroAct Act, const FBSNetValue& Arg) = 0;
	virtual void HeroLeft(int32 Slot) = 0;
	/** Coup décidé par l'hôte : chiffres, étincelles et sons locaux. Celui d'un autre joueur arrive avec son geste. */
	virtual void ShowHit(const FBSNetHit& Hit) = 0;
	/** Le reste : état de partie, effets, annonces, équipe, Débordement. */
	virtual void MatchEvent(const FBSNetEvent& Event, bool bLive) = 0;
};

/**
 * Invité : tient les répliques d'après les instantanés et les événements de l'hôte (portage de replica_world.gd).
 * N'invente rien : pas d'extrapolation, pas de dégâts, un instantané plus vieux que le dernier est jeté.
 */
class BESTSLAYER_API FBSNetReplica
{
public:
	struct FCounters
	{
		int32 Snapshots = 0;
		int32 Old = 0;
		int32 Bad = 0;
		int32 BadEvents = 0;
		int32 HashOk = 0;
		int32 HashDiff = 0;
		int32 HashSkipped = 0;
		int32 Resyncs = 0;
		int32 Images = 0;
		int32 Stalls = 0;
		int32 StallTicks = 0;
	};

	static constexpr int32 PuppetQueueMax = 32;

	FBSNetReplica(const FBSNetConfig& InConfig, IBSNetReplicaView& InView, bool bInPvp);

	/** Héros de la partie ; Predicted : emplacement du joueur local prédit (−1 : aucun). */
	void SetHeroes(const TArray<int32>& Slots, int32 Predicted);
	/** Instantané reçu ; vrai s'il est appliqué. */
	bool OnSnapshot(const TArray<uint8>& Bytes, int64 NowMs);
	/** Lot fiable reçu ; faux s'il est illisible. Une image complète garde ce qu'elle confirme et remplace le reste. */
	bool OnBatch(const TArray<uint8>& Bytes);
	/** À chaque tick : place les répliques au tick d'affichage. */
	void Advance(float DeltaSeconds, int64 NowMs);
	/** Vrai une fois quand l'état diverge depuis plusieurs empreintes : demander une image complète. */
	bool TakeResyncRequest();
	/** Oublie tout (fin de partie). */
	void Reset();

	int64 LastTick() const { return SnapshotTick; }
	bool Has(int32 Id) const { return Find(Id) != nullptr; }
	int32 Count() const { return Entities.Num(); }
	double DelayTicks() const { return Delay; }
	const FBSNetClock& Clock() const { return HostClock; }
	FCounters Counters;

private:
	struct FEntity
	{
		int32 Id = 0;
		bool bEnemy = false;
		bool bProp = false;
		bool bDead = false;
		/** Tué par un autre joueur : il bouge encore jusqu'à ce que le geste se voie. */
		bool bFalling = false;
		/** L'hôte l'a déjà retiré : il part dès que sa mort s'est vue. */
		bool bGoneDue = false;
		int32 HpQ = 65535;
		int32 State = -1;
		/** Événement de création (ou dernière version d'une orbe renvoyée) : dit si une image parle de la même entité. */
		FBSNetEvent Create;
		bool bPlaced = false;
		FVector Shown = FVector::ZeroVector;
		FBSNetInterpolation Buffer;
	};
	struct FQueued
	{
		int64 Tick = 0;
		FBSNetInputFrame Frame;
	};
	struct FDatedState
	{
		int64 Tick = 0;
		FBSNetHeroState State;
	};
	/** Coup, mort ou sauvetage par la cape d'un autre joueur, en attente de l'heure d'affichage. */
	struct FLate
	{
		int64 Tick = 0;
		bool bKill = false;
		/** Entité visée. */
		int32 Id = 0;
		FBSNetHit Hit;
		int32 Killer = 0;
		/** Emplacement du héros que sa cape sauve ; 0 : un coup ou une mort. */
		int32 Saved = 0;
		EBSNetKill How = EBSNetKill::Hit;
	};
	struct FHero
	{
		int32 Slot = 0;
		bool bPuppet = false;
		bool bPlaced = false;
		bool bStarved = false;
		FVector Shown = FVector::ZeroVector;
		FBSNetInterpolation Buffer;
		TArray<FQueued> Frames;
		/** États reçus, pas encore montrés ; Latest : le dernier montré. */
		TArray<FDatedState> States;
		FBSNetHeroState Latest;
		bool bKnown = false;
		/** Sa jauge s'est vidée avant que la trame de son ultime n'arrive : elle lui est due jusqu'à ce tick. */
		int64 UltDue = -1;
		int64 UltAt = -1000;
	};

	const FEntity* Find(int32 Id) const;
	FEntity* Find(int32 Id);
	FHero* FindHero(int32 Slot);
	void Apply(const FBSNetEvent& E, uint32 Tick, bool bLive);
	/** Image complète : retire ce qu'elle ne confirme pas. */
	void SortOut(const TArray<FBSNetEvent>& Events);
	void QueueFrames(const FBSNetEvent& E);
	/** Trames et états d'un autre joueur jusqu'au tick T, dans l'ordre où l'hôte les a vécus. */
	void PlayHero(FHero& H, double T);
	void PlayFrames(FHero& H, double Until);
	void ShowState(FHero& H, const FDatedState& Next);
	/** Joueur (emplacement) dont les gestes se voient en retard. */
	bool IsLate(int32 Slot);
	/** Montre les coups et les morts en attente jusqu'au tick T ; OnlyId : seulement ceux de cette entité, sans attendre. */
	void ShowLate(double T, int32 OnlyId = 0);
	void CompareHash();
	void NotePeriod(int64 Gap);
	FVector VelocityFrom(bool bPlaced, const FVector& Before, const FVector& Now, float DeltaSeconds, float SnapM) const;

	const FBSNetConfig& Config;
	IBSNetReplicaView& View;
	bool bPvp;
	/** Délai d'affichage (ticks) et celui qu'il rejoint en douceur : une foule qui saute d'un pas se verrait. */
	double Delay;
	double DelayGoal;
	FBSNetClock HostClock;
	TArray<FEntity> Entities;
	TArray<FHero> Heroes;
	TArray<FLate> Late;
	int32 PredictedSlot = -1;
	int64 SnapshotTick = -1;
	int64 EventTick = -1;
	bool bHashPending = false;
	int64 HashTick = 0;
	uint32 HashValue = 0;
	int32 DiffStreak = 0;
	bool bResync = false;
	TArray<int64> Gaps;
};
