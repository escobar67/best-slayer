#include "Net/BSNetSubsystem.h"

#include "Arena/BSArenaStage.h"
#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Blueprint/UserWidget.h"
#include "Core/BSHearth.h"
#include "Core/BSProfileSubsystem.h"
#include "Core/BSSaveJson.h"
#include "Net/BSNetCareer.h"
#include "Presentation/BSBossStage.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Kismet/GameplayStatics.h"
#include "Loading/BSRunPreload.h"
#include "Match/BSMatchPlay.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Net/BSNetCode.h"
#include "Net/BSNetGuestGameMode.h"
#include "Net/BSNetOverlayWidget.h"
#include "Net/BSNetPvpGameMode.h"
#include "PvP/BSPvpMatchState.h"
#include "Net/BSNetSpace.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "UI/Menus/BSMenuHubActor.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UI/Menus/BSMenuTransit.h"

namespace BSNetSubsystemImpl
{
	/** Secours (s) : temps laissé au menu pour dire pourquoi la partie s'arrête et ramener à l'accueil. */
	constexpr double ReasonReadS = 6.0;
	/** Mauvais réseau simulé : bornes des options de lancement. */
	constexpr int32 LagMaxMs = 1000;
	constexpr float LossMax = 0.5f;
	/** Au-dessus du HUD (10-11), sous les cartes (20) et les menus (50) pendant une partie. */
	constexpr int32 MatchZ = 12;
	/** Les adresses de ce PC (Wi-Fi, tunnel) sont relues à ce rythme. */
	constexpr double SharesEveryS = 5.0;

	void NetCommand(const TArray<FString>& Args, UWorld* World)
	{
		if (UBSNetSubsystem* Net = UBSNetSubsystem::Of(World)) { Net->RunCommand(Args); }
	}

	FAutoConsoleCommandWithWorldAndArgs GNetCommand(TEXT("bs.Net"),
		TEXT("Jeu en ligne : host [port] | join <code ou adresse[:port]> | hero <id> | ready | unready | start | leave | status."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NetCommand));
}

// --- Vie du sous-système -------------------------------------------------------------------------------------------------

void UBSNetSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UBSProfileSubsystem>();
	SettleLeftRun();
	const TCHAR* Line = FCommandLine::Get();
	FString Text;
	if (FParse::Value(Line, TEXT("BSNet="), Text)) { bLaunchDone = false; }
	FParse::Value(Line, TEXT("BSNetExpect="), ExpectGuests);
	FParse::Value(Line, TEXT("BSNetLag="), FakeLagMs);
	FParse::Value(Line, TEXT("BSNetLoss="), FakeLoss);
	FakeLagMs = FMath::Clamp(FakeLagMs, 0, BSNetSubsystemImpl::LagMaxMs);
	FakeLoss = FMath::Clamp(FakeLoss, 0.f, BSNetSubsystemImpl::LossMax);
	if (FParse::Value(Line, TEXT("BSNetCut="), Text) && !Cut.Parse(Text))
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Réseau : -BSNetCut illisible, attendu T:D en secondes"));
	}
	MyName = BSNetFiles::ReadName();
	StepHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UBSNetSubsystem::Step), 0.f);
	PreHandle = FWorldDelegates::OnWorldPreActorTick.AddUObject(this, &UBSNetSubsystem::HandlePreTick);
	PostHandle = FWorldDelegates::OnWorldPostActorTick.AddUObject(this, &UBSNetSubsystem::HandlePostTick);
	CleanupHandle = FWorldDelegates::OnWorldCleanup.AddUObject(this, &UBSNetSubsystem::HandleWorldCleanup);
	RequestHandle = UBSMenuSubsystem::OnOnlineRequest().AddUObject(this, &UBSNetSubsystem::HandleOnlineRequest); // ouvre l'entrée « Coop en ligne »
}

void UBSNetSubsystem::Deinitialize()
{
	FTSTicker::RemoveTicker(StepHandle);
	FWorldDelegates::OnWorldPreActorTick.Remove(PreHandle);
	FWorldDelegates::OnWorldPostActorTick.Remove(PostHandle);
	FWorldDelegates::OnWorldCleanup.Remove(CleanupHandle);
	UBSMenuSubsystem::OnOnlineRequest().Remove(RequestHandle);
	if (UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get()) { Profile->OnClosing.Remove(ClosingHandle); }
	// Jeu fermé : les autres joueurs l'apprennent tout de suite, sans attendre un délai
	if (HostSession.IsValid()) { HostSession->Close(); }
	if (GuestSession.IsValid()) { GuestSession->Leave(); }
	Drop();
	DropWorlds();
	if (bDataOk) { FBSNetPortOpener::Finish(Config.UpnpStopWaitMs); }
	Super::Deinitialize();
}

UBSNetSubsystem* UBSNetSubsystem::Of(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	const UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
	return Game ? Game->GetSubsystem<UBSNetSubsystem>() : nullptr;
}

int64 UBSNetSubsystem::NowMs()
{
	return static_cast<int64>(FPlatformTime::Seconds() * 1000.0);
}

int64 UBSNetSubsystem::NowUnix()
{
	return FDateTime::UtcNow().ToUnixTimestamp();
}

UWorld* UBSNetSubsystem::PlayWorld() const
{
	const UGameInstance* Game = GetGameInstance();
	return Game ? Game->GetWorld() : nullptr;
}

bool UBSNetSubsystem::EnsureData()
{
	if (!bDataTried)
	{
		bDataTried = true;
		TArray<FString> Errors;
		const bool bRules = BSNetFiles::Load(Config, Catalog, Errors);
		const bool bBuild = BSNetFiles::LoadBuild(Build, Errors);
		bDataOk = bRules && bBuild;
		FString Why;
		Finder.Reset(BSNetSessions::Make(Config, Why));
		if (!Why.IsEmpty()) { UE_LOG(LogBestSlayer, Warning, TEXT("Réseau : %s"), *Why); }
		FBSFlatJson Hud;
		if (BSFlatJsonLoader::LoadDataFile(TEXT("hud.json"), Hud, Errors)) { SignalTuning.Load(Hud, Errors); }
		for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Error, TEXT("Réseau : %s"), *Error); }
	}
	return bDataOk;
}

const FBSMenuTexts& UBSNetSubsystem::GetTexts()
{
	if (!bTextsTried)
	{
		bTextsTried = true;
		FBSMenuFiles Files;
		TArray<FString> Errors;
		BSMenuDataLoader::LoadFiles(Files, Errors);
		Texts.ParsePo(Files.Po);
	}
	return Texts;
}

// --- Salon ---------------------------------------------------------------------------------------------------------------

void UBSNetSubsystem::Tell(const FString& TextKey, const TArray<FBSMenuOnlineArg>& Args)
{
	Told.Key = BSNetMenuView::NoticeKey(TextKey);
	Told.Args = Args;
	++Told.Serial;
}

FString UBSNetSubsystem::Fail(const FString& TextKey)
{
	Tell(TextKey);
	return GetTexts().Get(TextKey);
}

bool UBSNetSubsystem::OpenSocket(int32 Port, FString& OutError)
{
	Socket = MakeUnique<FBSNetUdpSocket>();
	FString Why;
	if (!Socket->Open(Port, Why))
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Réseau : prise fermée (%s)"), *Why);
		Socket.Reset();
		OutError = Fail(Port > 0 ? TEXT("net.status.host_failed") : TEXT("net.fail.bind_failed"));
		return false;
	}
	Socket->Fake.LagMs = FakeLagMs;
	Socket->Fake.Loss = FakeLoss;
	Link = MakeUnique<FBSNetUdpLink>(*Socket, Random, Config);
	return true;
}

