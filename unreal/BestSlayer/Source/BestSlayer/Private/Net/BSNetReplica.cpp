#include "Net/BSNetReplica.h"
#include "Net/BSNetConfig.h"
#include "Net/BSNetPvp.h"
#include "Net/BSNetWire.h"

namespace BSNetReplicaSort
{
	/** Vitesse à laquelle le délai d'affichage suit la cadence des instantanés. */
	constexpr double DelayTicksPerS = 6.0;
	/** Une jauge qui perd plus de la moitié a payé un ultime. */
	constexpr float SpentShare = 0.5f;
	/** Écart accepté entre l'appui et la jauge vidée (ticks) : le kit peut attendre la fin d'un geste, un paquet peut tarder. */
	constexpr int64 UltSlackTicks = 30;
	/** États gardés au plus par joueur. */
	constexpr int32 StatesMax = 64;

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
	Late.Reset();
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
			if (S.Slot == PredictedSlot)
			{
				View.UpdateHero(S);
				continue;
			}
			// Un autre joueur se voit en retard : sa vie et sa jauge aussi, sinon son ultime trouverait une jauge déjà vide
			FDatedState Next;
			Next.Tick = Tick;
			Next.State = S;
			H->States.Add(Next);
			if (H->States.Num() > BSNetReplicaSort::StatesMax)
			{
				H->States.RemoveAt(0);
			}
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
		if ((Hit.Flags & FBSNetHit::TargetHero) == 0 && IsLate(Hit.Attacker))
		{
			FLate Wait;
			Wait.Tick = Batch.Tick;
			Wait.Id = Hit.Target;
			Wait.Hit = Hit;
			Late.Add(Wait);
			continue;
		}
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
			Entities[I].bGoneDue = false;
			ShowLate(0.0, Id);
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
				if (Entities[I].bFalling)
				{
					Entities[I].bGoneDue = true;
					return;
				}
				ShowLate(0.0, E.IntAt(0));
				const bool bDying = Entities[I].bDead || E.FlagAt(1); // butin ramassé : son vol se joue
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
				if (IsLate(-E.IntAt(1)))
				{
					Victim->bFalling = true;
					FLate Wait;
					Wait.Tick = Tick;
					Wait.bKill = true;
					Wait.Id = Victim->Id;
					Wait.Killer = -E.IntAt(1);
					Wait.How = static_cast<EBSNetKill>(E.IntAt(2));
					Late.Add(Wait);
					return;
				}
				ShowLate(0.0, Victim->Id);
				View.KillReplica(Victim->Id, FMath::Max(-E.IntAt(1), 0), static_cast<EBSNetKill>(E.IntAt(2)));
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
		if (Act == EBSNetHeroAct::Breath && IsLate(Slot))
		{
			// Avec sa vie qui tombe à 1, pas avant
			FLate Wait;
			Wait.Tick = Tick;
			Wait.Saved = Slot;
			Late.Add(Wait);
			return;
		}
		if (H && (Act == EBSNetHeroAct::Transform || Act == EBSNetHeroAct::Item || Act == EBSNetHeroAct::Pace || Act == EBSNetHeroAct::Breath || Act == EBSNetHeroAct::Overflow || (Slot != PredictedSlot && !H->bPuppet)))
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

bool FBSNetReplica::IsLate(int32 Slot)
{
	return Slot > 0 && Slot != PredictedSlot && HostClock.IsSynced() && FindHero(Slot) != nullptr;
}

void FBSNetReplica::ShowLate(double T, int32 OnlyId)
{
	// Les coups avant les morts : le coup fatal se voit sur un corps debout
	for (const bool bKills : { false, true })
	{
		for (int32 I = 0; I < Late.Num();)
		{
			if (Late[I].bKill != bKills || (OnlyId != 0 ? Late[I].Id != OnlyId : static_cast<double>(Late[I].Tick) > T))
			{
				++I;
				continue;
			}
			const FLate Due = Late[I];
			Late.RemoveAt(I);
			if (Due.Saved > 0)
			{
				View.HeroAct(Due.Saved, EBSNetHeroAct::Breath, FBSNetValue());
				continue;
			}
			if (!Due.bKill)
			{
				View.ShowHit(Due.Hit);
				continue;
			}
			FEntity* Victim = Find(Due.Id);
			const bool bLeaves = Victim && Victim->bGoneDue;
			if (Victim) { Victim->bFalling = false; }
			View.KillReplica(Due.Id, Due.Killer, Due.How);
			if (bLeaves)
			{
				Entities.RemoveAll([&Due](const FEntity& E) { return E.Id == Due.Id; });
				View.RemoveReplica(Due.Id, true);
			}
		}
	}
}

void FBSNetReplica::ShowState(FHero& H, const FDatedState& Next)
{
	const float Before = H.Latest.Ult;
	if (H.bKnown && Before >= BSNetReplicaSort::SpentShare && Next.State.Ult < Before * BSNetReplicaSort::SpentShare
		&& Next.Tick - H.UltAt > BSNetReplicaSort::UltSlackTicks)
	{
		H.UltDue = Next.Tick + BSNetReplicaSort::UltSlackTicks;   // payé, mais la trame de l'appui n'est pas encore là
	}
	H.Latest = Next.State;
	H.bKnown = true;
	View.UpdateHero(Next.State);
}

void FBSNetReplica::PlayFrames(FHero& H, double Until)
{
	while (H.Frames.Num() > 0 && static_cast<double>(H.Frames[0].Tick) <= Until)
	{
		const FQueued Now = H.Frames[0];
		H.Frames.RemoveAt(0);
		if (H.bKnown && (Now.Frame.Buttons & FBSNetInputFrame::Ultimate) != 0)
		{
			// L'hôte a-t-il lancé cet ultime ? La jauge qui se vide juste après le dit, même si l'instantané où elle était pleine manque
			bool bSpent = H.UltDue >= Now.Tick;
			for (const FDatedState& S : H.States)
			{
				bSpent = bSpent || (S.Tick <= Now.Tick + BSNetReplicaSort::UltSlackTicks && H.Latest.Ult >= BSNetReplicaSort::SpentShare
					&& S.State.Ult < H.Latest.Ult * BSNetReplicaSort::SpentShare);
			}
			if (bSpent && Now.Tick - H.UltAt > BSNetReplicaSort::UltSlackTicks)
			{
				FBSNetHeroState Full = H.Latest;
				Full.Ult = 1.f;
				View.UpdateHero(Full);
				H.UltDue = -1;
				H.UltAt = Now.Tick;
			}
		}
		View.PuppetFrame(H.Slot, Now.Frame);
	}
}

void FBSNetReplica::PlayHero(FHero& H, double T)
{
	while (H.States.Num() > 0 && static_cast<double>(H.States[0].Tick) <= T)
	{
		const FDatedState Next = H.States[0];
		PlayFrames(H, static_cast<double>(Next.Tick));   // l'hôte photographie un tick après l'avoir joué
		H.States.RemoveAt(0);
		ShowState(H, Next);
	}
	PlayFrames(H, T);
}

FVector FBSNetReplica::VelocityFrom(bool bPlaced, const FVector& Before, const FVector& Now, float DeltaSeconds, float SnapM) const
{
	const FVector Step = Now - Before;
	return bPlaced && Step.Size() < static_cast<double>(SnapM)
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
		if (H.Buffer.Sample(T, Pos, Yaw, Config.ReplicaSnapM))
		{
			const FVector Vel = VelocityFrom(H.bPlaced, H.Shown, Pos, DeltaSeconds, Config.ReplicaSnapM);
			H.Shown = Pos;
			H.bPlaced = true;
			View.PlaceHero(H.Slot, Pos, Yaw, Vel);
		}
		PlayHero(H, T);
	}
	ShowLate(T);
	for (FEntity& E : Entities)
	{
		if (E.bEnemy && (!E.bDead || E.bFalling) && E.Buffer.Sample(T, Pos, Yaw, Config.EnemySnapM))
		{
			const FVector Vel = VelocityFrom(E.bPlaced, E.Shown, Pos, DeltaSeconds, Config.EnemySnapM * FMath::Max(DeltaSeconds * static_cast<float>(FBSNetConfig::TickHz), 1.f));
			E.Shown = Pos;
			E.bPlaced = true;
			View.PlaceReplica(E.Id, Pos, Yaw, Vel);
		}
	}
}
