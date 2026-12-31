#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetEvents.h"
#include "Net/BSNetPlaces.h"
#include "Net/BSNetProps.h"
#include "Net/BSNetSnapshot.h"
#include "Net/BSNetTime.h"

struct FBSNetConfig;
class FBSNetReader;
class FBSNetWriter;

/** Marques d'un héros posées sur un ennemi, montrées au seul joueur qui les pose (portage de mark_mirror.gd). */
struct BESTSLAYER_API FBSNetMark
{
	int32 Id = 0;
	int32 Count = 0;
	int32 Limit = 0;
	int32 Burst = 0;
	bool operator==(const FBSNetMark& O) const { return Id == O.Id && Count == O.Count && Limit == O.Limit && Burst == O.Burst; }
};

namespace BSNetMarks
{
	constexpr int32 MaxEntries = 256;
	constexpr int32 MaxMarks = 32;
	/** Changements de Before à After ; une marque disparue revient avec Count 0. */
	BESTSLAYER_API TArray<FBSNetMark> Diff(const TArray<FBSNetMark>& Before, const TArray<FBSNetMark>& After);
	BESTSLAYER_API void Write(FBSNetWriter& W, const TArray<FBSNetMark>& Marks);
	/** Faux si le nombre, un identifiant ou une marque est hors bornes. */
	BESTSLAYER_API bool Read(FBSNetReader& R, TArray<FBSNetMark>& Out);
}

/** Ce que l'hôte envoie à un tick d'instantané. */
struct BESTSLAYER_API FBSNetFrameOut
{
	FBSNetBatch Batch;
	TArray<uint8> Snapshot;
	bool HasBatch() const { return Batch.Events.Num() > 0 || Batch.Hits.Num() > 0; }
};

/**
 * Hôte : tient la liste des entités répliquées, leurs changements et les coups, et fabrique à chaque instantané UN lot
 * fiable et UN datagramme (portage de host_replicator.gd). Ne connaît aucun acteur : l'adaptateur du moteur
 * (UBSNetHostWorld) lui dit ce qui apparaît, change et meurt.
 */
class BESTSLAYER_API FBSNetReplicator
{
public:
	static constexpr int32 HashEvery = 60;
	static constexpr int32 StatusEvery = 30;

	explicit FBSNetReplicator(const FBSNetConfig& Config);

	/**
	 * Annonce une entité. Create est son événement de création ; son champ 0 (identifiant) est posé ici.
	 * Renvoie l'identifiant, 0 si l'événement est invalide ou s'il n'y a plus d'identifiant.
	 */
	int32 Announce(FBSNetEvent Create);
	/** Annonce un changement en renvoyant la création avec l'état présent (orbe renvoyée, stèle qui progresse). */
	void Reannounce(int32 Id, FBSNetEvent Create);
	/** Remplace la description gardée pour la reprise d'un invité, sans rien envoyer (position, âge, PV). */
	void Refresh(int32 Id, FBSNetEvent Create);
	/** L'entité quitte la partie. */
	/** bTaken : butin ramassé, à montrer comme tel ; sinon il s'efface. */
	void Remove(int32 Id, bool bTaken = false);
	/** Mort d'un ennemi, annoncée une seule fois. Killer : référence (−emplacement d'un héros, 0 personne). */
	void Kill(int32 Id, int32 Killer, EBSNetKill How);
	/** État d'attaque d'un boss, envoyé seulement s'il change ou si la durée de préparation vient d'être mesurée. */
	void SetBoss(int32 Id, int32 State, const FString& Attack, float Windup);
	/** Décor de boss qui bouge. */
	void MoveProp(const FBSNetPropState& State);
	/** Geste d'un héros, effet de boss, événement de partie : envoyés tels quels au prochain lot. */
	void Push(const FBSNetEvent& Event);
	/** Effets en cours qui durent (dangers au sol) : joints aux images de reprise, jamais aux lots. */
	void SetLasting(const TArray<FBSNetEvent>& Events) { Lasting = Events; }
	void AddHit(const FBSNetHit& Hit);
	/** Trame qu'un héros vient d'appliquer : les autres invités rejoueront ses gestes. */
	void NoteFrame(int32 Slot, const FBSNetInputFrame& Frame);
	/** État de la partie (FBSNetStatus::Values, puis le nom de la vague spéciale), envoyé s'il change ou toutes les 30 trames. */
	void SetStatus(const TArray<int32>& Values, const FString& Special);
	/** Héros à terre et équipe : listes complètes, envoyées si elles changent. */
	void SetDowns(const FBSNetEvent& Downs);
	void SetTeam(const FBSNetEvent& Team);
	/** Lieux à rejoindre et leur temps restant, à chaque tick : la liste part quand elle change (FBSNetPlaceFeed). */
	void SetPlaces(uint32 Tick, const TArray<FBSNetPlace>& Places);
	/** État du Débordement (BSNetPvpMirror), PvpStateHz fois par seconde au plus et seulement si Key change. */
	void SetPvp(uint32 Tick, const TArray<uint8>& Bytes, const TArray<uint8>& Key, bool bFinished);
	/** Faux : trop tôt pour un nouvel état, inutile de le préparer. */
	bool IsPvpDue(uint32 Tick) const { return static_cast<int64>(Tick) - PvpTick >= PvpPeriod; }

