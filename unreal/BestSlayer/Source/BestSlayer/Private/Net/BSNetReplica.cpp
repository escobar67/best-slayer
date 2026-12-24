#include "Net/BSNetReplica.h"
#include "Net/BSNetConfig.h"
#include "Net/BSNetPvp.h"
#include "Net/BSNetWire.h"

namespace BSNetReplicaSort
{
	/** Vitesse à laquelle le délai d'affichage suit la cadence des instantanés. */
	constexpr double DelayTicksPerS = 6.0;

	/** Même entité ? Un identifiant peut resservir après 65 535 créations. */
	bool Same(const FBSNetEvent& Known, const FBSNetEvent& Sent)
	{
		if (Known.Type != Sent.Type)
		{
			return false;
		}
		if (Known.Type == EBSNetEvent::Enemy)
		{
			return Known.IntAt(1) == Sent.IntAt(1) && Known.IntAt(4) == Sent.IntAt(4) && Known.TextAt(5) == Sent.TextAt(5) && Known.TextAt(6) == Sent.TextAt(6);
		}
		return Known.Type != EBSNetEvent::Shot || Known.IntAt(7) == Sent.IntAt(7);   // orbe renvoyée pendant la coupure
	}
}

FBSNetReplica::FBSNetReplica(const FBSNetConfig& InConfig, IBSNetReplicaView& InView, bool bInPvp)
	: Config(InConfig)
	, View(InView)
	, bPvp(bInPvp)
	, Delay((bInPvp ? FBSNetPvpRewind::InterpMs(InConfig, 0) : static_cast<double>(InConfig.InterpDelayMs)) / FBSNetClock::TickMs)
	, DelayGoal(Delay)
{
}

const FBSNetReplica::FEntity* FBSNetReplica::Find(int32 Id) const
{
	for (const FEntity& E : Entities)
	{
		if (E.Id == Id)
		{
			return &E;
		}
	}
	return nullptr;
}

FBSNetReplica::FEntity* FBSNetReplica::Find(int32 Id)
{
	for (FEntity& E : Entities)
	{
		if (E.Id == Id)
		{
			return &E;
		}
	}
	return nullptr;
}

FBSNetReplica::FHero* FBSNetReplica::FindHero(int32 Slot)
{
	for (FHero& H : Heroes)
	{
		if (H.Slot == Slot)
		{
			return &H;
		}
	}
	return nullptr;
}

void FBSNetReplica::SetHeroes(const TArray<int32>& Slots, int32 Predicted)
{
	Heroes.Reset();
	PredictedSlot = Predicted;
	for (const int32 Slot : Slots)
	{
		FHero H;
		H.Slot = Slot;
		Heroes.Add(H);
	}
}

void FBSNetReplica::Reset()
{
	Entities.Reset();
	Heroes.Reset();
	Gaps.Reset();
	HostClock.Reset();
	SnapshotTick = -1;
	EventTick = -1;
	bHashPending = false;
	DiffStreak = 0;
	bResync = false;
}

void FBSNetReplica::NotePeriod(int64 Gap)
{
	if (Gap <= 0 || Gap > 60)
	{
		return;
	}
	Gaps.Add(Gap);
	if (Gaps.Num() > 8)
	{
		Gaps.RemoveAt(0);
	}
	int64 Shortest = Gaps[0];   // une perte allonge un écart, jamais le plus petit : c'est la période
	for (const int64 G : Gaps)
	{
		Shortest = G < Shortest ? G : Shortest;
	}
	DelayGoal = FMath::Max(static_cast<double>(bPvp ? Config.PvpInterpDelayMs : Config.InterpDelayMs) / FBSNetClock::TickMs, 2.0 * static_cast<double>(Shortest));
}

bool FBSNetReplica::OnSnapshot(const TArray<uint8>& Bytes, int64 NowMs)
{
	FBSNetSnapshot Snap;
	if (!BSNetSnapshotCodec::Decode(Bytes, Config.BoundsMin, Config.BoundsMax, Snap))
	{
		++Counters.Bad;
		return false;
	}
	const int64 Tick = Snap.Tick;
	if (Tick <= SnapshotTick)
	{
		++Counters.Old;
		return false;
	}
	if (SnapshotTick >= 0)
	{
		NotePeriod(Tick - SnapshotTick);
	}
	SnapshotTick = Tick;
	++Counters.Snapshots;
	HostClock.OnSnapshot(Tick, NowMs);
	for (const FBSNetHeroState& S : Snap.Heroes)
	{
		if (FHero* H = FindHero(S.Slot))
		{
			H->Buffer.Push(Tick, S.Pos, S.Yaw);
			View.UpdateHero(S);
		}
	}
	for (const FBSNetEntityState& S : Snap.Entities)
	{
		FEntity* E = Find(S.Id);
		if (!E || !E->bEnemy || E->bDead)
		{
			continue;
		}
		E->Buffer.Push(Tick, S.Pos, S.Yaw);
		if (E->HpQ != S.HpQ || E->State != S.State)
		{
			E->HpQ = S.HpQ;
			E->State = S.State;
			View.UpdateReplica(S.Id, S.HpRatio, S.State);
		}
	}
	if (Snap.bHasHash)
	{
		bHashPending = true;
		HashTick = Tick;
		HashValue = Snap.Hash;
		CompareHash();
	}
	return true;
}