FString UBSNetSubsystem::Host(int32 Port, const FString& HeroId)
{
	Leave();
	Drop();
	if (!EnsureData()) { return Fail(TEXT("net.status.host_failed")); }
	SearchSocket.Reset();
	OpenPort = Port > 0 ? Port : Config.Port;
	FString Error;
	bool bOpen = OpenSocket(OpenPort, Error);
	// Port pris (autre jeu sur ce poste) : les suivants, que le code sait dire
	for (int32 I = 1; !bOpen && Port <= 0 && I < BSNetCode::Ports; ++I)
	{
		OpenPort = Config.Port + I;
		bOpen = OpenSocket(OpenPort, Error);
	}
	if (!bOpen) { return Error; }
	TableSerial = Random.Next();
	SharesS = -100.0; // le port a pu changer, donc les codes
	DropWorlds();
	HostWorld = MakeUnique<FBSNetHostWorld>(*this);
	HostSession = MakeUnique<FBSNetHostSession>(*Link, *HostWorld, Random, Config, Catalog, Build);
	HostWorld->Bind(HostSession.Get());
	Link->Events = HostSession.Get();
	Link->Listen();
	HostSession->Open(HeroId, NowMs());
	HostSession->SetName(MyName);
	// Salon ouvert par une option de lancement : c'est un essai, il ne touche pas à la box
	FString Trial;
	if (Config.bUpnp && !FParse::Value(FCommandLine::Get(), TEXT("BSNet="), Trial)) { PortOpener.Start(OpenPort, Config); }
	Tell(FString());
	UE_LOG(LogBestSlayer, Log, TEXT("Réseau : salon ouvert sur le port %d"), OpenPort);
	return FString();
}

FString UBSNetSubsystem::Join(const FString& Address, const FString& HeroId)
{
	Leave();
	Drop();
	if (!EnsureData()) { return Fail(TEXT("net.notice.connect_failed")); }
	// L'adresse d'abord : une faute de frappe n'ouvre rien
	const FBSNetWay Way = Finder->Resolve(Address, NowMs());
	if (!Way.IsOk()) { return Fail(BSNetPlay::TextKey(Way.Error, false)); }
	SearchSocket.Reset();
	FString Error;
	if (!OpenSocket(0, Error)) { return Error; }
	DropWorlds();
	GuestWorld = MakeUnique<FBSNetGuestWorld>(*this, Config);
	GuestSession = MakeUnique<FBSNetGuestSession>(*Link, *GuestWorld, Config, Catalog, Build);
	GuestWorld->Bind(GuestSession.Get());
	GuestSession->SetName(MyName);
	GuestSession->SeenBosses = []()
	{
		int32 Mask = 0;
		UBSProfileSubsystem* Known = UBSProfileSubsystem::Get();
		for (int32 Bit = 0; Known && Bit < 8; ++Bit)
		{
			const FString Name = BSSaveJson::FromUtf8(FBSNetCareer::NameOf(FBSNetCareer::FirstBoss + Bit));
			if (!Name.IsEmpty() && Known->GetStore().IsGuideSeen(TCHAR_TO_UTF8(*UBSBossStage::SeenFlag(Name)))) { Mask |= 1 << Bit; }
		}
		return Mask;
	};
	GuestSession->Promise = []()
	{
		UBSProfileSubsystem* Mine = UBSProfileSubsystem::Get();
		return Mine ? BSHearth::PromiseRank(BSHearth::Promised(Mine->GetStore().Get()), Mine->GetStore().HearthData()) : 0;
	};
	Link->Events = GuestSession.Get();
	FBSNetTicket Ticket;
	const bool bTicket = BSNetFiles::ReadTicket(Ticket);
	const FString Code = GuestSession->Join(Way.Address, HeroId, bTicket ? &Ticket : nullptr, NowMs(), NowUnix());
	if (!Code.IsEmpty())
	{
		Drop();
		return Fail(BSNetPlay::TextKey(BSNetPlay::WhySilent(Address, Code), false));
	}
	JoinAddress = Address;
	Tell(FString());
	return FString();
}

void UBSNetSubsystem::Leave()
{
	bArenaDue = false;
	if (HostSession.IsValid() && HostSession->GetState() != EBSNetState::Offline)
	{
		HostSession->Close();
		HostWorld->Detach(); // la partie continue seule chez l'hôte, sans les héros des invités
		DropAtMs = NowMs() + Config.RefusalLingerMs;
	}
	if (GuestSession.IsValid() && GuestSession->GetState() != EBSNetState::Offline)
	{
		GuestSession->Leave(); // la suite dans GuestSessionOver
	}
}

void UBSNetSubsystem::Drop()
{
	PortOpener.Stop();
	if (Link.IsValid())
	{
		Link->Close();
		Link->Events = nullptr;
	}
	if (HostWorld.IsValid())
	{
		HostWorld->Detach();
		HostWorld->Bind(nullptr);
	}
	if (GuestWorld.IsValid()) { GuestWorld->Bind(nullptr); }
	HostSession.Reset();
	GuestSession.Reset();
	HostWorld.Reset();
	Link.Reset();
	Socket.Reset();
	DropAtMs = 0;
	bArenaDue = false;
	bStartDue = false;
	bTickOpen = false;
	bCutOn = false;
	CutStartS = -1.0;
}

void UBSNetSubsystem::DropWorlds()
{
	if (GuestWorld.IsValid()) { GuestWorld->Detach(); }
	GuestWorld.Reset();
	Signals.Reset();
}

bool UBSNetSubsystem::ChooseHero(const FString& HeroId)
{
	return HostSession.IsValid() ? HostSession->ChooseHero(HeroId) : GuestSession.IsValid() && GuestSession->ChooseHero(HeroId);
}

bool UBSNetSubsystem::SetReady(bool bReady)
{
	return GuestSession.IsValid() && GuestSession->SetReady(bReady);
}

bool UBSNetSubsystem::SetOptions(const FBSNetOptions& Options)
{
	return HostSession.IsValid() && HostSession->SetOptions(Options);
}

bool UBSNetSubsystem::StartMatch(int32 Seed)
{
	if (!HostSession.IsValid() || !HostSession->GetLobby().AllReady())
	{
		return false;
	}
	return HostSession->Start(Seed);
}

EBSNetState UBSNetSubsystem::GetState() const
{
	return HostSession.IsValid() ? HostSession->GetState() : GuestSession.IsValid() ? GuestSession->GetState() : EBSNetState::Offline;
}

const FBSNetLobby* UBSNetSubsystem::GetLobby() const
{
	return !IsOnline() ? nullptr : HostSession.IsValid() ? &HostSession->GetLobby() : &GuestSession->GetLobby();
}

bool UBSNetSubsystem::IsOnlineMatch() const
{
	const EBSNetState State = GetState();
	return State == EBSNetState::Loading || State == EBSNetState::Running;
}

FString UBSNetSubsystem::GetHostedRunId() const
{
	return HostSession.IsValid() && IsOnlineMatch() ? HostSession->GetSetup().RunId() : FString();
}

bool UBSNetSubsystem::ReadHostedRun(FBSNetRun& Out) const
{
	if (!HostWorld.IsValid() || GetHostedRunId().IsEmpty()) { return false; }
	const FBSNetRun Run = HostWorld->ReadRun(FBSNetSlots::HostSlot);
	if (Run.DurationS <= 0.f) { return false; }
	Out = Run;
	return true;
}

