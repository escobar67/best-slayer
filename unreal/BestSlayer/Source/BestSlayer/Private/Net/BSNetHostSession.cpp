#include "Net/BSNetHostSession.h"
#include "Net/BSNetWire.h"
#include "PvP/BSPvpMatchState.h"

namespace BSNetHostImpl
{
	FBSNetWriter Head(EBSNetMsg Type)
	{
		FBSNetWriter W;
		W.U8(static_cast<int32>(Type));
		return W;
	}
}

FBSNetHostSession::FBSNetHostSession(IBSNetTransport& InLink, IBSNetHostGame& InGame, IBSNetRandom& InRandom, const FBSNetConfig& InConfig,
	const FBSNetCatalog& InCatalog, const FBSNetBuild& InBuild)
	: Link(InLink), Game(InGame), Random(InRandom), Config(InConfig), Catalog(InCatalog), Build(InBuild),
	  Slots(InRandom, InConfig.MaxPlayers, FBSNetConfig::Ticks(InConfig.ReconnectGraceS)), Replicator(InConfig), PvpRewind(InConfig)
{
	Rate.Hz = Config.SnapshotHz;
	Lobby.MaxPlayers = Config.MaxPlayers;
	Lobby.Options.Map = Catalog.DefaultMap;
}

FBSNetHostSession::FLinkPeer* FBSNetHostSession::FindPeer(int32 Peer)
{
	for (FLinkPeer& P : Peers)
	{
		if (P.Id == Peer)
		{
			return &P;
		}
	}
	return nullptr;
}

FBSNetHostSession::FGuest* FBSNetHostSession::FindGuest(int32 Slot)
{
	for (FGuest& G : Guests)
	{
		if (G.Slot == Slot)
		{
			return &G;
		}
	}
	return nullptr;
}

FBSNetHostSession::FGuest& FBSNetHostSession::NewGuest(int32 Slot)
{
	DropGuest(Slot);
	FGuest& G = Guests.AddDefaulted_GetRef();
	G.Slot = Slot;
	G.Rx.BufferTicks = Config.JitterBufferTicks;
	G.Rx.MaxLeadTicks = Config.InputMaxLeadTicks;
	return G;
}

void FBSNetHostSession::DropGuest(int32 Slot)
{
	Guests.RemoveAll([Slot](const FGuest& G) { return G.Slot == Slot; });
}

void FBSNetHostSession::Note(FBSNetNotice::EKind Kind, int32 Slot, const FString& Code)
{
	FBSNetNotice N;
	N.Kind = Kind;
	N.Slot = Slot;
	N.Code = Code;
	Notices.Add(N);
}

TArray<FBSNetNotice> FBSNetHostSession::TakeNotices()
{
	const TArray<FBSNetNotice> Out = Notices;
	Notices.Reset();
	return Out;
}

double FBSNetHostSession::RttOf(int32 Slot) const
{
	for (const FGuest& G : Guests)
	{
		if (G.Slot == Slot && G.bRtt)
		{
			return G.RttMs;
		}
	}
	double Loss = 0.0;
	double Rtt = 0.0;
	return Link.Quality(Slots.PeerOf(Slot), Loss, Rtt) ? Rtt : 0.0;
}

// --- Envois ----------------------------------------------------------------------------------------------------------

void FBSNetHostSession::SendTo(int32 Slot, const FBSNetWriter& W)
{
	const int32 Peer = Slots.PeerOf(Slot);
	if (Peer > 0)
	{
		Link.Send(Peer, EBSNetChannel::Reliable, W.Bytes);
	}
}

void FBSNetHostSession::SendAll(const FBSNetWriter& W)
{
	for (const int32 Slot : Slots.Guests())
	{
		SendTo(Slot, W);
	}
}

void FBSNetHostSession::CutLater(int32 Peer)
{
	if (FLinkPeer* P = FindPeer(Peer))
	{
		P->bRefused = true;
		P->CutAtMs = Now + Config.RefusalLingerMs;
	}
}

void FBSNetHostSession::Refuse(FLinkPeer& P, const FBSNetVerdict& Verdict)
{
	++Counters.Refused;
	Note(FBSNetNotice::EKind::Refused, 0, Verdict.Code);
	FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Refuse);
	W.U16(Build.Protocol);
	W.Text(Verdict.Code);
	W.Text(Verdict.Guest);
	W.Text(Verdict.Host);
	Link.Send(P.Id, EBSNetChannel::Reliable, W.Bytes);
	CutLater(P.Id);
}

void FBSNetHostSession::Kick(int32 Slot, const TCHAR* Code)
{
	const int32 Peer = Slots.PeerOf(Slot);
	FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Closed);
	W.Text(FString(Code));
	SendTo(Slot, W);
	CutLater(Peer);
	Slots.Release(Slot);
	DropGuest(Slot);
	Lobby.Players.RemoveAll([Slot](const FBSNetPlayer& P) { return P.Slot == Slot; });
	Note(FBSNetNotice::EKind::PlayerLeft, Slot, FString(Code));
}

void FBSNetHostSession::BroadcastLobby()
{
	Note(FBSNetNotice::EKind::LobbyChanged);
	FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Lobby);
	Lobby.Write(W);
	SendAll(W);
}

