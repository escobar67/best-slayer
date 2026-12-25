#include "Net/BSNetGuestSession.h"
#include "Net/BSNetWire.h"

namespace BSNetGuestImpl
{
	FBSNetWriter Head(EBSNetMsg Type)
	{
		FBSNetWriter W;
		W.U8(static_cast<int32>(Type));
		return W;
	}

	/** Le message sans son premier octet. */
	TArray<uint8> Body(const TArray<uint8>& Bytes)
	{
		TArray<uint8> Out;
		for (int32 I = 1; I < Bytes.Num(); ++I)
		{
			Out.Add(Bytes[I]);
		}
		return Out;
	}

	bool SameBytes(const TArray<uint8>& A, const TArray<uint8>& B)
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
}

FBSNetGuestSession::FBSNetGuestSession(IBSNetTransport& InLink, IBSNetGuestGame& InGame, const FBSNetConfig& InConfig,
	const FBSNetCatalog& InCatalog, const FBSNetBuild& InBuild)
	: Link(InLink), Game(InGame), Config(InConfig), Catalog(InCatalog), Build(InBuild)
{
	Sender.FramesPerPacket = Config.InputFramesPerPacket;
	Lobby.Options.Map = Catalog.DefaultMap;
}

void FBSNetGuestSession::Note(FBSNetNotice::EKind Kind, const FString& Code, const FString& Guest, const FString& Host)
{
	FBSNetNotice N;
	N.Kind = Kind;
	N.Slot = MySlot;
	N.Code = Code;
	N.Guest = Guest;
	N.Host = Host;
	Notices.Add(N);
}

TArray<FBSNetNotice> FBSNetGuestSession::TakeNotices()
{
	const TArray<FBSNetNotice> Out = Notices;
	Notices.Reset();
	return Out;
}

void FBSNetGuestSession::Send(const FBSNetWriter& W)
{
	if (bLinked)
	{
		Link.Send(IBSNetTransport::HostPeer, EBSNetChannel::Reliable, W.Bytes);
	}
}

// --- Entrée et sortie ------------------------------------------------------------------------------------------------

FString FBSNetGuestSession::Join(const FString& Text, const FString& HeroId, const FBSNetTicket* Saved, int64 NowMs, int64 NowUnix)
{
	if (State != EBSNetState::Offline)
	{
		return FString(TEXT("busy"));
	}
	const BSNetAddress::FTarget Parsed = BSNetAddress::Parse(Text, Config.Port);
	if (!Parsed.IsOk())
	{
		return Parsed.Error;
	}
	Now = NowMs;
	Target = Parsed.Key();
	HeroChoice = Catalog.ValidHero(HeroId) ? HeroId : Catalog.Heroes[0];
	bReadyChoice = false;
	MySlot = 0;
	Secret.Reset();
	bCold = Saved != nullptr && Saved->Usable(Target, NowUnix, FBSNetTicket::WindowS(Config), Build.DataVersion);
	if (bCold)
	{
		MySlot = Saved->Slot;
		Secret = Saved->Secret;
	}
	State = EBSNetState::Joining;
	DeadlineMs = Now + static_cast<int64>(Config.ConnectTimeoutS * 1000.f);
	Link.Connect(Target);
	return FString();
}

void FBSNetGuestSession::Leave()
{
	if (State == EBSNetState::Offline)
	{
		return;
	}
	if (State == EBSNetState::Running && Phase != EPhase::None)
	{
		Game.SettleLost(Mine.RunStats);   // liaison perdue, pas un abandon : les gains notés sont gardés
	}
	// Un retour qui n'a pas atteint l'hôte garde son billet : le joueur peut réessayer dans le délai de grâce
	if (!(bCold && State == EBSNetState::Joining))
	{
		Game.StoreTicket(nullptr);
	}
	Link.Disconnect(IBSNetTransport::HostPeer, EBSNetBye::Left);
	bLinked = false;
	State = EBSNetState::Offline;
	ClearMatch();
	Lobby = FBSNetLobby();
	Lobby.Options.Map = Catalog.DefaultMap;
	MySlot = 0;
	Secret.Reset();
	bCold = false;
	Game.ShowMenu();
}

void FBSNetGuestSession::LoseMatch(const FString& Code)
{
	if (State == EBSNetState::Running && Phase == EPhase::None)
	{
		Game.SettleLost(Mine.RunStats);   // en reprise, c'est Leave qui solde
	}
	Drop(Code);
}