void UBSNetSubsystem::SettleLeftRun()
{
	UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get();
	if (!Profile) { return; }
	// À la fermeture du jeu, le profil peut partir avant la session
	ClosingHandle = Profile->OnClosing.AddLambda([this]() { if (GuestWorld.IsValid()) { GuestWorld->AbandonRun(); } });
	FBSNetTicket Ticket;
	const bool bPending = BSNetFiles::ReadTicket(Ticket) && EnsureData()
		&& FBSProfileStore::IsRejoinPending(Ticket.AliveUnix, NowUnix(), FBSNetTicket::WindowS(Config));
	if (!bPending) { Profile->GetStore().SettleMulti(); }
}

int32 UBSNetSubsystem::GetMySlot() const
{
	return HostSession.IsValid() ? FBSNetSlots::HostSlot : GuestSession.IsValid() ? GuestSession->GetSlot() : 0;
}

TArray<FString> UBSNetSubsystem::GetShareAddresses() const
{
	TArray<FString> Out;
	const auto Written = [this](const FString& Address, int32 Port) { return Port == Config.Port ? Address : Address + TEXT(":") + FString::FromInt(Port); };
	const FString& Public = PortOpener.GetPublicAddress();
	for (const FString& Address : FBSNetUdpSocket::LocalAddresses())
	{
		if (!(Address == Public)) { Out.Add(Written(Address, OpenPort)); }
	}
	if (!Public.IsEmpty()) { Out.Add(Written(Public, PortOpener.GetPublicPort())); } // la box peut avoir ouvert un autre port que celui du jeu
	return Out;
}

double UBSNetSubsystem::GetPingMs() const
{
	if (GuestSession.IsValid()) { return GuestSession->RttMs(); }
	double Worst = 0.0;
	if (HostSession.IsValid())
	{
		for (const int32 Slot : HostSession->GetSlots().Guests()) { Worst = FMath::Max(Worst, HostSession->RttOf(Slot)); }
	}
	return Worst;
}

double UBSNetSubsystem::GetReconnectSeconds() const
{
	return GuestSession.IsValid() && GuestSession->IsReconnecting() ? GuestSession->SecondsLeft() : -1.0;
}

// --- Chaque image --------------------------------------------------------------------------------------------------------

bool UBSNetSubsystem::Step(float DeltaTime)
{
	RunLaunchOptions();
	Pump();
	if (PortOpener.Poll(FPlatformTime::Seconds()))
	{
		UE_LOG(LogBestSlayer, Log, TEXT("Réseau : ouverture du port sur la box, %s"), *BSNetUpnp::TextKey(PortOpener.GetNat()));
		SharesS = -100.0;
	}
	if (DropAtMs > 0 && NowMs() >= DropAtMs) { Drop(); }
	// Tous partis avant d'être prêts : l'hôte attendait du monde, il ne part pas seul sans le redemander
	if (bStartDue && HostSession.IsValid() && HostSession->GetSlots().Guests().Num() == 0) { bStartDue = false; }
	if (bStartDue) { StartWhenReady(); }
	SearchNearby();
	PublishView(); // avant tout changement de carte : la carte suivante sait qu'une partie en ligne l'ouvre
	OpenDueArena();
	if (bQuitDue)
	{
		bQuitDue = false;
		HandleMenuRestart(true);
	}
	LeaveOrphanArena();
	if (bAfterMatch) { LeaveAtHub(); }
	if (HomeAtS > 0.0 && FPlatformTime::Seconds() >= HomeAtS)
	{
		HomeAtS = 0.0;
		bHomeDue = IsMatchWorld(PlayWorld());
	}
	if (bHomeDue) { GoHome(); }
	if (bHomeAgain) { ShowHomeAgain(); }
	KeepWorldRunning();
	RunCut();
	ShowOverlay();
	return true;
}

void UBSNetSubsystem::TakeDatagram(const FString& From, const TArray<uint8>& Bytes, int64 Now)
{
	if (HostSession.IsValid() && Finder.IsValid() && BSNetLan::IsMine(Bytes))
	{
		TArray<uint8> Reply;
		if (HostSession->GetState() == EBSNetState::Offline) { return; } // salon fermé : il ne s'annonce plus
		Finder->HostTake(From, Bytes, [this]() { return BSNetSessions::CardOf(HostSession->GetLobby(), Build, IsOnlineMatch(), TableSerial, CodesOf(Shares)); }, Now, Reply);
		if (Reply.Num() > 0 && Socket.IsValid()) { Socket->SendTo(From, Reply); }
		return;
	}
	if (Link.IsValid()) { Link->Receive(From, Bytes, Now); }
}

void UBSNetSubsystem::SearchNearby()
{
	UWorld* World = PlayWorld();
	const UBSMenuSubsystem* Menus = World ? World->GetSubsystem<UBSMenuSubsystem>() : nullptr;
	if (!Menus || !Menus->IsOnlineShown() || IsOnline() || Socket.IsValid())
	{
		SearchSocket.Reset();
		if (!Menus || !Menus->IsOnlineShown()) { bSearchFailed = false; }
		return;
	}
	if (bSearchFailed || !EnsureData()) { return; }
	const int64 Now = NowMs();
	if (!SearchSocket.IsValid())
	{
		SearchSocket = MakeUnique<FBSNetUdpSocket>();
		FString Why;
		if (!SearchSocket->Open(0, Why) || !SearchSocket->AllowBroadcast())
		{
			UE_LOG(LogBestSlayer, Warning, TEXT("Réseau : recherche de salons impossible (%s)"), *Why);
			SearchSocket.Reset();
			bSearchFailed = true;
			return;
		}
		Finder->SearchStart(Random.Next(), Build);
	}
	TArray<uint8> Ask;
	for (const FString& To : Finder->SearchTick(FBSNetUdpSocket::LocalAddresses(), Now, Ask)) { SearchSocket->SendTo(To, Ask); }
	SearchSocket->Poll([this, Now](const FString& From, const TArray<uint8>& Bytes) { Finder->SearchTake(From, Bytes, Now); }, Now);
}

TArray<FString> UBSNetSubsystem::CodesOf(const TArray<FString>& Addresses) const
{
	TArray<FString> Out;
	for (const FString& Text : Addresses)
	{
		const BSNetAddress::FTarget Target = BSNetAddress::Parse(Text, Config.Port);
		Out.Add(Target.IsOk() && Finder.IsValid() ? Finder->CodeOf(Target.Address, Target.Port) : FString());
	}
	return Out;
}

int32 UBSNetSubsystem::ReadResume(FString& OutAddress) const
{
	if (!bResumeTicket || !bDataOk) { return 0; }
	const double Left = static_cast<double>(ResumeTicket.AliveUnix) + FBSNetTicket::WindowS(Config) - static_cast<double>(NowUnix());
	if (Left < 1.0 || !ResumeTicket.Usable(ResumeTicket.Target, NowUnix(), FBSNetTicket::WindowS(Config), Build.DataVersion)) { return 0; }
	OutAddress = ResumeTicket.Target;
	return FMath::FloorToInt(static_cast<float>(Left));
}