void FBSNetReplica::CompareHash()
{
	if (!bHashPending || EventTick < HashTick)
	{
		return;   // événements du même tick pas encore là : canaux séparés, ordre non garanti
	}
	bHashPending = false;
	if (EventTick > HashTick)
	{
		++Counters.HashSkipped;
		return;
	}
	TArray<FBSNetEntityState> Alive;
	for (const FEntity& E : Entities)
	{
		if (E.bEnemy && !E.bDead)
		{
			FBSNetEntityState S;
			S.Id = E.Id;
			S.HpRatio = static_cast<float>(E.HpQ) / 65535.f;
			Alive.Add(S);
		}
	}
	if (BSNetSnapshotCodec::HashOf(Alive) == HashValue)
	{
		++Counters.HashOk;
		DiffStreak = 0;
		return;
	}
	++Counters.HashDiff;
	if (++DiffStreak >= Config.HashResyncAfter && Config.HashResyncAfter > 0)
	{
		DiffStreak = 0;
		bResync = true;
		++Counters.Resyncs;
	}
}

bool FBSNetReplica::TakeResyncRequest()
{
	const bool bAsk = bResync;
	bResync = false;
	return bAsk;
}

bool FBSNetReplica::OnBatch(const TArray<uint8>& Bytes)
{
	FBSNetBatch Batch;
	int32 Rejected = 0;
	if (!BSNetEvents::DecodeBatch(Bytes, Config.BoundsMin, Config.BoundsMax, Batch, Rejected))
	{
		++Counters.BadEvents;
		return false;
	}
	Counters.BadEvents += Rejected;
	if (Batch.bImage)
	{
		++Counters.Images;
		DiffStreak = 0;
		View.ImageStarts();
		SortOut(Batch.Events);
	}
	for (const FBSNetEvent& E : Batch.Events)
	{
		Apply(E, Batch.Tick, !Batch.bImage);
	}
	for (const FBSNetHit& Hit : Batch.Hits)
	{
		View.ShowHit(Hit);
	}
	EventTick = static_cast<int64>(Batch.Tick) > EventTick ? static_cast<int64>(Batch.Tick) : EventTick;
	CompareHash();
	return true;
}

void FBSNetReplica::SortOut(const TArray<FBSNetEvent>& Events)
{
	for (int32 I = Entities.Num() - 1; I >= 0; --I)
	{
		const FEntity& E = Entities[I];
		const int32 Id = E.Id;
		if (E.bDead)
		{
			Entities.RemoveAt(I);
			View.RemoveReplica(Id, true);   // sa mort finit de se jouer
			continue;
		}
		bool bStays = false;
		for (const FBSNetEvent& Sent : Events)
		{
			bStays = bStays || (Sent.Fields.Num() > 0 && Sent.IntAt(0) == Id && BSNetReplicaSort::Same(E.Create, Sent));
		}
		if (!bStays)
		{
			Entities.RemoveAt(I);
			View.ForgetReplica(Id);
		}
	}
}

void FBSNetReplica::Apply(const FBSNetEvent& E, uint32 Tick, bool bLive)
{
	switch (E.Type)
	{
	case EBSNetEvent::Enemy:
	case EBSNetEvent::Shot:
	case EBSNetEvent::Gem:
	case EBSNetEvent::Loot:
	case EBSNetEvent::Hazard:
	case EBSNetEvent::Egg:
	case EBSNetEvent::Marker:
	case EBSNetEvent::Poi:
	case EBSNetEvent::Deco:
	{
		const int32 Id = E.IntAt(0);
		FEntity* Known = Find(Id);
		if (!Known)
		{
			FEntity N;
			N.Id = Id;
			N.bEnemy = E.Type == EBSNetEvent::Enemy;
			N.bProp = E.Type == EBSNetEvent::Deco;
			N.Create = E;
			Entities.Add(N);
		}
		else if (E.Type != EBSNetEvent::Marker && (E.Type != EBSNetEvent::Shot || !bLive))
		{
			return;   // seuls une orbe renvoyée et une stèle qui progresse se renvoient ; l'orbe d'une image est déjà la bonne
		}
		else
		{
			Known->Create = E;
		}
		View.SpawnReplica(Id, E, bLive);
		return;
	}
	case EBSNetEvent::Gone:
		for (int32 I = 0; I < Entities.Num(); ++I)
		{
			if (Entities[I].Id == E.IntAt(0))
			{
				const bool bDying = Entities[I].bDead;
				Entities.RemoveAt(I);
				View.RemoveReplica(E.IntAt(0), bDying);
				return;
			}
		}
		return;
	case EBSNetEvent::Kill:
		if (FEntity* Victim = Find(E.IntAt(0)))
		{
			if (Victim->bEnemy && !Victim->bDead)
			{
				Victim->bDead = true;
				View.KillReplica(Victim->Id, E.IntAt(1), static_cast<EBSNetKill>(E.IntAt(2)));
			}
		}
		return;
	case EBSNetEvent::DecoMoves:
	{
		TArray<FBSNetPropState> Moves;
		if (!BSNetProps::Unpack(E.Fields[0].X, Config.BoundsMin, Config.BoundsMax, Moves))
		{
			++Counters.BadEvents;
			return;
		}
		for (const FBSNetPropState& M : Moves)
		{
			const FEntity* Prop = Find(M.Id);
			if (Prop && Prop->bProp)
			{
				View.MoveProp(M);
			}
		}
		return;
	}
	case EBSNetEvent::Frames:
		QueueFrames(E);
		return;
	case EBSNetEvent::Hero:
	{
		const int32 Slot = E.IntAt(0);
		const EBSNetHeroAct Act = static_cast<EBSNetHeroAct>(E.IntAt(1));
		if (Act == EBSNetHeroAct::Left)
		{
			for (int32 I = 0; I < Heroes.Num(); ++I)
			{
				if (Heroes[I].Slot == Slot)
				{
					Heroes.RemoveAt(I);
					View.HeroLeft(Slot);
					return;
				}
			}
			return;
		}
		const FHero* H = FindHero(Slot);
		if (H && (Act == EBSNetHeroAct::Transform || (Slot != PredictedSlot && !H->bPuppet)))
		{
			View.HeroAct(Slot, Act, E.Fields[2]);
		}
		return;
	}
	default:
		View.MatchEvent(E, bLive);
		return;
	}
}