void FBSNetGuestSession::Drop(const FString& Code, const FString& Guest, const FString& Host)
{
	Note(FBSNetNotice::EKind::Closed, Code, Guest, Host);
	Leave();
}

void FBSNetGuestSession::ClearMatch()
{
	Setup = FBSNetSetup();
	World = nullptr;
	Sender.Reset();
	Mine = FBSNetSlotState();
	Phase = EPhase::None;
	bArenaReady = false;
	bAwaitingImage = false;
	ImageAskedMs = 0;
	PendingSnapshot.Reset();
	HostRttMs = 0.0;
	TicketMs = 0;
}

void FBSNetGuestSession::OnPeerConnected(int32 Peer)
{
	bLinked = true;
	FBSNetHello Hello;
	Hello.Build = Build;
	Hello.HeroId = HeroChoice;
	Hello.Name = BSNetName::Clean(NameChoice);
	Hello.bRejoin = Phase == EPhase::Calling || bCold;
	Hello.RejoinSlot = MySlot;
	Hello.Secret = Secret;
	Hello.bCold = bCold;
	FBSNetWriter W = BSNetGuestImpl::Head(EBSNetMsg::Hello);
	Hello.Write(W);
	Send(W);
}

void FBSNetGuestSession::OnConnectFailed()
{
	if (Phase != EPhase::None)
	{
		return;   // essai suivant dans reconnect_retry_s
	}
	if (State == EBSNetState::Joining)
	{
		Drop(FString(bCold ? TEXT("rejoin_wait") : TEXT("connect_failed")));
	}
}

void FBSNetGuestSession::OnPeerDisconnected(int32 Peer, EBSNetBye Why)
{
	bLinked = false;
	if (Why == EBSNetBye::Left && State != EBSNetState::Offline)
	{
		LoseMatch(FString(TEXT("host_left")));   // l'hôte a fermé : le rappeler une minute ne servirait à rien
		return;
	}
	if (State == EBSNetState::Running)
	{
		if (Phase == EPhase::None)
		{
			BeginReconnect();
		}
		else
		{
			Phase = EPhase::Calling;   // coupé pendant la reprise elle-même : même échéance, on rappelle
			RetryMs = Now + static_cast<int64>(Config.ReconnectRetryS * 1000.f);
		}
	}
	else if (State != EBSNetState::Offline)
	{
		Drop(FString(TEXT("host_left")));
	}
}

// --- Coupure et reprise ----------------------------------------------------------------------------------------------

void FBSNetGuestSession::BeginReconnect()
{
	Phase = EPhase::Calling;
	DeadlineMs = Now + static_cast<int64>(Config.ReconnectGraceS * 1000.f);
	RetryMs = Now;
	++Counters.Reconnects;
	Note(FBSNetNotice::EKind::Reconnecting);
}

void FBSNetGuestSession::SimulateCut()
{
	if (State == EBSNetState::Running && Phase == EPhase::None)
	{
		Link.Disconnect(IBSNetTransport::HostPeer, EBSNetBye::Cut);
		OnPeerDisconnected(IBSNetTransport::HostPeer, EBSNetBye::Cut);
	}
}

void FBSNetGuestSession::GiveUp(const TCHAR* Code)
{
	Drop(FString(Code));
}

double FBSNetGuestSession::SecondsLeft() const
{
	return Phase == EPhase::None ? 0.0 : static_cast<double>(FMath::Max(DeadlineMs - Now, static_cast<int64>(0))) / 1000.0;
}