void UBSNetSubsystem::Pump()
{
	if (!Link.IsValid()) { return; }
	const int64 Now = NowMs();
	Socket->Poll([this, Now](const FString& From, const TArray<uint8>& Bytes) { TakeDatagram(From, Bytes, Now); }, Now);
	if (Socket->TakeResolveFailure() && GuestSession.IsValid() && GuestSession->GetState() == EBSNetState::Joining)
	{
		GuestSession->OnConnectFailed(); // nom introuvable : dit tout de suite, sans attendre le délai de connexion
	}
	Link->Tick(Now);
	if (HostSession.IsValid()) { HostSession->Tick(Now); }
	if (GuestSession.IsValid()) { GuestSession->Tick(Now, NowUnix()); }
	TakeNotices();
	const EBSNetState State = GetState();
	if (State != ToldState)
	{
		if (State == EBSNetState::Lobby && GuestSession.IsValid())
		{
			FBSMenuOnlineArg Slot;
			Slot.Name = TEXT("slot");
			Slot.Value = FString::FromInt(GetMySlot());
			Tell(ToldState == EBSNetState::Running ? TEXT("net.status.back_in_lobby") : TEXT("net.status.accepted"), {Slot});
			if (bAutoReady) { GuestSession->SetReady(true); }
		}
		if (State == EBSNetState::Hosting && ToldState == EBSNetState::Running) { Tell(TEXT("net.status.back_in_lobby")); }
		ToldState = State;
	}
	if (ExpectGuests > 0 && State == EBSNetState::Hosting && HostSession.IsValid())
	{
		if (HostSession->GetSlots().Guests().Num() >= ExpectGuests && StartMatch()) { ExpectGuests = 0; }
	}
}

void UBSNetSubsystem::TakeNotices()
{
	const TArray<FBSNetNotice> Notices = HostSession.IsValid() ? HostSession->TakeNotices()
		: GuestSession.IsValid() ? GuestSession->TakeNotices() : TArray<FBSNetNotice>();
	const FBSNetLobby* Table = GetLobby();
	if (Table && Notices.Num() > 0)
	{
		for (const FBSNetPlayer& P : Table->Players)
		{
			KnownPlayers.RemoveAll([&P](const FBSNetPlayer& Old) { return Old.Slot == P.Slot; });
			KnownPlayers.Add(P);
		}
	}
	for (const FBSNetNotice& Notice : Notices)
	{
		if (Notice.Kind == FBSNetNotice::EKind::LobbyChanged) { continue; }
		const FString Said = Phrase(Notice);
		const bool bRefused = Notice.Kind == FBSNetNotice::EKind::Refused;
		if (GuestSession.IsValid() && !Notice.Code.IsEmpty() && (bRefused || Notice.Kind == FBSNetNotice::EKind::Closed))
		{
			Tell(BSNetPlay::TextKey(BSNetPlay::WhySilent(JoinAddress, Notice.Code), bRefused), ArgsOf(Notice)); // l'écran a une phrase pour un motif inconnu
		}
		if (Notice.Kind == FBSNetNotice::EKind::LaunchDropped) { Tell(TEXT("net.notice.launch_dropped")); } // lu dans le salon rouvert
		UE_LOG(LogBestSlayer, Log, TEXT("Réseau : avis %d, joueur %d, « %s »"), static_cast<int32>(Notice.Kind), Notice.Slot, *Notice.Code);
		if (UBSNetOverlayWidget* Shown = Overlay.Get()) { Shown->Say(Said, Notice.Slot); }
	}
}

TArray<FBSMenuOnlineArg> UBSNetSubsystem::ArgsOf(const FBSNetNotice& Notice)
{
	FBSMenuOnlineArg Mine;
	Mine.Name = TEXT("guest");
	Mine.Value = BSNetName::Clean(Notice.Guest);
	FBSMenuOnlineArg Theirs;
	Theirs.Name = TEXT("host");
	Theirs.Value = BSNetName::Clean(Notice.Host);
	return {Mine, Theirs};
}

FString UBSNetSubsystem::NameOf(int32 Slot) const
{
	return BSNetName::Shown(ChosenNameOf(Slot), Slot);
}

bool UBSNetSubsystem::IsAway(int32 Slot) const
{
	if (HostWorld.IsValid()) { return HostWorld->IsAbsent(Slot); }
	const FBSNetMate* Mate = GuestWorld.IsValid() ? GuestWorld->GetBoard().FindMate(Slot) : nullptr;
	return Mate && Mate->bAway;
}

FString UBSNetSubsystem::ChosenNameOf(int32 Slot) const
{
	if (!IsOnline()) { return FString(); }
	const FBSNetPlayer* Known = KnownPlayers.FindByPredicate([Slot](const FBSNetPlayer& P) { return P.Slot == Slot; });
	return Known ? Known->Name : FString();
}

FString UBSNetSubsystem::Phrase(const FBSNetNotice& Notice)
{
	using EKind = FBSNetNotice::EKind;
	const FString Who = NameOf(Notice.Slot);
	// Clés à ajouter à fr.po et en.po ; d'ici là, la phrase écrite ici
	const auto Say = [this](const TCHAR* Key, const TCHAR* Text) { return GetTexts().Has(Key) ? GetTexts().Get(Key) : FString(Text); };
	switch (Notice.Kind)
	{
	case EKind::PlayerJoined: return Who + Say(TEXT("net.say.joined"), TEXT(" rejoint le salon"));
	case EKind::PlayerBack: return Who + Say(TEXT("net.say.back"), TEXT(" est de retour"));
	case EKind::PlayerCut: return Who + TEXT(" · ") + GetTexts().Get(TEXT("hud.ally.absent"));
	case EKind::PlayerLeft: return Who + Say(TEXT("net.say.left"), TEXT(" quitte la partie"));
	case EKind::Resumed: return Say(TEXT("net.say.resumed"), TEXT("Connexion rétablie"));
	case EKind::LaunchDropped: return FString(); // dit par le salon
	case EKind::Refused:
	case EKind::Closed:
	{
		// L'hôte n'a pas à lire pourquoi un inconnu est refusé, ni l'adieu de son propre salon
		if (!GuestSession.IsValid() || Notice.Code.IsEmpty()) { return FString(); }
		FBSMenuOnlineNotice Shown; // même phrase que dans les menus
		Shown.Key = BSNetMenuView::NoticeKey(BSNetPlay::TextKey(Notice.Code, Notice.Kind == EKind::Refused));
		Shown.Args = ArgsOf(Notice);
		return BSMenuOnline::NoticeText(GetTexts(), Shown);
	}
	default: return FString();
	}
}

void UBSNetSubsystem::RunLaunchOptions()
{
	if (bLaunchDone) { return; }
	UWorld* World = PlayWorld();
	const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	if (!Player || !World->GetAuthGameMode() || UBSMenuTransit::IsLeaving(World)) { return; }
	bLaunchDone = true;
	FString Text;
	FParse::Value(FCommandLine::Get(), TEXT("BSNet="), Text);
	if (!EnsureData() || !LaunchAsk.Parse(Text, Config.Port))
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Réseau : -BSNet=%s illisible (host[:port] ou join:adresse[:port])"), *Text);
		return;
	}
	const auto Read = [](const TCHAR* Key)
	{
		FString Value;
		FParse::Value(FCommandLine::Get(), Key, Value);
		return Value;
	};
	const FString Hero = BSMatchPlay::HeroIdOf(Read(TEXT("BSHero=")));
	FString Error;
	if (LaunchAsk.Kind == FBSNetLaunch::EKind::Join)
	{
		bAutoReady = true;
		Error = Join(LaunchAsk.Address, Hero);
	}
	else
	{
		Error = Host(LaunchAsk.Port, Hero);
		if (Error.IsEmpty())
		{
			FBSNetOptions Options = HostSession->GetLobby().Options;
			const FString Mode = Read(TEXT("BSMode="));
			const FString Level = Read(TEXT("BSDifficulty="));
			const FString Map = Read(TEXT("BSMap="));
			if (!Mode.IsEmpty()) { Options.Mode = Mode; }
			if (!Level.IsEmpty()) { Options.Difficulty = Level; }
			if (!Map.IsEmpty()) { Options.Map = Map; }
			const FString Trials = Read(TEXT("BSEpreuves="));
			if (!Trials.IsEmpty()) { Options.SetTrialText(Trials); }
			if (!SetOptions(Options)) { UE_LOG(LogBestSlayer, Warning, TEXT("Réseau : mode, difficulté ou carte non jouable en ligne, réglages par défaut")); }
		}
	}
	if (!Error.IsEmpty()) { UE_LOG(LogBestSlayer, Error, TEXT("Réseau : %s"), *Error); }
}

