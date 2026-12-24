#include "Net/BSNetReplicator.h"
#include "Net/BSNetConfig.h"
#include "Net/BSNetPvp.h"
#include "Net/BSNetWire.h"

namespace BSNetMarks
{
	TArray<FBSNetMark> Diff(const TArray<FBSNetMark>& Before, const TArray<FBSNetMark>& After)
	{
		const auto FindIn = [](const TArray<FBSNetMark>& List, int32 Id) -> const FBSNetMark*
		{
			for (const FBSNetMark& M : List)
			{
				if (M.Id == Id)
				{
					return &M;
				}
			}
			return nullptr;
		};
		TArray<FBSNetMark> Out;
		for (const FBSNetMark& M : After)
		{
			const FBSNetMark* Old = FindIn(Before, M.Id);
			if (!Old || !(*Old == M))
			{
				Out.Add(M);
			}
		}
		for (const FBSNetMark& M : Before)
		{
			if (!FindIn(After, M.Id))
			{
				FBSNetMark None;
				None.Id = M.Id;
				Out.Add(None);
			}
		}
		return Out;
	}

	void Write(FBSNetWriter& W, const TArray<FBSNetMark>& Marks)
	{
		const int32 Count = FMath::Min(Marks.Num(), MaxEntries);
		W.U16(Count);
		for (int32 I = 0; I < Count; ++I)
		{
			W.U16(Marks[I].Id);
			W.U8(FMath::Clamp(Marks[I].Count, 0, MaxMarks));
			W.U8(FMath::Clamp(Marks[I].Limit, 0, MaxMarks));
			W.U8(FMath::Clamp(Marks[I].Burst, 0, MaxMarks));
		}
	}

	bool Read(FBSNetReader& R, TArray<FBSNetMark>& Out)
	{
		Out.Reset();
		const int32 Count = R.U16();
		if (Count > MaxEntries)
		{
			R.Fail();
		}
		for (int32 I = 0; I < Count && R.Ok(); ++I)
		{
			FBSNetMark M;
			M.Id = R.U16();
			M.Count = R.U8();
			M.Limit = R.U8();
			M.Burst = R.U8();
			if (M.Id == 0 || M.Count > MaxMarks || M.Limit > MaxMarks || M.Burst > MaxMarks)
			{
				R.Fail();
			}
			Out.Add(M);
		}
		return R.Ok();
	}
}

namespace BSNetReplicatorKeys
{
	static bool SameBytes(const TArray<uint8>& A, const TArray<uint8>& B)
	{
		if (A.Num() != B.Num())
		{
			return false;
		}
		for (int32 I = 0; I < A.Num(); ++I)
		{
			if (A[I] != B[I])
			{
				return false;
			}
		}
		return true;
	}

	static TArray<uint8> KeyOf(const FBSNetEvent& E)
	{
		FBSNetWriter W;
		BSNetEvents::Write(W, E);
		return W.Bytes;
	}
}

FBSNetReplicator::FBSNetReplicator(const FBSNetConfig& Config)
	: Lo(Config.BoundsMin)
	, Hi(Config.BoundsMax)
	, MaxHits(FMath::Max(Config.HitsPerBatchMax, 1))
	, PvpPeriod(FMath::Max(FBSNetConfig::TickHz / FMath::Max(Config.PvpStateHz, 1), 1))
{
}

FBSNetReplicator::FEntry* FBSNetReplicator::Find(int32 Id)
{
	for (FEntry& E : Entries)
	{
		if (E.Id == Id)
		{
			return &E;
		}
	}
	return nullptr;
}

const FBSNetReplicator::FEntry* FBSNetReplicator::Find(int32 Id) const
{
	for (const FEntry& E : Entries)
	{
		if (E.Id == Id)
		{
			return &E;
		}
	}
	return nullptr;
}

bool FBSNetReplicator::IsAlive(int32 Id) const
{
	const FEntry* E = Find(Id);
	return E && !E->bDead;
}

int32 FBSNetReplicator::Announce(FBSNetEvent Create)
{
	if (Create.Fields.Num() == 0)
	{
		return 0;
	}
	const int32 Id = Ids.Take();
	Create.Fields[0] = FBSNetValue::Int(Id);
	if (Id == 0 || !Check(Create))
	{
		Ids.Release(Id);
		return 0;
	}
	FEntry E;
	E.Id = Id;
	E.Create = Create;
	Entries.Add(E);
	Pending.Add(Create);
	return Id;
}