	/** Lot et instantané du tick. Bosses d'abord : jamais coupés. Vide les listes en attente. */
	FBSNetFrameOut Build(uint32 Tick, const TArray<FBSNetHeroState>& Heroes, const TArray<FBSNetEntityState>& Entities);
	/** Image complète pour un invité qui revient : ne change rien aux envois des autres. */
	FBSNetBatch FullImage(uint32 Tick) const;

	bool IsAlive(int32 Id) const;
	int32 Tracked() const { return Entries.Num(); }
	/** Mesures : coups et entités laissés de côté. */
	int32 DroppedHits = 0;
	/** Événements refusés parce que mal formés : toujours un défaut de l'hôte. Le dernier : son type et son premier texte. */
	int32 DroppedEvents = 0;
	int32 DroppedType = 0;
	FString DroppedName;
	int32 CutEntities = 0;

private:
	/** L'événement partirait-il ? Sinon il est compté. */
	bool Check(const FBSNetEvent& Event);
	struct FEntry
	{
		int32 Id = 0;
		FBSNetEvent Create;
		bool bDead = false;
		bool bHasBoss = false;
		FBSNetEvent Boss;
		FBSNetPropState Prop;
		bool bHasProp = false;
	};
	struct FSlotFrames
	{
		int32 Slot = 0;
		TArray<FBSNetInputFrame> Frames;
	};

	FEntry* Find(int32 Id);
	const FEntry* Find(int32 Id) const;
	void DrainHits(TArray<FBSNetHit>& Out);
	void FlushFrames(uint32 Tick);

	FVector Lo = FVector(0.0, 0.0, 0.0);
	FVector Hi = FVector(0.0, 0.0, 0.0);
	int32 MaxHits;
	int32 PvpPeriod;
	FBSNetIds Ids;
	TArray<FEntry> Entries;
	TArray<FBSNetEvent> Pending;
	TArray<FBSNetEvent> Lasting;
	TArray<uint8> PropMoves;
	/** Coups en attente par frappeur (0 à 7). */
	TArray<FBSNetHit> Hits[8];
	TArray<FSlotFrames> Frames;
	TArray<int32> HeroSlots;
	TArray<int32> StatusValues;
	FString StatusSpecial;
	int64 StatusTick = -1000;
	bool bStatusDirty = false;
	FBSNetEvent DownsEvent;
	FBSNetEvent TeamEvent;
	/** Lieux de ce tick, à jour pour un joueur qui revient. */
	FBSNetEvent PlacesEvent;
	FBSNetPlaceFeed PlaceFeed;
	TArray<uint8> DownsKey;
	TArray<uint8> TeamKey;
	int64 DownsTick = -1000;
	bool bDownsDirty = false;
	TArray<uint8> PvpBytes;
	TArray<uint8> PvpKey;
	int64 PvpTick = -1000;
};