// --- Salon -----------------------------------------------------------------------------------------------------------

void FBSNetHostSession::Open(const FString& HeroId, int64 NowMs)
{
	Now = NowMs;
	Slots.Reset();
	Peers.Reset();
	ClearMatch();
	Lobby = FBSNetLobby();
	Lobby.MaxPlayers = Config.MaxPlayers;
	Lobby.Options.Map = Catalog.DefaultMap;
	FBSNetPlayer Me;
	Me.Slot = FBSNetSlots::HostSlot;
	Me.HeroId = Catalog.ValidHero(HeroId) ? HeroId : Catalog.Heroes[0];
	Lobby.Players.Add(Me);
	State = EBSNetState::Hosting;
	Note(FBSNetNotice::EKind::LobbyChanged);
}

void FBSNetHostSession::Close()
{
	if (State == EBSNetState::Offline)
	{
		return;
	}
	FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Closed);
	W.Text(FString(TEXT("host_left")));
	SendAll(W);
	Slots.Reset();
	ClearMatch();
	State = EBSNetState::Offline;
	Note(FBSNetNotice::EKind::Closed);
}

void FBSNetHostSession::SetName(const FString& Name)
{
	if (FBSNetPlayer* Me = Lobby.Find(FBSNetSlots::HostSlot))
	{
		Me->Name = BSNetName::Clean(Name);
		BroadcastLobby();
	}
}

bool FBSNetHostSession::RemoveGuest(int32 Slot)
{
	if (State != EBSNetState::Hosting || !Slots.Guests().Contains(Slot))
	{
		return false;
	}
	Kick(Slot, TEXT("kicked"));
	BroadcastLobby();
	return true;
}

bool FBSNetHostSession::ChooseHero(const FString& HeroId)
{
	FBSNetPlayer* Me = Lobby.Find(FBSNetSlots::HostSlot);
	if (State != EBSNetState::Hosting || Me == nullptr || !Catalog.ValidHero(HeroId))
	{
		return false;
	}
	Me->HeroId = HeroId;
	BroadcastLobby();
	return true;
}

bool FBSNetHostSession::SetOptions(const FBSNetOptions& Options)
{
	FBSNetOptions Next = Options;
	if (Next.IsPvp())
	{
		Next.Map = FBSNetCatalog::Pvp();   // la carte est celle du mode
	}
	else if (Next.Map.IsEmpty() || Next.Map == FBSNetCatalog::Pvp())
	{
		Next.Map = Lobby.Options.IsPvp() || Lobby.Options.Map.IsEmpty() ? Catalog.DefaultMap : Lobby.Options.Map;
	}
	Next.Tidy(Catalog);
	if (State != EBSNetState::Hosting || !Next.Valid(Catalog))
	{
		return false;
	}
	Lobby.Options = Next;
	BroadcastLobby();
	return true;
}

bool FBSNetHostSession::Start(int32 Seed)
{
	if (State != EBSNetState::Hosting || !Lobby.Options.Valid(Catalog))
	{
		return false;
	}
	FBSNetLobby Table = Lobby;
	if (Table.Options.IsPvp())
	{
		Table.FillWithBots(Config.MaxPlayers, Config.PvpBotHeroes);
	}
	Setup = FBSNetSetup();
	Setup.Seed = Seed;
	while (Setup.Seed == 0)
	{
		Setup.Seed = static_cast<int32>(Random.Next() & 0x7FFFFFFFu);
	}
	Setup.RunKey = static_cast<int32>(Random.Next() & 0x7FFFFFFFu);
	Setup.Options = Table.Options;
	Setup.Players = Table.Players;
	Setup.MySlot = FBSNetSlots::HostSlot;
	State = EBSNetState::Loading;
	bLaunched = false;
	const int64 WaitMs = static_cast<int64>(Config.ReadyTimeoutS * 1000.f);
	ReadyHardMs = Now + 2 * WaitMs;
	for (const int32 Slot : Slots.Guests())
	{
		FGuest& G = NewGuest(Slot);
		G.ReadyDeadlineMs = Now + WaitMs;
		Link.SetLoading(Slots.PeerOf(Slot), true);
		FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Setup);
		Setup.Write(W, Slot);
		SendTo(Slot, W);
	}
	CheckAllReady();
	return true;
}

void FBSNetHostSession::CheckAllReady()
{
	if (State != EBSNetState::Loading || bLaunched)
	{
		return;
	}
	if (DropLaunch())
	{
		return;
	}
	for (const int32 Slot : Slots.Guests())
	{
		const FGuest* G = FindGuest(Slot);
		if (G == nullptr || !G->bReady)
		{
			return;
		}
	}
	bLaunched = true;
	DropGhosts();
	Game.LoadArena(Setup);
}

bool FBSNetHostSession::DropLaunch()
{
	if (Slots.Guests().Num() > 0 || Setup.Players.Num() <= 1 || Setup.Options.IsPvp())
	{
		return false;
	}
	// Tous partis avant le départ : le salon rouvre, l'hôte ne part pas seul sans l'avoir voulu
	Note(FBSNetNotice::EKind::LaunchDropped);
	BackToLobby();
	return true;
}

