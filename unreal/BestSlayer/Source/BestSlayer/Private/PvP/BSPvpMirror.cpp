#include "PvP/BSPvpMirror.h"

#include "PvP/BSPvpMatch.h"

namespace
{
	template <typename T>
	bool PvpSameList(const TArray<T>& A, const TArray<T>& B)
	{
		if (A.Num() != B.Num()) { return false; }
		for (int32 I = 0; I < A.Num(); ++I)
		{
			if (!(A[I] == B[I])) { return false; }
		}
		return true;
	}

	/** Rang d'un envoi dans le menu ; −1 : absent. */
	int32 PvpRankOf(const TArray<FString>& Kinds, const FString& Kind)
	{
		for (int32 I = 0; I < Kinds.Num(); ++I)
		{
			if (Kinds[I] == Kind) { return I; }
		}
		return -1;
	}

	bool PvpSamePlayer(const FBSPvpPlayerSummary& A, const FBSPvpPlayerSummary& B)
	{
		return A.Slot == B.Slot && A.HeroDamage == B.HeroDamage && A.Kos == B.Kos && A.Deaths == B.Deaths && A.FanalDamage == B.FanalDamage;
	}
}

bool FBSPvpMirrorState::FTeam::operator==(const FTeam& O) const
{
	return FanalHp == O.FanalHp && Weight == O.Weight && Rancune == O.Rancune && Tier == O.Tier && Wave == O.Wave && PvpSameList(Menu, O.Menu)
		&& Pending == O.Pending && PvpSameList(Curses, O.Curses) && Summary.Spent == O.Summary.Spent && Summary.Sends == O.Summary.Sends
		&& Summary.Bosses == O.Summary.Bosses;
}

bool FBSPvpMirrorState::FGift::operator==(const FGift& O) const
{
	return Id == O.Id && Target == O.Target && At.X == O.At.X && At.Y == O.At.Y && Born == O.Born && Until == O.Until;
}

bool FBSPvpMirrorState::SameAs(const FBSPvpMirrorState& O) const
{
	if (Players.Num() != O.Players.Num()) { return false; }
	for (int32 I = 0; I < Players.Num(); ++I)
	{
		if (!PvpSamePlayer(Players[I], O.Players[I])) { return false; }
	}
	for (int32 I = 0; I < 4; ++I)
	{
		if (BackAt[I] != O.BackAt[I] || Kills[I] != O.Kills[I]) { return false; }
	}
	return bSudden == O.bSudden && bFinished == O.bFinished && Winner == O.Winner && Reason == O.Reason && Teams[0] == O.Teams[0] && Teams[1] == O.Teams[1]
		&& bBoss == O.bBoss && BossHp == O.BossHp && BossMax == O.BossMax && BossDealt[0] == O.BossDealt[0] && BossDealt[1] == O.BossDealt[1]
		&& BossSlots == O.BossSlots && PvpSameList(Gifts, O.Gifts);
}

// --- Hôte : relevé --------------------------------------------------------------------------------------------------------