void FBSNetGuestSession::OnAccept(FBSNetReader& R)
{
	const int32 Protocol = R.U16();
	const int32 Slot = R.U8();
	const TArray<uint8> Given = R.Blob(FBSNetSlots::SecretBytes);
	if (!R.Done() || Protocol != Build.Protocol || Slot < 2 || Slot > Config.MaxPlayers || Given.Num() != FBSNetSlots::SecretBytes)
	{
		++Counters.Malformed;
		return;
	}
	const bool bSame = Slot == MySlot && BSNetGuestImpl::SameBytes(Given, Secret);
	const bool bReturning = Phase == EPhase::Calling;
	if (!bReturning && State != EBSNetState::Joining)
	{
		++Counters.Unexpected;
		return;
	}
	if (bReturning && bSame)
	{
		Phase = EPhase::WaitingImage;
		return;
	}
	MySlot = Slot;
	Secret = Given;
	if (bReturning)
	{
		// Coupé juste avant la fin de la partie : l'hôte, revenu au salon, accueille un nouveau venu. La partie manquée
		// compte comme perdue, avec les gains de la dernière vague notée
		Game.SettleLost(Mine.RunStats);
		ToLobby();
		return;
	}
	if (bCold && !bSame)
	{
		bCold = false;   // billet périmé : l'hôte prépare une nouvelle partie, entrée normale
		Game.StoreTicket(nullptr);
	}
	State = EBSNetState::Lobby;
	Note(FBSNetNotice::EKind::PlayerJoined);
}

void FBSNetGuestSession::OnRefuse(FBSNetReader& R)
{
	const int32 Protocol = R.U16();
	FString Code = R.Text(32);
	const FString Guest = R.Text(64);
	const FString Host = R.Text(64);
	if (Phase == EPhase::None && State != EBSNetState::Joining)
	{
		++Counters.Unexpected;
		return;
	}
	if (!R.Done())
	{
		Code = FString(Protocol != Build.Protocol ? BSNetHandshake::Protocol() : BSNetHandshake::Malformed());
	}
	const bool bBusy = Code == FString(BSNetHandshake::RejoinBusy());
	if (Phase != EPhase::None)
	{
		if (bBusy)
		{
			// L'hôte n'a pas encore vu la coupure : la place est à nous, on rappelle
			Phase = EPhase::Calling;
			Link.Disconnect(IBSNetTransport::HostPeer, EBSNetBye::Cut);
			bLinked = false;
			RetryMs = Now + static_cast<int64>(Config.ReconnectRetryS * 1000.f);
			return;
		}
		// Place plus gardée, partie finie, autre version : le joueur lit le vrai motif ; Leave solde ses gains
		Note(FBSNetNotice::EKind::Refused, Code, Guest, Host);
		Leave();
		return;
	}
	Note(FBSNetNotice::EKind::Refused, Code, Guest, Host);
	if (bCold && !bBusy)
	{
		bCold = false;   // place plus gardée : billet soldé par Leave
	}
	Leave();
}

// --- Salon et départ -------------------------------------------------------------------------------------------------

void FBSNetGuestSession::SendChoice()
{
	FBSNetWriter W = BSNetGuestImpl::Head(EBSNetMsg::Choice);
	W.Text(HeroChoice);
	W.Bool(bReadyChoice);
	W.U8(SeenBosses ? SeenBosses() & 0xFF : 0);
	W.U8(Promise ? Promise() & 0xFF : 0);
	Send(W);
}

bool FBSNetGuestSession::ChooseHero(const FString& HeroId)
{
	if (State != EBSNetState::Lobby || !Catalog.ValidHero(HeroId))
	{
		return false;
	}
	HeroChoice = HeroId;
	SendChoice();
	return true;
}

bool FBSNetGuestSession::SetReady(bool bReady)
{
	if (State != EBSNetState::Lobby)
	{
		return false;
	}
	bReadyChoice = bReady;
	SendChoice();
	return true;
}

void FBSNetGuestSession::ToLobby()
{
	ClearMatch();
	bReadyChoice = false;
	bCold = false;
	Game.StoreTicket(nullptr);
	State = EBSNetState::Lobby;
	Game.ShowLobby();
	Note(FBSNetNotice::EKind::LobbyChanged);
}

void FBSNetGuestSession::ArenaReady(FBSNetReplica* InWorld)
{
	if (State != EBSNetState::Loading || bArenaReady || InWorld == nullptr)
	{
		return;
	}
	World = InWorld;
	bArenaReady = true;
	TArray<int32> Slots;
	for (const FBSNetPlayer& P : Setup.Players)
	{
		Slots.Add(P.Slot);
	}
	World->SetHeroes(Slots, Config.PredictionHeroes.Contains(HeroChoice) ? MySlot : -1);
	Send(BSNetGuestImpl::Head(EBSNetMsg::Ready));
}