void UBSNetSubsystem::RunCut()
{
	if (!Cut.IsOn() || !Socket.IsValid()) { return; }
	const double Now = FPlatformTime::Seconds();
	if (CutStartS < 0.0)
	{
		if (GetState() == EBSNetState::Running) { CutStartS = Now; }
		return;
	}
	const double At = Now - CutStartS;
	if (!bCutOn && At >= Cut.AtS && At < Cut.AtS + Cut.ForS)
	{
		bCutOn = true;
		Socket->Fake.Loss = 1.f;
		if (GuestSession.IsValid()) { GuestSession->SimulateCut(); }
	}
	else if (bCutOn && At >= Cut.AtS + Cut.ForS)
	{
		Socket->Fake.Loss = FakeLoss;
		Cut = FBSNetCutPlan();
	}
}

void UBSNetSubsystem::ShowOverlay()
{
	UWorld* World = PlayWorld();
	APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	UBSNetOverlayWidget* Shown = Overlay.Get();
	const bool bWanted = IsMatchWorld(World) && (IsOnline() || (Shown && Shown->IsTalking()));
	if (Shown && (!bWanted || Shown->GetWorld() != World))
	{
		Shown->RemoveFromParent();
		Overlay.Reset();
		Shown = nullptr;
	}
	if (Shown || !bWanted || !Player || !Player->IsLocalController()) { return; }
	UBSNetOverlayWidget* Fresh = CreateWidget<UBSNetOverlayWidget>(Player, UBSNetOverlayWidget::StaticClass());
	if (!Fresh) { return; }
	Fresh->Setup(this);
	Fresh->AddToViewport(BSNetSubsystemImpl::MatchZ);
	if (HostSession.IsValid() && GetState() == EBSNetState::Loading && HostSession->GetSetup().Options.IsPvp())
	{
		Fresh->Say(TEXT("La partie commence dès que tout le monde a chargé."), 0); // au Débordement, personne ne bouge avant
	}
	Overlay = Fresh;
}

// --- Arènes --------------------------------------------------------------------------------------------------------------

void UBSNetSubsystem::OpenHostArena(const FBSNetSetup& Setup)
{
	// Demandé pendant la lecture des messages : la carte s'ouvre à la fin de l'image
	bArenaDue = true;
	DueSetup = Setup;
}

void UBSNetSubsystem::OpenGuestArena(const FBSNetSetup& Setup)
{
	bArenaDue = true;
	DueSetup = Setup;
}

void UBSNetSubsystem::OpenDueArena()
{
	UWorld* World = PlayWorld();
	if (!bArenaDue || !World || UBSMenuTransit::IsLeaving(World)) { return; }
	bArenaDue = false;
	bTravels = true;
	const FBSNetPlayer* Me = nullptr;
	for (const FBSNetPlayer& P : DueSetup.Players)
	{
		if (P.Slot == DueSetup.MySlot) { Me = &P; }
	}
	FBSMatchLaunch Next;
	Next.Hero = Me ? Me->HeroId : FString();
	Next.Mode = DueSetup.Options.Mode;
	Next.Map = DueSetup.Options.Map;
	Next.Difficulty = DueSetup.Options.Difficulty;
	Next.Seed = DueSetup.Seed;
	const bool bDuel = DueSetup.Options.IsPvp();
	FString Options = bDuel ? BSNetPlay::DuelOptions(DueSetup, IsHost()) : BSMatchPlay::LaunchOptions(Next);
	if (bDuel) {} // ses options disent tout
	else if (IsHost())
	{
		Options += TEXT("?BSTeam=coop");
		if (DueSetup.Options.Trials.Num() > 0) { Options += TEXT("?BSEpreuves=") + DueSetup.Options.TrialText(); }
	}
	else { Options.ReplaceInline(TEXT("BSMatchGameMode"), TEXT("BSNetGuestGameMode")); }
	Options += FString::Printf(TEXT("?BSNetMatch=%d"), ++MatchSerial);
	Signals.Reset();
	Clock.Reset();
	bTickOpen = false;

	// Le Débordement pose sa propre cour, sous le ciel et les lampes de La Fonderie (UBSMenuSubsystem::OpenVersus)
	const FString Wanted = BSArenaStage::LevelOf(bDuel ? FString(TEXT("fonderie")) : Next.Map);
	const FString Level = !Wanted.IsEmpty() && FPackageName::DoesPackageExist(Wanted) ? Wanted : UGameplayStatics::GetCurrentLevelName(World, true);
	if (UBSMenuSubsystem* Menus = World->GetSubsystem<UBSMenuSubsystem>())
	{
		FBSMenuLaunch Card;
		Card.Hero = Next.Hero;
		Card.Map = Next.Map;
		Card.Mode = Next.Mode;
		Card.Difficulty = Next.Difficulty;
		Card.Seed = Next.Seed;
		Menus->LeaveMatch(Card, false, Level, Options);
		return;
	}
	UGameplayStatics::OpenLevel(World, FName(*Level), true, Options);
}

bool UBSNetSubsystem::IsMatchWorld(const UWorld* World) const
{
	const AGameModeBase* Mode = World ? World->GetAuthGameMode() : nullptr;
	return Mode && MatchSerial > 0 && UGameplayStatics::ParseOption(Mode->OptionsString, TEXT("BSNetMatch")) == FString::FromInt(MatchSerial);
}

void UBSNetSubsystem::GoHome()
{
	UWorld* World = PlayWorld();
	if (!World || UBSMenuTransit::IsLeaving(World)) { return; }
	bHomeDue = false;
	if (UBSMenuSubsystem* Menus = World->GetSubsystem<UBSMenuSubsystem>()) { Menus->ReturnHome(); }
}

void UBSNetSubsystem::LeaveOrphanArena()
{
	const UWorld* World = PlayWorld();
	const AGameModeBase* Mode = World ? World->GetAuthGameMode() : nullptr;
	if (!Mode || !(Mode->IsA<ABSNetGuestGameMode>() || Mode->IsA<ABSNetPvpGuestGameMode>()) || IsOnline() || (GuestWorld.IsValid() && GuestWorld->IsAttached())) { return; }
	if (UBSMenuTransit::IsLeaving(World)) { return; } // déjà en route : l'accueil ne se recharge pas deux fois
	bHomeDue = true;
}

void UBSNetSubsystem::KeepWorldRunning()
{
	UWorld* World = PlayWorld();
	if (!IsMatchWorld(World)) { return; }
	const bool bShared = GuestWorld.IsValid() ? GetState() == EBSNetState::Running && !GuestWorld->GetBoard().bEnded
		: IsOnlineMatch() && HostSession.IsValid() && HostSession->GetSlots().Guests().Num() > 0;
	if (!bShared)
	{
		PauseAlone(*World);
		return;
	}
	// À plusieurs, le temps est commun : un menu, un écran de cartes ou un arrêt sur coup ne fige personne
	bPausedAlone = false;
	if (UGameplayStatics::IsGamePaused(World)) { UGameplayStatics::SetGamePaused(World, false); }
	if (HostWorld.IsValid() && HostWorld->IsDuelOver()) { return; } // le ralenti de fin est au directeur
	if (!FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(World), 1.f)) { UGameplayStatics::SetGlobalTimeDilation(World, 1.f); }
}