FBSPvpMirrorState FBSPvpMatch::ReadMirror(int64 Tick) const
{
	FBSPvpMirrorState Out;
	const TArray<FString>& Kinds = Setup.Match.Menu;
	Out.Tick = Tick;
	Out.Clock = ClockS;
	Out.bSudden = bSudden;
	Out.bFinished = bFinished;
	Out.Winner = Winner;
	Out.Reason = EndReason;
	for (int32 I = 0; I < 2; ++I)
	{
		const EBSPvpTeam Team = BSPvpTeams::At(I);
		FBSPvpMirrorState::FTeam& Row = Out.Teams[I];
		Row.FanalHp = Fanals[I].Hp;
		Row.Weight = WeightedAlive(Team);
		// La Rancune se lit en entiers, mais un prix se compare à sa vraie valeur
		Row.Rancune = State.GetRancune(Team);
		Row.Tier = State.GetTier(Team);
		Row.Wave = Pacer.Wave(Team);
		for (int32 K = 0; K < Kinds.Num(); ++K) { Row.Menu.Add(FBSPvpMirrorState::FLine()); }
		for (const FBSPvpMenuEntry& M : Menu(Team))
		{
			const int32 At = PvpRankOf(Kinds, M.Kind);
			if (!Row.Menu.IsValidIndex(At)) { continue; }
			Row.Menu[At].Reason = M.Reason;
			Row.Menu[At].ReadyAt = M.CooldownLeft > 0.f ? static_cast<float>(FMath::RoundToInt((Clock() + M.CooldownLeft) * 100.f)) / 100.f : 0.f;
		}
		const FBSPvpPending& P = Pendings[I];
		if (P.bActive)
		{
			Row.Pending.Kind = PvpRankOf(Kinds, P.Kind);
			Row.Pending.Affix = P.Affix;
			Row.Pending.BySlot = P.BySlot;
			Row.Pending.Price = P.Price;
			Row.Pending.AskedAt = P.AskedAt;
		}
		for (const FBSPvpCurse& C : CurseLists[I])
		{
			FBSPvpMirrorState::FCurse& Told = Row.Curses.AddDefaulted_GetRef();
			Told.Kind = PvpRankOf(Kinds, C.Kind);
			Told.Until = C.Until;
		}
		Out.BossDealt[I] = BossDealt[I];
		if (bFinished) { Row.Summary = Summary.Team(Team); }
	}
	Out.bBoss = bBoss;
	Out.BossHp = bBoss ? BossHp : 0.f;
	Out.BossMax = bBoss ? BossMax : 0.f;
	for (const int32 Slot : BossSlots) { Out.BossSlots |= Slot >= 0 && Slot < 16 ? 1 << Slot : 0; }
	for (const FBSPvpGift& G : GiftList)
	{
		FBSPvpMirrorState::FGift& Told = Out.Gifts.AddDefaulted_GetRef();
		Told.Id = G.Id;
		Told.Target = G.Target;
		Told.At = G.At;
		Told.Born = G.Born;
		Told.Until = G.Until;
	}
	for (int32 Slot = 1; bFinished && Slot <= 4; ++Slot) { Out.Players.Add(Summary.Player(Slot)); }
	return Out;
}

// --- Invité : copie -------------------------------------------------------------------------------------------------------

void FBSPvpMatch::FollowMirror(const FBSPvpMirrorState& Told)
{
	const TArray<FString>& Kinds = Setup.Match.Menu;
	const bool bFirst = !bMirror;
	bMirror = true;
	MirrorTick = Told.Tick;
	MirrorClock = Told.Clock;
	bSudden = Told.bSudden;
	bFinished = Told.bFinished;
	Winner = Told.Winner;
	EndReason = Told.Reason;
	for (int32 I = 0; I < 2; ++I)
	{
		const EBSPvpTeam Team = BSPvpTeams::At(I);
		const FBSPvpMirrorState::FTeam& Row = Told.Teams[I];
		if (Fanals[I].Hp > 0.f && Row.FanalHp <= 0.f) { Fanals[I].FellAt = static_cast<float>(Told.Clock); }
		Fanals[I].Hp = Row.FanalHp;
		MirrorWeight[I] = Row.Weight;
		MirrorMenu[I] = Row.Menu;
		State.Show(Team, Row.Rancune, Row.Tier);
		Pacer.Show(Team, Row.Wave);
		FBSPvpPending& P = Pendings[I];
		P = FBSPvpPending();
		if (Kinds.IsValidIndex(Row.Pending.Kind))
		{
			P.bActive = true;
			P.Kind = Kinds[Row.Pending.Kind];
			P.Affix = Row.Pending.Affix;
			P.BySlot = Row.Pending.BySlot;
			P.Price = Row.Pending.Price;
			P.AskedAt = Row.Pending.AskedAt;
			P.Until = P.AskedAt + Setup.Debordement.ConfirmWindowS;
		}
		CurseLists[I].Reset();
		for (const FBSPvpMirrorState::FCurse& C : Row.Curses)
		{
			if (!Kinds.IsValidIndex(C.Kind)) { continue; }
			FBSPvpCurse& Live = CurseLists[I].AddDefaulted_GetRef();
			Live.Kind = Kinds[C.Kind];
			Live.Until = C.Until;
			Live.Sender = BSDebordementRules::Other(Team);
		}
		BossDealt[I] = Told.BossDealt[I];
		if (Told.bFinished) { Summary.ShowTeam(Team, Row.Summary); }
	}
	// « +N » et battement de l'icône, comme chez l'hôte ; le premier état reçu n'est pas un gain
	if (bFirst) { for (int32 I = 0; I < 2; ++I) { RancuneSeen[I] = Told.Teams[I].Rancune; } }
	WatchRancune();
	bBoss = Told.bBoss;
	BossHp = Told.BossHp;
	BossMax = Told.BossMax;
	BossSlots.Reset();
	for (int32 Slot = 0; Slot < 16; ++Slot)
	{
		if ((Told.BossSlots & (1 << Slot)) != 0) { BossSlots.Add(Slot); }
	}
	GiftList.Reset();
	for (const FBSPvpMirrorState::FGift& G : Told.Gifts)
	{
		FBSPvpGift& Live = GiftList.AddDefaulted_GetRef();
		Live.Id = G.Id;
		Live.Target = G.Target;
		Live.Sender = BSDebordementRules::Other(G.Target);
		Live.At = G.At;
		Live.Born = G.Born;
		Live.Until = G.Until;
	}
	for (const FBSPvpPlayerSummary& P : Told.Players) { Summary.ShowPlayer(P); }
}