void FBSNetGuestSession::OnGo(FBSNetReader& R)
{
	FBSNetGo Go;
	if (!Go.Read(R) || World == nullptr)
	{
		++Counters.Malformed;
		Drop(FString(TEXT("bad_setup")));
		return;
	}
	World->SetHeroes(Go.Slots, Config.PredictionHeroes.Contains(HeroChoice) ? MySlot : -1);   // un invité renvoyé n'a pas de héros
	Link.SetLoading(IBSNetTransport::HostPeer, false);
	State = EBSNetState::Running;
	OfferScreen = ForgeScreen = FBSNetRequest();
	Game.BeginMatch(Go);
	if (Go.bResume)
	{
		bCold = false;
		Phase = EPhase::WaitingImage;
		DeadlineMs = Now + static_cast<int64>(2.f * Config.ReadyTimeoutS * 1000.f);
	}
	if (!Go.bResume)
	{
		PlayPending();   // en reprise, il attend l'image : sans elle, ses ennemis n'existent pas encore
	}
}

void FBSNetGuestSession::PlayPending()
{
	if (PendingSnapshot.Num() > 0 && World != nullptr)
	{
		World->OnSnapshot(PendingSnapshot, Now);
	}
	PendingSnapshot.Reset();
}

void FBSNetGuestSession::OnImage(const TArray<uint8>& Batch)
{
	const bool bResuming = Phase == EPhase::WaitingImage;
	if (State != EBSNetState::Running || World == nullptr || (!bResuming && !bAwaitingImage))
	{
		++Counters.Unexpected;
		return;
	}
	if (!World->OnBatch(Batch))
	{
		++Counters.Malformed;
		return;
	}
	bAwaitingImage = false;
	PlayPending();
	if (bResuming)
	{
		Phase = EPhase::None;
		Sender.Reset();
		Game.RestartPrediction();
		if (OfferScreen.bOn) { Request(FBSNetRequest(OfferScreen)); }
		if (ForgeScreen.bOn) { Request(FBSNetRequest(ForgeScreen)); }
		Note(FBSNetNotice::EKind::Resumed);
	}
}

// --- Partie ----------------------------------------------------------------------------------------------------------

void FBSNetGuestSession::SubmitFrame(const FBSNetInputFrame& Frame)
{
	if (State != EBSNetState::Running || Phase != EPhase::None)
	{
		return;
	}
	FBSNetWriter W = BSNetGuestImpl::Head(EBSNetMsg::Input);
	W.Raw(Sender.Push(Frame));
	Link.Send(IBSNetTransport::HostPeer, EBSNetChannel::Input, W.Bytes);
}

void FBSNetGuestSession::Request(const FBSNetRequest& R)
{
	// Un écran ouvert se retient même coupé : l'hôte l'oublie à la coupure, il est redit au retour
	if (R.Kind == FBSNetRequest::EKind::OfferShown) { OfferScreen = R; }
	if (R.Kind == FBSNetRequest::EKind::ForgeShown) { ForgeScreen = R; }
	if (State != EBSNetState::Running || Phase != EPhase::None)
	{
		return;
	}
	FBSNetWriter W = BSNetGuestImpl::Head(EBSNetMsg::Request);
	R.Write(W);
	Send(W);
}

double FBSNetGuestSession::RttMs() const
{
	double Loss = 0.0;
	double Rtt = 0.0;
	if (HostRttMs > 0.0)
	{
		return HostRttMs;
	}
	return Link.Quality(IBSNetTransport::HostPeer, Loss, Rtt) ? Rtt : 0.0;
}

double FBSNetGuestSession::PredictedHostTick(uint32 SimTick) const
{
	if (Mine.LeadTicks != FBSNetSlotState::NoLead)
	{
		return static_cast<double>(SimTick) + 1.0 - static_cast<double>(Mine.LeadTicks);
	}
	return World != nullptr ? World->Clock().ServerTick(Now) + RttMs() / FBSNetClock::TickMs : 0.0;
}