void UBSNetSubsystem::PauseAlone(UWorld& World)
{
	// Les menus ne figent pas une partie en ligne : c'est ici que l'hôte sans invité retrouve sa pause. Après la fin
	// (Hosting), l'écran de résultat laisse vivre le décor
	const APlayerController* Player = World.GetFirstPlayerController();
	const bool bWant = HostSession.IsValid() && GetState() == EBSNetState::Running && Player && Player->bShowMouseCursor;
	if (bWant && !UGameplayStatics::IsGamePaused(&World)) { bPausedAlone = UGameplayStatics::SetGamePaused(&World, true); }
	else if (!bWant && bPausedAlone)
	{
		bPausedAlone = false;
		UGameplayStatics::SetGamePaused(&World, false);
	}
}

void UBSNetSubsystem::HandleWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources)
{
	const bool bMine = IsMatchWorld(World);
	if (World && World == PlayWorld())
	{
		bPausedAlone = false;
		HomeAtS = 0.0;
		const bool bOurs = bTravels;
		bTravels = false;
		if (bMine) { bAfterMatch = !IsOnlineMatch(); }
		else if (IsOnlineMatch())
		{
			// Parti jouer autre chose pendant que l'équipe charge : elle repart sans lui, et l'arène ne l'arrache pas à son choix
			if (!bOurs) { Leave(); }
		}
		else
		{
			// Le joueur quitte l'accueil pour autre chose (tutoriel, partie reprise) : le groupe ne l'emporte plus par surprise
			bStartDue = false;
			if (!bAutoReady && GetState() == EBSNetState::Lobby) { SetReady(false); }
		}
	}
	if (HostWorld.IsValid() && World && (HostWorld->GetWorld() == World || (bMine && IsOnlineMatch())))
	{
		// L'hôte quitte sa partie en route : elle s'arrête pour tous. Après la fin, le salon tient toujours
		if (IsOnlineMatch() && !bArenaDue) { Leave(); }
		HostWorld->Detach();
		bTickOpen = false;
	}
	if (GuestWorld.IsValid() && World && (GuestWorld->GetWorld() == World || (bMine && IsOnlineMatch())))
	{
		const bool bEnded = GuestWorld->GetBoard().bEnded;
		if (IsOnlineMatch() && !bEnded && !bArenaDue)
		{
			Leave();
			bHomeDue = false; // une autre carte s'ouvre déjà
		}
		GuestWorld->Detach();
	}
}

// --- Partie de l'hôte ----------------------------------------------------------------------------------------------------

void UBSNetSubsystem::HandlePreTick(UWorld* World, ELevelTick TickType, float DeltaSeconds)
{
	if (!World || !HostSession.IsValid() || !HostWorld.IsValid() || World != PlayWorld()) { return; }
	Pump(); // les gestes des invités arrivés pendant l'image comptent pour ce pas
	if (!HostSession.IsValid()) { return; }
	const double Now = FPlatformTime::Seconds();
	if (!HostWorld->IsAttached())
	{
		LastTickS = Now;
		if (HostSession->GetState() != EBSNetState::Loading || bArenaDue || !IsMatchWorld(World) || !HostWorld->Attach(*World, HostSession->GetSetup()))
		{
			return;
		}
		HostTick = 0;
		Clock.Reset();
		HostSession->ArenaReady(HostTick);
		if (HostSession->GetState() != EBSNetState::Running)
		{
			// Le dernier invité est parti pendant que cette arène se chargeait : retour au salon, avec la raison
			HostWorld->Detach();
			bHomeDue = true;
		}
		return;
	}
	if (HostWorld->GetWorld() != World || HostSession->GetState() != EBSNetState::Running) { return; }
	const double Passed = Now - LastTickS;
	LastTickS = Now;
	if (World->IsPaused()) { return; } // permis seulement quand l'hôte est resté seul
	const int32 Due = Clock.Advance(Passed);
	for (int32 I = 0; I < Due; ++I)
	{
		HostSession->BeginTick(++HostTick);
		if (I == Due - 1)
		{
			bTickOpen = true; // refermé après le pas du monde
			break;
		}
		if (!HostWorld->Scan(HostTick)) { return; }
		HostSession->EndTick(HostTick);
	}
	HostWorld->Present(Clock.Alpha());
}

void UBSNetSubsystem::HandlePostTick(UWorld* World, ELevelTick TickType, float DeltaSeconds)
{
	if (!bTickOpen || !HostWorld.IsValid() || HostWorld->GetWorld() != World) { return; }
	bTickOpen = false;
	if (HostSession.IsValid() && HostWorld->Scan(HostTick)) { HostSession->EndTick(HostTick); }
}

void UBSNetSubsystem::HostLobbyReady()
{
	// Le retour au salon se lit à l'état de la session (Pump) ; l'écran de fin reste ouvert jusqu'au choix du joueur
}

// --- Partie de l'invité --------------------------------------------------------------------------------------------------

void UBSNetSubsystem::GuestFrame(UWorld& World, float DeltaSeconds)
{
	if (!GuestWorld.IsValid()) { return; }
	Pump();
	const double Now = FPlatformTime::Seconds();
	if (!GuestWorld->IsAttached())
	{
		LastTickS = Now;
		if (!GuestSession.IsValid() || GuestSession->GetState() != EBSNetState::Loading || bArenaDue || !IsMatchWorld(&World)) { return; }
		// Encore sous le voile : prêt voudrait dire « lancez sans moi », l'hôte partirait et les ennemis avec lui
		if (GuestSession->HoldsReady(UBSRunPreload::IsHolding(&World))) { return; }
		const APlayerController* Player = World.GetFirstPlayerController();
		ACharacter* Body = Player ? Cast<ACharacter>(Player->GetPawn()) : nullptr;
		if (!Body || !GuestWorld->Attach(World, *Body, GuestSession->GetSetup())) { return; }
		Clock.Reset();
		UBSRunPreload::StopWaiting(&World); // limite atteinte : le voile se lève en même temps que la partie part
		GuestSession->ArenaReady(GuestWorld->GetReplica());
		return;
	}
	const int32 Due = Clock.Advance(Now - LastTickS);
	LastTickS = Now;
	for (int32 I = 0; I < Due; ++I) { GuestWorld->Step(); }
	GuestWorld->Present(Clock.Alpha(), DeltaSeconds, NowMs());
}

void UBSNetSubsystem::GuestLobbyReady()
{
	// Partie finie pendant son chargement : aucune arène à montrer, le salon se retrouve à l'accueil
	if (bArenaDue || (GuestWorld.IsValid() && !GuestWorld->IsAttached()))
	{
		bArenaDue = false;
		bHomeDue = IsMatchWorld(PlayWorld());
	}
}

void UBSNetSubsystem::GuestSessionOver(bool bPlayed)
{
	DropAtMs = NowMs() + 1; // pas ici : la session est encore en train de parler
	bArenaDue = false;
	// Partie finie à l'écran : son écran de fin mène à l'accueil. Sinon l'arène n'a plus de raison d'être
	bHomeDue = !bPlayed && IsMatchWorld(PlayWorld());
	if (bHomeDue && bViewSent && SentView.Stage == EBSMenuOnlineStage::Playing)
	{
		// En pleine partie, le menu dit pourquoi puis demande l'accueil ; s'il ne le fait pas, l'accueil s'ouvre quand même
		bHomeDue = false;
		HomeAtS = FPlatformTime::Seconds() + BSNetSubsystemImpl::ReasonReadS;
	}
}