void FBSNetReplicator::Refresh(int32 Id, FBSNetEvent Create)
{
	FEntry* E = Find(Id);
	if (E && Create.Fields.Num() > 0 && Create.Type == E->Create.Type)
	{
		Create.Fields[0] = FBSNetValue::Int(Id);
		if (Check(Create))
		{
			E->Create = Create;
		}
	}
}

void FBSNetReplicator::Reannounce(int32 Id, FBSNetEvent Create)
{
	Refresh(Id, Create);
	if (const FEntry* E = Find(Id))
	{
		Pending.Add(E->Create);
	}
}

void FBSNetReplicator::Remove(int32 Id)
{
	for (int32 I = 0; I < Entries.Num(); ++I)
	{
		if (Entries[I].Id == Id)
		{
			Entries.RemoveAt(I);
			Pending.Add(FBSNetEvent(EBSNetEvent::Gone).Int(Id));
			Ids.Release(Id);
			return;
		}
	}
}

void FBSNetReplicator::Kill(int32 Id, int32 Killer, EBSNetKill How)
{
	FEntry* E = Find(Id);
	if (E && !E->bDead && E->Create.Type == EBSNetEvent::Enemy)
	{
		E->bDead = true;
		Pending.Add(FBSNetEvent(EBSNetEvent::Kill).Int(Id).Int(Killer).Int(static_cast<int32>(How)));
	}
}

void FBSNetReplicator::SetBoss(int32 Id, int32 State, const FString& Attack, float Windup)
{
	FEntry* E = Find(Id);
	// La durée de préparation se mesure en cours de route : elle repart une fois connue, sans changer d'état
	if (!E || (E->bHasBoss && E->Boss.IntAt(1) == State && E->Boss.TextAt(2) == Attack && FMath::Abs(E->Boss.NumAt(3) - Windup) < 0.001f))
	{
		return;
	}
	E->bHasBoss = true;
	E->Boss = FBSNetEvent(EBSNetEvent::Boss).Int(Id).Int(State).Text(Attack).Num(Windup);
	Pending.Add(E->Boss);
}

void FBSNetReplicator::MoveProp(const FBSNetPropState& State)
{
	FEntry* E = Find(State.Id);
	if (!E || (E->bHasProp && E->Prop.Same(State)))
	{
		return;
	}
	E->Prop = State;
	E->bHasProp = true;
	BSNetProps::Pack(PropMoves, State, Lo, Hi);
}

void FBSNetReplicator::Push(const FBSNetEvent& Event)
{
	if (Check(Event))
	{
		Pending.Add(Event);
	}
}

bool FBSNetReplicator::Check(const FBSNetEvent& Event)
{
	if (BSNetEvents::Valid(Event))
	{
		return true;
	}
	++DroppedEvents;
	DroppedType = static_cast<int32>(Event.Type);
	DroppedName = Event.TextAt(0);
	return false;
}

void FBSNetReplicator::AddHit(const FBSNetHit& Hit)
{
	if (Hit.Target == 0)
	{
		return;
	}
	TArray<FBSNetHit>& Bucket = Hits[Hit.Attacker >= 1 && Hit.Attacker <= 7 ? Hit.Attacker : 0];
	if (Bucket.Num() >= MaxHits)
	{
		++DroppedHits;   // ce frappeur a déjà de quoi remplir tout le lot
		return;
	}
	Bucket.Add(Hit);
}

void FBSNetReplicator::DrainHits(TArray<FBSNetHit>& Out)
{
	// Partage max-min : personne ne noie les coups des autres ; ce qu'un frappeur n'utilise pas revient aux autres
	int32 Granted[8] = {};
	int32 Left = MaxHits;
	while (Left > 0)
	{
		int32 Hungry = 0;
		for (int32 S = 0; S < 8; ++S)
		{
			Hungry += Granted[S] < Hits[S].Num() ? 1 : 0;
		}
		if (Hungry == 0)
		{
			break;
		}
		const int32 Share = FMath::Max(Left / Hungry, 1);
		for (int32 S = 0; S < 8 && Left > 0; ++S)
		{
			const int32 Give = FMath::Min(FMath::Min(Share, Hits[S].Num() - Granted[S]), Left);
			Granted[S] += Give;
			Left -= Give;
		}
	}
	for (int32 S = 0; S < 8; ++S)
	{
		for (int32 I = 0; I < Granted[S]; ++I)
		{
			Out.Add(Hits[S][I]);
		}
		DroppedHits += Hits[S].Num() - Granted[S];
		Hits[S].Reset();
	}
}