TArray<int32> FBSNetHostSession::DropGhosts()
{
	TArray<int32> Gone;
	for (int32 I = Setup.Players.Num() - 1; I >= 0; --I)
	{
		if (!Setup.Players[I].bBot && !Slots.Has(Setup.Players[I].Slot))
		{
			Gone.Add(Setup.Players[I].Slot);
			// Au Débordement, un bot reprend sa place avec le même héros : les autres l'ont déjà assis
			if (Setup.Options.IsPvp()) { Setup.Players[I].bBot = true; }
			else { Setup.Players.RemoveAt(I); }
		}
	}
	return Gone;
}

void FBSNetHostSession::ReleaseSeat(int32 Slot, const TCHAR* Code)
{
	Slots.Release(Slot);
	DropGuest(Slot);
	Lobby.Players.RemoveAll([Slot](const FBSNetPlayer& P) { return P.Slot == Slot; });
	PvpRewind.Forget(Slot);
	Game.LeaveMatch(Slot);
	Note(FBSNetNotice::EKind::PlayerLeft, Slot, FString(Code));
}

// --- Entrée des invités ----------------------------------------------------------------------------------------------

void FBSNetHostSession::OnPeerConnected(int32 Peer)
{
	FLinkPeer P;
	P.Id = Peer;
	P.SinceMs = Now;
	P.RateMs = Now;
	Peers.Add(P);
}

void FBSNetHostSession::OnPeerDisconnected(int32 Peer, EBSNetBye Why)
{
	Peers.RemoveAll([Peer](const FLinkPeer& P) { return P.Id == Peer; });
	const int32 Slot = Slots.SlotOf(Peer);
	if (Slot < 1)
	{
		return;
	}
	if (State == EBSNetState::Running && Why == EBSNetBye::Left)
	{
		ReleaseSeat(Slot, TEXT("left"));   // parti exprès : ni minute d'attente, ni place gardée
		return;
	}
	if (State == EBSNetState::Running)
	{
		Slots.PeerLost(Peer, MatchTick);
		if (FGuest* G = FindGuest(Slot))
		{
			G->bCold = false;
			G->Marks.Reset();
		}
		PvpRewind.Forget(Slot);   // au Débordement, un bot tient sa place : ses coups sont jugés au présent
		Game.SetAbsent(Slot, true);
		Game.SetScreenOpen(Slot, false, false);
		Game.SetScreenOpen(Slot, true, false);
		Note(FBSNetNotice::EKind::PlayerCut, Slot, FString(TEXT("disconnected")));
		return;
	}
	Slots.Release(Slot);
	DropGuest(Slot);
	Lobby.Players.RemoveAll([Slot](const FBSNetPlayer& P) { return P.Slot == Slot; });
	Note(FBSNetNotice::EKind::PlayerLeft, Slot, FString(Why == EBSNetBye::Left ? TEXT("left") : TEXT("disconnected")));
	BroadcastLobby();
	CheckAllReady();
}

void FBSNetHostSession::OnHello(int32 Peer, FBSNetReader& R)
{
	FLinkPeer* P = FindPeer(Peer);
	if (P == nullptr || P->bRefused || Slots.SlotOf(Peer) > 0)
	{
		return;   // déjà accepté, ou sur le point d'être coupé
	}
	if (++P->Hellos > Config.AuthMessagesMax)
	{
		++Counters.Refused;
		CutLater(Peer);
		return;
	}
	FBSNetHello Hello;
	Hello.Read(R);
	FBSNetVerdict Verdict = BSNetHandshake::Check(Hello, Build);
	int32 Slot = -1;
	bool bBack = false;
	if (Verdict.IsOk() && State == EBSNetState::Running && Hello.bRejoin)
	{
		bBack = Slots.TryRejoin(Peer, Hello.RejoinSlot, Hello.Secret, MatchTick);
		Slot = bBack ? Hello.RejoinSlot : -1;
		if (!bBack)
		{
			// Bon secret, mais place encore tenue par une liaison que l'hôte croit vivante : jamais d'expulsion sur la
			// foi du secret, l'invité réessaie quand l'hôte aura vu la coupure
			const bool bBusy = !Slots.IsAbsent(Hello.RejoinSlot) && Slots.HoldsSecret(Hello.RejoinSlot, Hello.Secret);
			Verdict = BSNetHandshake::Refuse(bBusy ? BSNetHandshake::RejoinBusy() : BSNetHandshake::BadRejoin());
		}
	}
	else if (Verdict.IsOk() && State != EBSNetState::Hosting)
	{
		Verdict = BSNetHandshake::Refuse(BSNetHandshake::InProgress());
	}
	else if (Verdict.IsOk())
	{
		Slot = Slots.Accept(Peer);
		if (Slot < 0)
		{
			Verdict = BSNetHandshake::Refuse(BSNetHandshake::Full(), FString(), FString::FromInt(Config.MaxPlayers));
		}
	}
	if (!Verdict.IsOk())
	{
		Refuse(*P, Verdict);
		return;
	}
	FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Accept);
	W.U16(Build.Protocol);
	W.U8(Slot);
	W.Blob(Slots.SecretOf(Slot));
	SendTo(Slot, W);
	if (!bBack)
	{
		FBSNetPlayer Player;
		Player.Slot = Slot;
		Player.HeroId = Catalog.ValidHero(Hello.HeroId) ? Hello.HeroId : Catalog.Heroes[0];
		Player.Name = BSNetName::Clean(Hello.Name);
		Lobby.Players.Add(Player);
		Lobby.Players.Sort([](const FBSNetPlayer& A, const FBSNetPlayer& B) { return A.Slot < B.Slot; });
		Note(FBSNetNotice::EKind::PlayerJoined, Slot);
		BroadcastLobby();
	}
	else if (Hello.bCold)
	{
		BeginCold(Slot);
	}
	else
	{
		ResumeGuest(Slot, false);
	}
}