void UBSNetSubsystem::KeepTicket(const FBSNetTicket* Ticket)
{
	BSNetFiles::WriteTicket(Ticket);
	// Retour refusé ou périmé : la partie notée compte comme perdue. Une partie encore ouverte se compte à sa propre fin
	UBSProfileSubsystem* Profile = Ticket ? nullptr : UBSProfileSubsystem::Get();
	if (Profile) { Profile->GetStore().SettleMulti(); }
}

// --- Menus et signaux ----------------------------------------------------------------------------------------------------

bool UBSNetSubsystem::HandleMenuRestart(bool bToHome)
{
	const bool bArena = IsMatchWorld(PlayWorld());
	switch (BSNetPlay::OnRestart(GetState(), bArena, GuestWorld.IsValid(), bToHome))
	{
	case EBSNetMenuAct::Stay:
		return true;
	case EBSNetMenuAct::Table:
		bHomeDue = true;
		return true;
	case EBSNetMenuAct::LeaveForHome:
		Leave();
		bHomeDue = true;
		return true;
	case EBSNetMenuAct::LeaveThenSolo:
		Leave();
		return false; // l'hôte est déjà dans la partie complète : le menu sait en revenir
	default:
		return false;
	}
}

bool UBSNetSubsystem::HandleMenuLaunch(const FBSMenuLaunch& Choice)
{
	const EBSNetMenuAct Act = BSNetPlay::OnLaunch(GetState());
	if (Act == EBSNetMenuAct::Solo) { return false; }
	bHomeAgain = true; // l'accueil s'est assombri pour un départ : il revient, sauf si la partie part tout de suite
	if (Act == EBSNetMenuAct::Ready)
	{
		ChooseHero(Choice.Hero);
		SetReady(true);
		return true;
	}
	if (Act != EBSNetMenuAct::Start) { return true; }
	ChooseHero(Choice.Hero);
	FBSNetOptions Options = HostSession->GetLobby().Options;
	if (!Choice.Mode.IsEmpty()) { Options.Mode = Choice.Mode; }
	if (!Choice.Map.IsEmpty()) { Options.Map = Choice.Map; }
	if (!Choice.Difficulty.IsEmpty()) { Options.Difficulty = Choice.Difficulty; }
	if (!SetOptions(Options)) { UE_LOG(LogBestSlayer, Warning, TEXT("Réseau : mode, difficulté ou carte non jouable en ligne, réglages du salon gardés")); }
	DueSeed = static_cast<int32>(Choice.Seed & 0x7FFFFFFF);
	bStartDue = true;
	StartWhenReady();
	if (bStartDue)
	{
		// Le salon s'ouvre et dit qui manque ; toucher à un réglage, ou « online.start » avec 0, annule l'attente
		const FBSNetLobby& Table = HostSession->GetLobby();
		int32 Ready = 0;
		for (const FBSNetPlayer& P : Table.Players) { Ready += P.bReady || P.Slot == FBSNetSlots::HostSlot ? 1 : 0; }
		FBSMenuOnlineArg Have;
		Have.Name = TEXT("ready");
		Have.Value = FString::FromInt(Ready);
		FBSMenuOnlineArg Of;
		Of.Name = TEXT("count");
		Of.Value = FString::FromInt(Table.Players.Num());
		Tell(TEXT("net.lobby.wait_ready"), {Have, Of});
	}
	return true;
}

void UBSNetSubsystem::StartWhenReady()
{
	if (!bStartDue) { return; }
	if (!HostSession.IsValid() || HostSession->GetState() != EBSNetState::Hosting)
	{
		bStartDue = false;
		return;
	}
	if (StartMatch(DueSeed)) { bStartDue = false; }
}

void UBSNetSubsystem::HandleOnlineRequest(const FString& Id, const FString& Arg)
{
	const auto Is = [&Id](const TCHAR* Name) { return Id == Name; };
	const auto LastHero = []() // héros de la dernière partie ; au premier lancement, celui des réglages du jeu
	{
		const FString Now = UBSMenuSubsystem::GetLaunch().Hero;
		return Now.IsEmpty() ? BSMenuDataLoader::LoadProfile().Last.Hero : Now;
	};
	bStartDue = false; // tout geste au salon reprend la main : la partie ne part plus d'elle-même
	if (Is(TEXT("host"))) { Host(0, LastHero()); }
	else if (Is(TEXT("join"))) { Join(Arg, LastHero()); }
	else if (Is(TEXT("leave")) || Is(TEXT("give_up"))) { Leave(); } // en partie, l'écran de fin garde le bilan
	else if (Is(TEXT("hero"))) { ChooseHero(Arg); }
	else if (Is(TEXT("ready"))) { SetReady(Arg == TEXT("1")); }
	else if (Is(TEXT("start"))) { if (!(Arg == TEXT("0"))) { StartMatch(); } }
	else if (Is(TEXT("name"))) // avant host ou join ; l'hôte peut aussi le changer dans son salon
	{
		const FString Next = BSNetName::Clean(Arg);
		if (!(Next == MyName)) { BSNetFiles::WriteName(Next); }
		MyName = Next;
		if (HostSession.IsValid()) { HostSession->SetName(MyName); }
	}
	else if (Is(TEXT("kick")) && HostSession.IsValid()) { HostSession->RemoveGuest(FCString::Atoi(*Arg)); }
	else if (HostSession.IsValid() && (Is(TEXT("mode")) || Is(TEXT("difficulty")) || Is(TEXT("map"))))
	{
		FBSNetOptions Options = HostSession->GetLobby().Options;
		(Is(TEXT("mode")) ? Options.Mode : Is(TEXT("map")) ? Options.Map : Options.Difficulty) = Arg;
		SetOptions(Options);
	}
	else if (HostSession.IsValid() && Is(TEXT("trials")))
	{
		FBSNetOptions Options = HostSession->GetLobby().Options;
		Options.SetTrialText(Arg);
		SetOptions(Options);
	}
}

void UBSNetSubsystem::PublishView()
{
	UWorld* World = PlayWorld();
	UBSMenuSubsystem* Menus = World ? World->GetSubsystem<UBSMenuSubsystem>() : nullptr;
	if (!Menus) { return; }
	// La vue d'abord : un retour de la liaison et une partie perdue ne se disent pas pareil
	PublishSession(*Menus);
	const double Left = GetReconnectSeconds();
	const bool bLost = Left >= 0.0 && IsMatchWorld(World);
	if (bLost || bReconnectShown) { Menus->SetReconnect(bLost, static_cast<float>(FMath::Max(Left, 0.0))); }
	bReconnectShown = bLost;
}