void FBSNetReplicator::NoteFrame(int32 Slot, const FBSNetInputFrame& Frame)
{
	if (Slot < 1 || Slot > 8)
	{
		return;
	}
	FSlotFrames* List = nullptr;
	for (FSlotFrames& F : Frames)
	{
		if (F.Slot == Slot)
		{
			List = &F;
		}
	}
	if (!List)
	{
		FSlotFrames Fresh;
		Fresh.Slot = Slot;
		Frames.Add(Fresh);
		List = &Frames.Last();
	}
	List->Frames.Add(Frame);
	if (List->Frames.Num() > BSNetInputCodec::MaxFrames)
	{
		List->Frames.RemoveAt(0);
	}
}

void FBSNetReplicator::FlushFrames(uint32 Tick)
{
	for (FSlotFrames& F : Frames)
	{
		const int32 Count = F.Frames.Num();
		if (Count == 0)
		{
			continue;
		}
		for (int32 I = 0; I < Count; ++I)
		{
			F.Frames[I].Tick = Tick - static_cast<uint32>(Count - 1 - I);   // suite continue : le paquet garde tout
		}
		Pending.Add(FBSNetEvent(EBSNetEvent::Frames).Int(F.Slot).Int(static_cast<int32>(Tick)).Data(BSNetInputCodec::Encode(F.Frames)));
		F.Frames.Reset();
	}
}

void FBSNetReplicator::SetStatus(const TArray<int32>& Values, const FString& Special)
{
	bool bSame = Values.Num() == StatusValues.Num() && Special == StatusSpecial;
	for (int32 I = 0; bSame && I < Values.Num(); ++I)
	{
		bSame = Values[I] == StatusValues[I];
	}
	if (!bSame && Values.Num() == FBSNetStatus::ValueCount)
	{
		StatusValues = Values;
		StatusSpecial = Special.Mid(0, BSNetEvents::TextMax);
		bStatusDirty = true;
	}
}

void FBSNetReplicator::SetDowns(const FBSNetEvent& Downs)
{
	FBSNetEvent Rounded(EBSNetEvent::Downs);   // clé sans les secondes qui s'écoulent : emplacement et réanimation à 2 %
	for (int32 I = 0; I + 3 < Downs.Fields.Num(); I += 4)
	{
		Rounded.Int(Downs.IntAt(I)).Num(0.0).Num(BSNetWire::RoundAway(Downs.NumAt(I + 2) * 50.f)).Vec(FVector::ZeroVector);
	}
	const TArray<uint8> Key = BSNetReplicatorKeys::KeyOf(Rounded);
	bDownsDirty = bDownsDirty || (!BSNetReplicatorKeys::SameBytes(Key, DownsKey) && (DownsKey.Num() > 0 || Downs.Fields.Num() > 0));
	DownsKey = Key;
	DownsEvent = Downs;
	DownsEvent.Type = EBSNetEvent::Downs;
}

void FBSNetReplicator::SetTeam(const FBSNetEvent& Team)
{
	const TArray<uint8> Key = BSNetReplicatorKeys::KeyOf(Team);
	if (!BSNetReplicatorKeys::SameBytes(Key, TeamKey))
	{
		TeamKey = Key;
		TeamEvent = Team;
		Pending.Add(Team);
	}
}

void FBSNetReplicator::SetPlaces(uint32 Tick, const TArray<FBSNetPlace>& Places)
{
	PlacesEvent = BSNetPlaces::ToEvent(Places);
	if (PlaceFeed.Due(Places, Tick))
	{
		Push(PlacesEvent);
	}
}

void FBSNetReplicator::SetPvp(uint32 Tick, const TArray<uint8>& Bytes, bool bFinished)
{
	if (static_cast<int64>(Tick) - PvpTick < PvpPeriod && !bFinished)
	{
		return;
	}
	PvpTick = Tick;
	const TArray<uint8> Key = BSNetPvpCodec::ChangeKey(Bytes);
	if (!BSNetReplicatorKeys::SameBytes(Key, PvpKey))
	{
		PvpKey = Key;
		PvpBytes = Bytes;
		Pending.Add(FBSNetEvent(EBSNetEvent::Pvp).Data(Bytes));
	}
}