// --- Reprise ---------------------------------------------------------------------------------------------------------

void FBSNetHostSession::SendImage(int32 Slot)
{
	FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Image);
	W.Raw(BSNetEvents::EncodeBatch(Replicator.FullImage(static_cast<uint32>(MatchTick)), Config.BoundsMin, Config.BoundsMax));
	SendTo(Slot, W);
	++Counters.ImagesSent;
}

void FBSNetHostSession::ResumeGuest(int32 Slot, bool bCold)
{
	NewGuest(Slot).bReady = true;
	Game.SetAbsent(Slot, false);
	Link.SetLoading(Slots.PeerOf(Slot), false);
	SendImage(Slot);
	if (!bCold)
	{
		// La réponse à un choix a pu se perdre avec l'ancienne liaison : la liste complète, avant les offres encore ouvertes
		SendItems(Slot, true);
	}
	for (const FBSNetOffer& Offer : Game.OpenOffers(Slot))
	{
		SendOffer(Slot, Offer);
	}
	ShopChanged(Slot);   // même fermé : celui d'avant la coupure n'a plus cours
	Note(FBSNetNotice::EKind::PlayerBack, Slot);
}

void FBSNetHostSession::BeginCold(int32 Slot)
{
	FGuest& G = NewGuest(Slot);
	G.bCold = true;
	G.ReadyDeadlineMs = Now + static_cast<int64>(2.f * Config.ReadyTimeoutS * 1000.f);
	Link.SetLoading(Slots.PeerOf(Slot), true);
	FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Setup);
	Setup.Write(W, Slot);
	SendTo(Slot, W);
}

FBSNetGo FBSNetHostSession::GoInfo() const
{
	FBSNetGo Go;
	Go.Slots = Game.HeroSlots();
	Go.Mutators = Game.Mutators();
	return Go;
}

void FBSNetHostSession::FinishCold(int32 Slot)
{
	FBSNetGo Go = GoInfo();
	Go.bResume = true;
	Go.Hero = Game.SaveHero(Slot);
	FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Go);
	Go.Write(W);
	SendTo(Slot, W);
	ResumeGuest(Slot, true);   // ses objets sont déjà dans « go »
}

// --- Partie ----------------------------------------------------------------------------------------------------------

void FBSNetHostSession::ArenaReady(int64 Tick)
{
	if (State != EBSNetState::Loading || !bLaunched || DropLaunch())
	{
		return;
	}
	MatchTick = Tick;
	Replicator = FBSNetReplicator(Config);
	PvpRewind.Reset();
	Rate = FBSNetSendRate();
	Rate.Hz = Config.SnapshotHz;
	RateNextMs = Now + 1000;
	bWorld = true;
	State = EBSNetState::Running;
	for (const int32 Slot : DropGhosts())
	{
		Game.LeaveMatch(Slot);   // parti pendant que l'hôte chargeait : son héros est déjà assis, personne ne le jouera
	}
	FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Go);
	GoInfo().Write(W);
	for (const int32 Slot : Slots.Guests())
	{
		Link.SetLoading(Slots.PeerOf(Slot), false);
		SendTo(Slot, W);
	}
}

void FBSNetHostSession::BeginTick(int64 Tick)
{
	if (State != EBSNetState::Running)
	{
		return;
	}
	MatchTick = Tick;
	BSNetHostInputRules::FTuning Tuning;
	Tuning.JitterTicks = Config.PredictionJitterTicks;
	Tuning.CatchupAbove = Config.CatchupAbove;
	Tuning.HoldMaxTicks = Config.HoldMaxTicks;
	Tuning.BudgetMargin = Config.InputStepBudgetMargin;
	for (FGuest& G : Guests)
	{
		if (Slots.IsAbsent(G.Slot) || G.bCold)
		{
			FBSNetHostInputs Idle;
			Idle.Frames.Add(FBSNetInputFrame());
			Game.SubmitInput(G.Slot, Idle);
			continue;
		}
		const bool bPredicted = Config.PredictionHeroes.Contains(Game.HeroOf(G.Slot));
		const FBSNetHostInputs Inputs = BSNetHostInputRules::Take(G.Rx, bPredicted, G.Held, Tuning);
		G.Held = Inputs.Held;
		for (const FBSNetInputFrame& F : Inputs.Frames)
		{
			G.LastInputTick = F.Tick;
			Replicator.NoteFrame(G.Slot, F);
		}
		Game.SubmitInput(G.Slot, Inputs);
		G.DepthSum += G.Rx.Pending();
		++G.DepthTicks;
		G.Starved += Inputs.Frames.Num() == 0 ? 1 : 0;
	}
	for (const int32 Slot : Slots.Expire(Tick))
	{
		ReleaseSeat(Slot, TEXT("timeout"));
	}
}