void FBSNetReplica::QueueFrames(const FBSNetEvent& E)
{
	FHero* H = FindHero(E.IntAt(0));
	TArray<FBSNetInputFrame> Read;
	if (!H || H->Slot == PredictedSlot || !BSNetInputCodec::Decode(E.Fields[2].X, Read))
	{
		return;
	}
	H->bPuppet = true;
	const int64 Newest = H->Frames.Num() > 0 ? H->Frames.Last().Tick : -1;
	const int64 LastFrame = static_cast<uint32>(E.IntAt(1));
	for (int32 I = 0; I < Read.Num(); ++I)
	{
		FQueued Q;
		Q.Tick = LastFrame - (Read.Num() - 1 - I);
		Q.Frame = Read[I];
		if (Q.Tick > Newest)
		{
			H->Frames.Add(Q);
		}
	}
	while (H->Frames.Num() > PuppetQueueMax)
	{
		H->Frames.RemoveAt(0);
	}
}

FVector FBSNetReplica::VelocityFrom(bool bPlaced, const FVector& Before, const FVector& Now, float DeltaSeconds) const
{
	const FVector Step = Now - Before;
	return bPlaced && Step.Size() < static_cast<double>(Config.ReplicaSnapM)
		? Step * (1.0 / FMath::Max(static_cast<double>(DeltaSeconds), 0.0001)) : FVector::ZeroVector;
}

void FBSNetReplica::Advance(float DeltaSeconds, int64 NowMs)
{
	if (!HostClock.IsSynced())
	{
		return;
	}
	// Six ticks par seconde : le temps montré ralentit d'un dixième, sans reculer ni sauter
	const double Step = BSNetReplicaSort::DelayTicksPerS * static_cast<double>(FMath::Max(DeltaSeconds, 0.f));
	Delay += FMath::Clamp(DelayGoal - Delay, -Step, Step);
	const double T = HostClock.RenderTick(NowMs, Delay);
	FVector Pos = FVector::ZeroVector;
	double Yaw = 0.0;
	for (FHero& H : Heroes)
	{
		if (H.Slot == PredictedSlot)
		{
			continue;   // il se déplace lui-même, l'accusé de l'hôte le corrige
		}
		const bool bStarved = !H.Buffer.IsEmpty() && T > static_cast<double>(H.Buffer.LatestTick());
		Counters.StallTicks += bStarved ? 1 : 0;
		Counters.Stalls += bStarved && !H.bStarved ? 1 : 0;
		H.bStarved = bStarved;
		if (H.Buffer.Sample(T, Pos, Yaw))
		{
			const FVector Vel = VelocityFrom(H.bPlaced, H.Shown, Pos, DeltaSeconds);
			H.Shown = Pos;
			H.bPlaced = true;
			View.PlaceHero(H.Slot, Pos, Yaw, Vel);
		}
		while (H.Frames.Num() > 0 && static_cast<double>(H.Frames[0].Tick) <= T)
		{
			View.PuppetFrame(H.Slot, H.Frames[0].Frame);
			H.Frames.RemoveAt(0);
		}
	}
	for (FEntity& E : Entities)
	{
		if (E.bEnemy && !E.bDead && E.Buffer.Sample(T, Pos, Yaw))
		{
			const FVector Vel = VelocityFrom(E.bPlaced, E.Shown, Pos, DeltaSeconds);
			E.Shown = Pos;
			E.bPlaced = true;
			View.PlaceReplica(E.Id, Pos, Yaw, Vel);
		}
	}
}