void FBSNetGuestSession::OnWorld(EBSNetMsg Type, const TArray<uint8>& Rest)
{
	if (Type == EBSNetMsg::Snapshot)
	{
		if (State == EBSNetState::Running && World != nullptr && Phase == EPhase::None)
		{
			World->OnSnapshot(Rest, Now);
		}
		else if (State == EBSNetState::Loading || Phase == EPhase::WaitingImage)
		{
			PendingSnapshot = Rest;   // arrivé avant « go » : gardé pour ne pas commencer sur une arène vide
		}
		return;
	}
	if (State != EBSNetState::Running || Phase != EPhase::None)
	{
		return;
	}
	if (Type == EBSNetMsg::Ack)
	{
		FBSNetAck Ack;
		if (Ack.Decode(Rest))
		{
			Game.OnAck(Ack);
		}
		else
		{
			++Counters.Malformed;
		}
	}
	else if (Type == EBSNetMsg::Ping)
	{
		FBSNetReader R(Rest);
		const int32 Seq = R.U16();
		const int32 Rtt = R.U16();
		if (!R.Done())
		{
			++Counters.Malformed;
			return;
		}
		HostRttMs = static_cast<double>(FMath::Min(Rtt, 5000));
		FBSNetWriter W = BSNetGuestImpl::Head(EBSNetMsg::Pong);
		W.U16(Seq);
		Link.Send(IBSNetTransport::HostPeer, EBSNetChannel::Input, W.Bytes);
	}
}

void FBSNetGuestSession::OnPeerMessage(int32 Peer, EBSNetChannel Channel, const TArray<uint8>& Bytes)
{
	if (State == EBSNetState::Offline)
	{
		return;
	}
	FBSNetReader R(Bytes);
	const EBSNetMsg Type = static_cast<EBSNetMsg>(R.U8());
	if (Channel != EBSNetChannel::Reliable)
	{
		OnWorld(Type, BSNetGuestImpl::Body(Bytes));
		return;
	}
	const bool bRunning = State == EBSNetState::Running && World != nullptr && Phase != EPhase::Calling;
	switch (Type)
	{
	case EBSNetMsg::Accept:
		OnAccept(R);
		break;
	case EBSNetMsg::Refuse:
		OnRefuse(R);
		break;
	case EBSNetMsg::Lobby:
	{
		Lobby.Read(R, Catalog, Config.MaxPlayers);
		Counters.Malformed += R.Ok() ? 0 : 1;
		const FBSNetPlayer* Me = Lobby.Find(MySlot);
		if (Me != nullptr && State == EBSNetState::Lobby)
		{
			Note(FBSNetNotice::EKind::LobbyChanged);
		}
		break;
	}
	case EBSNetMsg::Setup:
	{
		if (State != EBSNetState::Lobby)
		{
			++Counters.Unexpected;
			break;
		}
		FBSNetSetup Next;
		if (!Next.Read(R, Catalog, MySlot, Config.MaxPlayers))
		{
			++Counters.Malformed;
			Drop(FString(TEXT("bad_setup")));
			break;
		}
		ClearMatch();
		Setup = Next;
		for (const FBSNetPlayer& P : Setup.Players)
		{
			if (P.Slot == MySlot)
			{
				HeroChoice = P.HeroId;
			}
		}
		State = EBSNetState::Loading;
		// Plafond de l'hôte (2 délais) plus le chargement de sa propre arène : au-delà, « go » ne viendra plus
		DeadlineMs = Now + static_cast<int64>(3.f * Config.ReadyTimeoutS * 1000.f);
		// Un sixième de la limite dure reste au trajet et aux derniers réglages de l'arène
		ReadyByMs = Now + static_cast<int64>(2.f * Config.ReadyTimeoutS * 1000.f * 5.f / 6.f);
		BeatMs = Now;
		Link.SetLoading(IBSNetTransport::HostPeer, true);
		Game.LoadArena(Setup);
		break;
	}
	case EBSNetMsg::Go:
		if (State == EBSNetState::Loading)
		{
			OnGo(R);
		}
		break;
	case EBSNetMsg::Batch:
		if (bRunning && Phase == EPhase::None && !World->OnBatch(BSNetGuestImpl::Body(Bytes)))
		{
			++Counters.Malformed;
		}
		break;
	case EBSNetMsg::Image:
		OnImage(BSNetGuestImpl::Body(Bytes));
		break;
	case EBSNetMsg::SlotState:
		if (bRunning)
		{
			int32 Groups = 0;
			Mine.Read(R, Groups);
			if (Groups != 0)
			{
				Game.OnSlotState(Mine, Groups);
			}
		}
		break;
	case EBSNetMsg::Offer:
	{
		FBSNetOffer Offer;
		if (bRunning && Offer.Read(R))
		{
			Game.OnOffer(Offer);
		}
		break;
	}
	case EBSNetMsg::Items:
	{
		const bool bFresh = R.Bool();
		TArray<FBSNetCard> Items;
		if (bRunning && BSNetCards::Read(R, Items) && R.Done())
		{
			Game.OnItems(Items, bFresh);
		}
		break;
	}
	case EBSNetMsg::Shop:
	{
		FBSNetShop Shop;
		if (bRunning && Shop.Read(R))
		{
			Game.OnShop(Shop);
		}
		break;
	}
	case EBSNetMsg::Answer:
	{
		FBSNetAnswer Answer;
		if (bRunning && Answer.Read(R))
		{
			Game.OnAnswer(Answer);
		}
		break;
	}
	case EBSNetMsg::Marks:
	{
		TArray<FBSNetMark> Marks;
		if (bRunning && BSNetMarks::Read(R, Marks))
		{
			Game.OnMarks(Marks);
		}
		break;
	}
	case EBSNetMsg::Signal:
	{
		FBSNetSignal Signal;
		if (bRunning && Signal.Read(R, Catalog.SignalBoundM) && R.Done())
		{
			Game.OnSignal(Signal);
		}
		break;
	}
	case EBSNetMsg::Ended:
	{
		FBSNetEnded Ended;
		// En chargement : il revenait dans une partie qui vient de finir. Sans cela il attendrait un départ qui ne viendra plus
		if ((State != EBSNetState::Running && State != EBSNetState::Loading) || !Ended.Read(R))
		{
			++Counters.Unexpected;
			break;
		}
		Game.OnEnded(Ended);
		if (Ended.Result == FBSNetEnded::EResult::Abandoned)
		{
			Drop(FString(TEXT("host_left")));
		}
		else
		{
			ToLobby();
		}
		break;
	}
	case EBSNetMsg::Closed:
	{
		const FString Code = R.Text(32);
		LoseMatch(R.Done() ? Code : FString(TEXT("host_left")));
		break;
	}
	default:
		++Counters.Malformed;
		break;
	}
}