void FBSNetHostSession::EndTick(int64 Tick)
{
	if (State != EBSNetState::Running)
	{
		return;
	}
	if (Tick % FMath::Max(FBSNetConfig::TickHz / FMath::Max(Rate.Hz, 1), 1) == 0)
	{
		SendWorld(Tick);
		SendMarks();
	}
	if (Tick % SlotStateEvery == 0)
	{
		SendSlotStates(Tick);
	}
}

void FBSNetHostSession::SendWorld(int64 Tick)
{
	TArray<FBSNetHeroState> Heroes;
	TArray<FBSNetEntityState> Entities;
	Game.ReadWorld(Heroes, Entities);
	const FBSNetFrameOut Out = Replicator.Build(static_cast<uint32>(Tick), Heroes, Entities);
	// Au tick d'une empreinte, un lot part même vide : l'invité la compare à l'état de CE tick
	const bool bBatch = Out.HasBatch() || Tick % FBSNetReplicator::HashEvery == 0;
	FBSNetWriter Batch = BSNetHostImpl::Head(EBSNetMsg::Batch);
	Batch.Raw(BSNetEvents::EncodeBatch(Out.Batch, Config.BoundsMin, Config.BoundsMax));
	FBSNetWriter Snap = BSNetHostImpl::Head(EBSNetMsg::Snapshot);
	Snap.Raw(Out.Snapshot);
	for (FGuest& G : Guests)
	{
		const int32 Peer = Slots.PeerOf(G.Slot);
		if (Peer <= 0 || G.bCold)
		{
			continue;
		}
		if (bBatch)
		{
			Link.Send(Peer, EBSNetChannel::Reliable, Batch.Bytes);
		}
		Link.Send(Peer, EBSNetChannel::World, Snap.Bytes);
		FBSNetAck Ack;
		if (G.LastInputTick >= 0 && Game.ReadAck(G.Slot, Ack))
		{
			Ack.Tick = static_cast<uint32>(G.LastInputTick);
			Ack.Depth = static_cast<double>(G.DepthSum) / static_cast<double>(FMath::Max(G.DepthTicks, 1));
			Ack.Starved = G.Starved;
			FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Ack);
			W.Raw(Ack.Encode());
			Link.Send(Peer, EBSNetChannel::World, W.Bytes);
		}
		G.DepthSum = 0;
		G.DepthTicks = 0;
		G.Starved = 0;
	}
}

void FBSNetHostSession::SendMarks()
{
	for (FGuest& G : Guests)
	{
		if (Slots.PeerOf(G.Slot) <= 0 || G.bCold)
		{
			continue;
		}
		const TArray<FBSNetMark> Current = Game.ReadMarks(G.Slot);
		const TArray<FBSNetMark> Diff = BSNetMarks::Diff(G.Marks, Current);
		if (Diff.Num() > 0)
		{
			FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Marks);
			BSNetMarks::Write(W, Diff);
			SendTo(G.Slot, W);
			G.Marks = Current;
		}
	}
}

void FBSNetHostSession::SendSlotStates(int64 Tick)
{
	for (FGuest& G : Guests)
	{
		if (Slots.PeerOf(G.Slot) <= 0 || G.bCold)
		{
			continue;
		}
		FBSNetSlotState Current = Game.ReadSlot(G.Slot);
		Current.LeadTicks = G.Known.LeadTicks;
		if (Setup.Options.IsPvp() && G.LastInputTick >= 0)
		{
			const int32 Lead = static_cast<int32>(G.LastInputTick - Tick);
			if (Current.LeadTicks == FBSNetSlotState::NoLead || FMath::Abs(Lead - Current.LeadTicks) >= LeadStep)
			{
				Current.LeadTicks = Lead;
			}
		}
		const int32 Groups = G.bKnown ? Current.Changed(G.Known) : static_cast<int32>(FBSNetSlotState::All);
		if (Groups != 0)
		{
			FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::SlotState);
			Current.Write(W, Groups);
			SendTo(G.Slot, W);
			G.Known = Current;
			G.bKnown = true;
		}
	}
}

void FBSNetHostSession::MatchEnded(const FBSNetEnded& Result)
{
	if (State != EBSNetState::Running)
	{
		return;
	}
	SendWorld(MatchTick);   // derniers événements (mort du boss) avant l'écran de fin
	for (const int32 Slot : Slots.Guests())
	{
		FBSNetEnded Mine = Result;
		Mine.Run = Game.ReadRun(Slot);
		FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Ended);
		Mine.Write(W);
		SendTo(Slot, W);
	}
	if (Result.Result == FBSNetEnded::EResult::Abandoned)
	{
		Close();
		return;
	}
	BackToLobby();
}