void FBSPvpMatch::GlideTo(double Tick)
{
	// Même calcul que l'hôte : les Brèches s'ouvrent au même tick sur les deux écrans, sans message à attendre
	if (!bMirror || bFinished) { return; }
	const double Next = MirrorClockAt(Tick);
	const FBSBreachState Before = Breaches;
	ClockS = Next;
	Breaches = BSDebordementRules::BreachState(Clock(), Setup.Debordement);
	if (!bGlided)
	{
		bGlided = true; // retour en cours de partie : l'état du moment n'est pas une nouvelle
		return;
	}
	if (Breaches.bOpen != Before.bOpen || Breaches.bWarn != Before.bWarn)
	{
		FBSPvpEvent& E = Emit(EBSPvpEventType::BreachesChanged);
		E.bOn = Breaches.bOpen;
		E.bWarn = Breaches.bWarn;
	}
}

double FBSPvpMatch::MirrorClockAt(double Tick) const
{
	return MirrorClock + (Tick - static_cast<double>(MirrorTick)) / static_cast<double>(TickHz);
}

bool FBSPvpMatch::BreachOpenAt(double Tick) const
{
	return bMirror && !bFinished ? BSDebordementRules::BreachState(static_cast<float>(MirrorClockAt(Tick)), Setup.Debordement).bOpen : Breaches.bOpen;
}

void FBSPvpMatch::HearFact(const FBSPvpEvent& Fact)
{
	if (bMirror) { Events.Add(Fact); }
}

void FBSPvpMatch::ShowMonsters(const TArray<FBSPvpMonster>& Seen)
{
	if (bMirror) { Alive = Seen; }
}

TArray<FBSPvpAsk> FBSPvpMatch::TakeAsks()
{
	TArray<FBSPvpAsk> Out = Asks;
	Asks.Reset();
	return Out;
}

bool FBSPvpMatch::IsTold(EBSPvpEventType Type)
{
	switch (Type)
	{
	case EBSPvpEventType::MonsterArrived:   // la création du monstre le dit
	case EBSPvpEventType::BreachesChanged:  // GlideTo
	case EBSPvpEventType::PendingChanged:   // l'état
	case EBSPvpEventType::ReturnHero:       // la place du héros
	case EBSPvpEventType::RancuneGained:    // l'état : FollowMirror
	case EBSPvpEventType::BossPartial:
	case EBSPvpEventType::BossOffer:        // l'offre elle-même
	case EBSPvpEventType::GrantGold:
		return false;
	default:
		return true;
	}
}