void UBSNetSubsystem::PublishSession(UBSMenuSubsystem& Menus)
{
	if (bViewSent && GetState() == EBSNetState::Running && SentView.Stage == EBSMenuOnlineStage::Playing) { return; }
	FBSNetMenuFacts Facts;
	Facts.State = GetState();
	Facts.bHost = HostSession.IsValid();
	Facts.MySlot = GetMySlot();
	Facts.Lobby = GetLobby();
	Facts.Catalog = bDataOk ? &Catalog : nullptr; // lu au premier salon : une partie solo ne charge rien du réseau
	if (Facts.bHost && Facts.Lobby)
	{
		if (FPlatformTime::Seconds() - SharesS >= BSNetSubsystemImpl::SharesEveryS)
		{
			SharesS = FPlatformTime::Seconds();
			Shares = GetShareAddresses();
		}
		Facts.Addresses = Shares;
		Facts.Codes = CodesOf(Shares);
		Facts.Nat = GetNat();
	}
	else if (GuestSession.IsValid()) { Facts.PingMs = GetPingMs(); }
	if (Facts.State == EBSNetState::Offline)
	{
		// La reprise lit un billet sur le disque : elle ne dépend pas de la recherche de salons, qu'un pare-feu peut refuser
		Facts.bSearching = SearchSocket.IsValid();
		if (Facts.bSearching) { Facts.Found = Finder->Found(NowMs()); }
		if (FPlatformTime::Seconds() - ResumeReadS >= 1.0)
		{
			ResumeReadS = FPlatformTime::Seconds();
			bResumeTicket = BSNetFiles::ReadTicket(ResumeTicket);
		}
		Facts.ResumeS = ReadResume(Facts.ResumeAddress);
	}
	Facts.Address = JoinAddress;
	Facts.Name = MyName;
	Facts.Notice = Told;
	const FBSMenuOnlineView View = BSNetMenuView::Build(Facts);
	if (bViewSent && BSNetMenuView::Same(View, SentView)) { return; }
	bViewSent = true;
	SentView = View;
	Menus.SetOnlineView(View);
}

void UBSNetSubsystem::ShowHomeAgain()
{
	bHomeAgain = false;
	UWorld* World = PlayWorld();
	UBSMenuSubsystem* Menus = World ? World->GetSubsystem<UBSMenuSubsystem>() : nullptr;
	if (!Menus || bArenaDue || IsMatchWorld(World) || UBSMenuTransit::IsLeaving(World)) { return; }
	Menus->CloseAll();
	Menus->OpenHome();
	if (IsOnlineMatch()) { Menus->OpenOnline(); } // les invités chargent : le salon le dit et laisse annuler
}

void UBSNetSubsystem::LeaveAtHub()
{
	const UWorld* World = PlayWorld();
	const AGameModeBase* Mode = World ? World->GetAuthGameMode() : nullptr;
	if (!Mode || IsMatchWorld(World)) { return; }
	bAfterMatch = false;
	if (Mode->IsA<ABSMenuHubGameMode>() && IsOnline() && !IsOnlineMatch()) { Leave(); }
}

bool UBSNetSubsystem::IsMate(int32 Slot) const
{
	const FBSNetLobby* Table = GetLobby();
	return !Table || !Table->Options.IsPvp() || BSPvpTeams::ForSlot(Slot) == BSPvpTeams::ForSlot(GetMySlot());
}

bool UBSNetSubsystem::SendTeamSignal(EBSNetSignal Kind, const FVector& WorldPos, const AActor* Target)
{
	const double Now = FPlatformTime::Seconds();
	if (GetState() != EBSNetState::Running || !SignalTuning.bEnabled || Now - SignalSentS < static_cast<double>(SignalTuning.CooldownS))
	{
		return false;
	}
	FBSNetSignal Mine;
	Mine.Slot = GetMySlot();
	Mine.Kind = Kind;
	Mine.Pos = BSNetSpace::ToNet(WorldPos);
	Mine.Ref = HostWorld.IsValid() ? HostWorld->IdOf(Target) : GuestWorld.IsValid() ? GuestWorld->IdOf(Target) : 0;
	const double Bound = static_cast<double>(Catalog.SignalBoundM);
	if (FMath::Abs(Mine.Pos.X) > Bound || FMath::Abs(Mine.Pos.Y) > Bound || FMath::Abs(Mine.Pos.Z) > Bound) { return false; }
	if (HostSession.IsValid()) { HostSession->SendSignal(Mine); }
	else
	{
		FBSNetRequest Ask;
		Ask.Kind = FBSNetRequest::EKind::Signal;
		Ask.Sig = Mine;
		GuestSession->Request(Ask);
	}
	SignalSentS = Now;
	ShowTeamSignal(Mine); // le sien se voit tout de suite, sans l'aller-retour
	return true;
}

void UBSNetSubsystem::ShowTeamSignal(const FBSNetSignal& Signal)
{
	Signals.RemoveAll([&Signal](const FBSNetShownSignal& Old) { return Old.Signal.Slot == Signal.Slot; });
	FBSNetShownSignal Fresh;
	Fresh.Signal = Signal;
	Fresh.AtS = FPlatformTime::Seconds();
	Fresh.Id = ++SignalSerial;
	Signals.Add(Fresh);
	// Celui d'un allié s'entend aussi : il montre souvent ce que ce joueur ne regarde pas
	if (UWorld* World = PlayWorld(); World && !SignalTuning.Sound.IsEmpty()) { UBSAudioSubsystem::Cue(World, SignalTuning.Sound, FVector::ZeroVector, FString(), false, false); }
}

AActor* UBSNetSubsystem::ActorOf(int32 EntityId) const
{
	return EntityId == 0 ? nullptr : HostWorld.IsValid() ? HostWorld->ActorOf(EntityId) : GuestWorld.IsValid() ? GuestWorld->ActorOf(EntityId) : nullptr;
}

bool UBSNetSubsystem::IsShared(const AActor* Actor) const
{
	return HostWorld.IsValid() ? HostWorld->IdOf(Actor) != 0 : GuestWorld.IsValid() && GuestWorld->IdOf(Actor) != 0;
}

TArray<AActor*> UBSNetSubsystem::SignalObjects() const
{
	return HostWorld.IsValid() ? HostWorld->SignalObjects() : GuestWorld.IsValid() ? GuestWorld->SignalObjects() : TArray<AActor*>();
}

ACharacter* UBSNetSubsystem::GetHeroOf(int32 Slot) const
{
	return HostWorld.IsValid() ? HostWorld->GetHeroOf(Slot) : GuestWorld.IsValid() ? GuestWorld->GetHeroOf(Slot) : nullptr;
}

void UBSNetSubsystem::RunCommand(const TArray<FString>& Args)
{
	const FString Order = Args.Num() > 0 ? Args[0].ToLower() : FString(TEXT("status"));
	const FString Value = Args.Num() > 1 ? Args[1] : FString();
	FString Error;
	if (Order == TEXT("host")) { Error = Host(FCString::Atoi(*Value), UBSMenuSubsystem::GetLaunch().Hero); }
	else if (Order == TEXT("join")) { Error = Join(Value, UBSMenuSubsystem::GetLaunch().Hero); }
	else if (Order == TEXT("hero")) { ChooseHero(BSMatchPlay::HeroIdOf(Value)); }
	else if (Order == TEXT("ready")) { SetReady(true); }
	else if (Order == TEXT("unready")) { SetReady(false); }
	else if (Order == TEXT("start") && !StartMatch()) { Error = TEXT("impossible : il faut être l'hôte, et que tous soient prêts"); }
	else if (Order == TEXT("leave")) { Leave(); }
	if (!Error.IsEmpty()) { UE_LOG(LogBestSlayer, Warning, TEXT("Réseau : %s"), *Error); }
	FString Table;
	if (const FBSNetLobby* Lobby = GetLobby())
	{
		for (const FBSNetPlayer& P : Lobby->Players)
		{
			Table += FString::Printf(TEXT(" J%d %s%s"), P.Slot, *P.HeroId, P.Slot == FBSNetSlots::HostSlot ? TEXT(" (hôte)") : P.bReady ? TEXT(" (prêt)") : TEXT(""));
		}
	}
	UE_LOG(LogBestSlayer, Log, TEXT("Réseau : état %d, joueur %d,%s, %.0f ms"), static_cast<int32>(GetState()), GetMySlot(), *Table, GetPingMs());
}