void FBSNetHostSession::BackToLobby()
{
	for (const int32 Slot : Slots.All())
	{
		if (Slots.IsAbsent(Slot))
		{
			Slots.Release(Slot);   // coupé pendant la partie : sa place se libère
			Lobby.Players.RemoveAll([Slot](const FBSNetPlayer& P) { return P.Slot == Slot; });
			Note(FBSNetNotice::EKind::PlayerLeft, Slot, FString(TEXT("disconnected")));
		}
	}
	for (FBSNetPlayer& P : Lobby.Players)
	{
		P.bReady = false;
	}
	ClearMatch();
	State = EBSNetState::Hosting;
	Game.ShowLobby();
	BroadcastLobby();
}

void FBSNetHostSession::ClearMatch()
{
	Guests.Reset();
	Setup = FBSNetSetup();
	bWorld = false;
	bLaunched = false;
}

// --- Offres, étal, signaux -------------------------------------------------------------------------------------------

void FBSNetHostSession::SendOffer(int32 Slot, const FBSNetOffer& Offer)
{
	FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Offer);
	Offer.Write(W);
	SendTo(Slot, W);
}

void FBSNetHostSession::OfferChanged(int32 Slot, int32 OfferId)
{
	if (State != EBSNetState::Running || Slots.PeerOf(Slot) <= 0)
	{
		return;
	}
	for (const FBSNetOffer& Offer : Game.OpenOffers(Slot))
	{
		if (Offer.Id == OfferId)
		{
			SendOffer(Slot, Offer);
		}
	}
}

void FBSNetHostSession::ItemsChanged(int32 Slot)
{
	if (State == EBSNetState::Running && Slots.PeerOf(Slot) > 0)
	{
		SendItems(Slot, false);
	}
}

void FBSNetHostSession::SendItems(int32 Slot, bool bFresh)
{
	FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Items);
	W.Bool(bFresh);
	BSNetCards::Write(W, Game.SaveHero(Slot).Items);
	SendTo(Slot, W);
}

void FBSNetHostSession::ShopChanged(int32 Slot)
{
	if (State != EBSNetState::Running || Slots.PeerOf(Slot) <= 0)
	{
		return;
	}
	FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Shop);
	Game.ReadShop(Slot).Write(W);
	SendTo(Slot, W);
}

void FBSNetHostSession::SendAnswer(int32 Slot, const FBSNetRequest& R, const FString& Reason)
{
	Counters.RefusedRequests += Reason.IsEmpty() ? 0 : 1;
	FBSNetAnswer A;
	A.Kind = R.Kind;
	A.Id = R.Id;
	A.Index = R.Index;
	A.Reason = Reason;
	FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Answer);
	A.Write(W);
	SendTo(Slot, W);
}

void FBSNetHostSession::BroadcastSignal(const FBSNetSignal& Signal)
{
	FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Signal);
	Signal.Write(W);
	for (const int32 Slot : Slots.Guests())
	{
		if (Slot != Signal.Slot && ShareSignals(Slot, Signal.Slot))
		{
			SendTo(Slot, W);
		}
	}
}

bool FBSNetHostSession::ShareSignals(int32 A, int32 B) const
{
	// Au Débordement, montrer un point à son allié ne doit rien apprendre à l'adversaire
	return !Setup.Options.IsPvp() || BSPvpTeams::ForSlot(A) == BSPvpTeams::ForSlot(B);
}

void FBSNetHostSession::SendSignal(const FBSNetSignal& Signal)
{
	if (State != EBSNetState::Running || Now - HostSignalMs < Catalog.SignalCooldownMs)
	{
		return;
	}
	HostSignalMs = Now;
	FBSNetSignal Mine = Signal;
	Mine.Slot = FBSNetSlots::HostSlot;
	BroadcastSignal(Mine);
}

void FBSNetHostSession::OnOfferChoice(int32 Slot, const FBSNetRequest& R)
{
	// L'offre doit être celle de CET emplacement et encore ouverte, avant tout « stale » : sinon les cartes d'un autre
	// joueur partiraient chez cet invité
	FString Reason(TEXT("unknown_offer"));
	bool bResend = false;
	for (const FBSNetOffer& Offer : Game.OpenOffers(Slot))
	{
		if (Offer.Id != R.Id)
		{
			continue;
		}
		if (R.Index < 0 || R.Index >= Offer.Cards.Num() || Offer.Cards[R.Index].Id != R.Text)
		{
			Reason = FString(TEXT("stale"));   // la carte vue par l'invité n'est plus celle de l'hôte
			bResend = true;
			break;
		}
		Reason = Game.ChooseOffer(Slot, R.Id, R.Index);
		if (Reason == FString(TEXT("maxed")))
		{
			Game.RefreshOffer(Slot, R.Id);
			bResend = true;
		}
		break;
	}
	if (bResend)
	{
		OfferChanged(Slot, R.Id);   // les cartes de l'hôte partent avant la réponse
	}
	SendAnswer(Slot, R, Reason);
}