// --- Temps -----------------------------------------------------------------------------------------------------------

void FBSNetGuestSession::SaveTicket(int64 NowUnix)
{
	if (Now < TicketMs || Secret.Num() != FBSNetSlots::SecretBytes)
	{
		return;
	}
	TicketMs = Now + static_cast<int64>(Config.RejoinTicketPeriodS * 1000.f);
	FBSNetTicket T;
	T.Target = Target;
	T.Slot = MySlot;
	T.Secret = Secret;
	T.AliveUnix = NowUnix;
	T.DataVersion = Build.DataVersion;
	Game.StoreTicket(&T);
}

void FBSNetGuestSession::Tick(int64 NowMs, int64 NowUnix)
{
	Now = NowMs;
	if (State == EBSNetState::Joining && Now >= DeadlineMs)
	{
		Drop(FString(bCold ? TEXT("rejoin_wait") : TEXT("connect_failed")));
		return;
	}
	if (State == EBSNetState::Loading)
	{
		if (Now >= DeadlineMs)
		{
			Drop(FString(TEXT("start_timeout")));
			return;
		}
		if (!bArenaReady && Now - BeatMs >= static_cast<int64>(Config.ReadyTimeoutS * 250.f))
		{
			BeatMs = Now;
			Send(BSNetGuestImpl::Head(EBSNetMsg::Loading));   // signe de vie
		}
		return;
	}
	if (State != EBSNetState::Running)
	{
		return;
	}
	if (Phase != EPhase::None)
	{
		if (Now >= DeadlineMs)
		{
			GiveUp(TEXT("host_left"));
		}
		else if (Phase == EPhase::Calling && !bLinked && Now >= RetryMs)
		{
			RetryMs = Now + FMath::Max(static_cast<int64>(Config.ReconnectRetryS * 1000.f), static_cast<int64>(Config.ConnectTimeoutS * 1000.f));
			Link.Connect(Target);
		}
		return;
	}
	SaveTicket(NowUnix);
	const bool bMayAsk = !bAwaitingImage || Now - ImageAskedMs >= static_cast<int64>(Config.ImageRequestCooldownS * 1000.f);
	if (World != nullptr && bMayAsk && World->TakeResyncRequest())
	{
		ImageAskedMs = Now;
		bAwaitingImage = true;
		Send(BSNetGuestImpl::Head(EBSNetMsg::ImageRequest));
	}
}