FBSNetFrameOut FBSNetReplicator::Build(uint32 Tick, const TArray<FBSNetHeroState>& Heroes, const TArray<FBSNetEntityState>& Entities)
{
	FlushFrames(Tick);
	TArray<int32> Present;
	for (const FBSNetHeroState& H : Heroes)
	{
		Present.Add(H.Slot);
	}
	for (const int32 Slot : HeroSlots)
	{
		if (!Present.Contains(Slot))
		{
			Pending.Add(FBSNetEvent(EBSNetEvent::Hero).Int(Slot).Int(static_cast<int32>(EBSNetHeroAct::Left)).Int(0));
		}
	}
	HeroSlots = Present;
	if (PropMoves.Num() > 0)
	{
		// Un événement porte 4 096 octets au plus : une foule d'accessoires part en plusieurs
		const int32 Chunk = BSNetEvents::BlobMax / BSNetProps::UpdateBytes * BSNetProps::UpdateBytes;
		TArray<uint8> Part;
		for (const uint8 B : PropMoves)
		{
			Part.Add(B);
			if (Part.Num() == Chunk)
			{
				Pending.Add(FBSNetEvent(EBSNetEvent::DecoMoves).Data(Part));
				Part.Reset();
			}
		}
		if (Part.Num() > 0)
		{
			Pending.Add(FBSNetEvent(EBSNetEvent::DecoMoves).Data(Part));
		}
		PropMoves.Reset();
	}
	const int64 Now = Tick;
	if (bDownsDirty || (DownsEvent.Fields.Num() > 0 && Now - DownsTick >= StatusEvery))
	{
		bDownsDirty = false;
		DownsTick = Now;
		Pending.Add(DownsEvent);
	}
	if (StatusValues.Num() == FBSNetStatus::ValueCount && (bStatusDirty || Now - StatusTick >= StatusEvery))
	{
		bStatusDirty = false;
		StatusTick = Now;
		FBSNetEvent Status(EBSNetEvent::Status);
		Status.Int(static_cast<int32>(Tick));
		for (const int32 V : StatusValues)
		{
			Status.Int(V);
		}
		Status.Text(StatusSpecial);
		Pending.Add(Status);
	}

	FBSNetSnapshot Snap;
	Snap.Tick = Tick;
	Snap.Heroes = Heroes;
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (const FBSNetEntityState& S : Entities)
		{
			const FEntry* E = Find(S.Id);
			if (E && !E->bDead && E->Create.Type == EBSNetEvent::Enemy && BSNetEvents::IsBossKind(E->Create.IntAt(1)) == (Pass == 0))
			{
				Snap.Entities.Add(S);
			}
		}
	}
	Snap.bHasHash = Tick % static_cast<uint32>(HashEvery) == 0u;
	if (Snap.bHasHash)
	{
		Snap.Hash = BSNetSnapshotCodec::HashOf(Snap.Entities);
	}
	CutEntities += FMath::Max(Snap.Entities.Num() - BSNetSnapshotCodec::MaxEntities(FMath::Min(Heroes.Num(), BSNetSnapshotCodec::MaxHeroes)), 0);

	FBSNetFrameOut Out;
	Out.Batch.Tick = Tick;
	Out.Batch.Events = Pending;
	Pending.Reset();
	DrainHits(Out.Batch.Hits);
	Out.Snapshot = BSNetSnapshotCodec::Encode(Snap, Lo, Hi);
	return Out;
}

FBSNetBatch FBSNetReplicator::FullImage(uint32 Tick) const
{
	FBSNetBatch Out;
	Out.Tick = Tick;
	Out.bImage = true;
	for (const FEntry& E : Entries)
	{
		if (E.bDead)
		{
			continue;
		}
		Out.Events.Add(E.Create);
		if (E.bHasBoss)
		{
			Out.Events.Add(E.Boss);
		}
		if (E.bHasProp)
		{
			TArray<uint8> Bytes;
			BSNetProps::Pack(Bytes, E.Prop, Lo, Hi);
			Out.Events.Add(FBSNetEvent(EBSNetEvent::DecoMoves).Data(Bytes));
		}
	}
	for (const FBSNetEvent& E : Lasting)
	{
		Out.Events.Add(E);
	}
	if (StatusValues.Num() == FBSNetStatus::ValueCount)
	{
		FBSNetEvent Status(EBSNetEvent::Status);
		Status.Int(static_cast<int32>(Tick));
		for (const int32 V : StatusValues)
		{
			Status.Int(V);
		}
		Status.Text(StatusSpecial);
		Out.Events.Add(Status);
	}
	if (DownsEvent.Type == EBSNetEvent::Downs)
	{
		Out.Events.Add(DownsEvent);
	}
	if (TeamEvent.Fields.Num() > 0)
	{
		Out.Events.Add(TeamEvent);
	}
	// Même vide : un joueur qui revient oublie l'autel fermé pendant sa coupure
	if (PlacesEvent.Type == EBSNetEvent::Places)
	{
		Out.Events.Add(PlacesEvent);
	}
	if (PvpBytes.Num() > 0)
	{
		Out.Events.Add(FBSNetEvent(EBSNetEvent::Pvp).Data(PvpBytes));
	}
	return Out;
}