void FBSNetHostSession::OnRequest(int32 Slot, const FBSNetRequest& R)
{
	FGuest* G = FindGuest(Slot);
	if (G == nullptr || G->bCold)
	{
		return;
	}
	switch (R.Kind)
	{
	case FBSNetRequest::EKind::OfferChoice:
		OnOfferChoice(Slot, R);
		break;
	case FBSNetRequest::EKind::Reroll:
	{
		const FString Reason = Game.Reroll(Slot, R.Id);
		SendSlotStates(MatchTick);   // refus restants d'abord : l'écran relit le compte avec les nouvelles cartes
		if (Reason.IsEmpty())
		{
			OfferChanged(Slot, R.Id);
		}
		SendAnswer(Slot, R, Reason);
		break;
	}
	case FBSNetRequest::EKind::OfferShown:
	case FBSNetRequest::EKind::ForgeShown:
		Game.SetScreenOpen(Slot, R.Kind == FBSNetRequest::EKind::ForgeShown, R.bOn);
		break;
	case FBSNetRequest::EKind::ForgeBuy:
	{
		const FString Reason = Game.BuyAtForge(Slot, R.Extra.IsEmpty() ? R.Text : R.Text + TEXT("|") + R.Extra);
		SendSlotStates(MatchTick);   // bourse et rangs d'abord : l'écran répond sur les bons chiffres
		SendAnswer(Slot, R, Reason);
		break;
	}
	case FBSNetRequest::EKind::MerchantBuy:
	{
		const FBSNetShop Shop = Game.ReadShop(Slot);
		const bool bSame = Shop.bOpen && R.Index >= 0 && R.Index < Shop.Stock.Num() && Shop.Stock[R.Index].Card.Id == R.Text;
		const FString Reason = bSame ? Game.BuyAtMerchant(Slot, R.Index) : FString(TEXT("stale"));
		ShopChanged(Slot);
		SendAnswer(Slot, R, Reason);
		break;
	}
	case FBSNetRequest::EKind::Signal:
	{
		if (Now - G->SignalMs < Catalog.SignalCooldownMs)
		{
			++Counters.RefusedRequests;
			break;
		}
		G->SignalMs = Now;
		FBSNetSignal Theirs = R.Sig;
		Theirs.Slot = Slot;   // jamais celui du message
		if (ShareSignals(FBSNetSlots::HostSlot, Slot)) { Game.ShowSignal(Theirs); }
		BroadcastSignal(Theirs);
		break;
	}
	case FBSNetRequest::EKind::PvpSend:
		SendAnswer(Slot, R, Setup.Options.IsPvp() ? Game.SendPvp(Slot, R.Text, R.Extra) : FString(TEXT("unknown")));
		break;
	case FBSNetRequest::EKind::Interact:
		SendAnswer(Slot, R, Game.PressInteract(Slot));
		break;
	default:
		break;
	}
}

// --- Réception -------------------------------------------------------------------------------------------------------

void FBSNetHostSession::OnPeerMessage(int32 Peer, EBSNetChannel Channel, const TArray<uint8>& Bytes)
{
	FLinkPeer* P = FindPeer(Peer);
	if (P == nullptr || P->bRefused || State == EBSNetState::Offline)
	{
		return;
	}
	FBSNetReader R(Bytes);
	const EBSNetMsg Type = static_cast<EBSNetMsg>(R.U8());
	if (Now - P->RateMs >= 1000)
	{
		P->RateMs = Now;
		P->InputCount = 0;
		P->ReliableCount = 0;
		P->PongCount = 0;
	}
	const bool bInput = Channel == EBSNetChannel::Input && Type == EBSNetMsg::Input;
	const bool bPong = Channel == EBSNetChannel::Input && Type == EBSNetMsg::Pong;
	int32& Count = bInput ? P->InputCount : bPong ? P->PongCount : P->ReliableCount;
	if (++Count > (bInput ? Config.InputPacketsPerSMax : Config.ReliablePerSMax))
	{
		++Counters.RateLimited;
		return;
	}
	if (Type == EBSNetMsg::Hello && Channel == EBSNetChannel::Reliable)
	{
		OnHello(Peer, R);
		return;
	}
	const int32 Slot = Slots.SlotOf(Peer);
	if (Slot < 1)
	{
		++Counters.UnknownSender;
		return;
	}
	FGuest* G = FindGuest(Slot);
	const bool bRunning = State == EBSNetState::Running && G != nullptr;
	if (bInput)
	{
		if (bRunning && !G->bCold)
		{
			TArray<uint8> Packet;
			while (R.Left() > 0)
			{
				Packet.Add(static_cast<uint8>(R.U8()));
			}
			G->Rx.Receive(Packet, MatchTick);
		}
		return;
	}
	if (bPong)
	{
		const int32 Seq = R.U16();
		if (bRunning && R.Done())
		{
			OnPong(*G, Seq);
		}
		return;
	}
	if (Channel != EBSNetChannel::Reliable)
	{
		++Counters.Malformed;
		return;
	}
	switch (Type)
	{
	case EBSNetMsg::Choice:
	{
		const FString HeroId = R.Text(32);
		const bool bReady = R.Bool();
		const int32 Seen = R.U8();
		const int32 Due = R.U8();
		FBSNetPlayer* Player = Lobby.Find(Slot);
		if (R.Done() && State == EBSNetState::Hosting && Player != nullptr && Catalog.ValidHero(HeroId))
		{
			Player->HeroId = HeroId;
			Player->bReady = bReady;
			Player->SeenBosses = Seen;
			Player->Promise = Due;
			BroadcastLobby();
		}
		break;
	}
	case EBSNetMsg::Loading:
		if (State == EBSNetState::Loading && G != nullptr && !G->bReady)
		{
			G->ReadyDeadlineMs = FMath::Min(Now + static_cast<int64>(Config.ReadyTimeoutS * 1000.f), ReadyHardMs);
		}
		break;
	case EBSNetMsg::Ready:
		if (bRunning && G->bCold)
		{
			FinishCold(Slot);
		}
		else if (State == EBSNetState::Loading && G != nullptr)
		{
			G->bReady = true;
			CheckAllReady();
		}
		break;
	case EBSNetMsg::ImageRequest:
		if (bRunning && !G->bCold)
		{
			if (Now - G->ImageMs < static_cast<int64>(Config.ImageRequestCooldownS * 1000.f))
			{
				++Counters.ImagesRefused;
				break;
			}
			G->ImageMs = Now;
			SendImage(Slot);
		}
		break;
	case EBSNetMsg::Request:
	{
		FBSNetRequest Request;
		if (!Request.Read(R, Catalog.SignalBoundM))
		{
			++Counters.Malformed;
		}
		else if (bRunning)
		{
			OnRequest(Slot, Request);
		}
		break;
	}
	default:
		++Counters.Malformed;
		break;
	}
}

void FBSNetHostSession::OnPong(FGuest& G, int32 Seq)
{
	for (int32 I = 0; I < G.Pings.Num(); ++I)
	{
		if (G.Pings[I].Seq == Seq)
		{
			const double Rtt = static_cast<double>(Now - G.Pings[I].AtMs);
			G.Pings.RemoveAt(I);
			G.RttMs = G.bRtt ? G.RttMs + (Rtt - G.RttMs) * 0.2 : Rtt;
			G.bRtt = true;
			PvpRewind.SetRtt(G.Slot, G.RttMs, Rate.Hz);
			return;
		}
	}
	++Counters.BadPongs;   // un pong inventé ne change jamais le recul accordé
}

// --- Temps -----------------------------------------------------------------------------------------------------------

void FBSNetHostSession::Tick(int64 NowMs)
{
	Now = NowMs;
	TArray<int32> Cut;
	for (FLinkPeer& P : Peers)
	{
		if (P.CutAtMs < 0 && Slots.SlotOf(P.Id) < 1 && Now - P.SinceMs > static_cast<int64>(Config.AuthTimeoutS * 1000.f))
		{
			P.CutAtMs = Now;   // connecté sans se présenter
		}
		if (P.CutAtMs >= 0 && Now >= P.CutAtMs)
		{
			Cut.Add(P.Id);
		}
	}
	for (const int32 Peer : Cut)
	{
		Link.Disconnect(Peer, EBSNetBye::Left);
		Peers.RemoveAll([Peer](const FLinkPeer& P) { return P.Id == Peer; });
	}
	if (State == EBSNetState::Loading && !bLaunched)
	{
		bool bKicked = false;
		for (const int32 Slot : Slots.Guests())
		{
			const FGuest* G = FindGuest(Slot);
			if (G == nullptr || (!G->bReady && Now >= G->ReadyDeadlineMs))
			{
				Kick(Slot, TEXT("ready_timeout"));
				bKicked = true;
			}
		}
		if (bKicked)
		{
			CheckAllReady();
		}
	}
	if (State != EBSNetState::Running)
	{
		return;
	}
	for (const int32 Slot : Slots.Guests())
	{
		const FGuest* G = FindGuest(Slot);
		if (G != nullptr && G->bCold && Now >= G->ReadyDeadlineMs)
		{
			Kick(Slot, TEXT("start_timeout"));
			Game.LeaveMatch(Slot);
		}
	}
	if (Now >= RateNextMs)
	{
		RateNextMs = Now + 1000;
		double WorstLoss = 0.0;
		double WorstRtt = 0.0;
		for (const int32 Slot : Slots.Guests())
		{
			double Loss = 0.0;
			double Rtt = 0.0;
			if (Link.Quality(Slots.PeerOf(Slot), Loss, Rtt))
			{
				WorstLoss = FMath::Max(WorstLoss, Loss);
				WorstRtt = FMath::Max(WorstRtt, Rtt);
			}
		}
		Rate.OnSecond(WorstLoss, BSNetWire::RoundAway(WorstRtt), Config);
	}
	if (Setup.Options.IsPvp() && Now >= PingNextMs)
	{
		PingNextMs = Now + FMath::Max(Config.PvpPingMs, 16);
		PingSeq = (PingSeq + 1) & 0xFFFF;
		for (FGuest& G : Guests)
		{
			const int32 Peer = Slots.PeerOf(G.Slot);
			if (Peer <= 0 || G.bCold)
			{
				continue;
			}
			const int64 Oldest = Now - PingKeepMs;
			G.Pings.RemoveAll([Oldest](const FPing& P) { return P.AtMs < Oldest; });
			FPing Sent;
			Sent.Seq = PingSeq;
			Sent.AtMs = Now;
			G.Pings.Add(Sent);
			FBSNetWriter W = BSNetHostImpl::Head(EBSNetMsg::Ping);
			W.U16(PingSeq);
			W.U16(FMath::Clamp(BSNetWire::RoundAway(G.RttMs), 0, 5000));
			Link.Send(Peer, EBSNetChannel::World, W.Bytes);
		}
	}
}
