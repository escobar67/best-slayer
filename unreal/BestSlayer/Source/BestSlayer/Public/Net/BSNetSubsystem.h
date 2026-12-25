#pragma once

#include "Containers/Ticker.h"
#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Net/BSNetFiles.h"
#include "Net/BSNetGuestWorld.h"
#include "Net/BSNetHostWorld.h"
#include "Net/BSNetMenuView.h"
#include "Net/BSNetPlay.h"
#include "Net/BSNetPortOpener.h"
#include "Net/BSNetSessions.h"
#include "Net/BSNetSocket.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UI/Menus/BSMenuTexts.h"
#include "BSNetSubsystem.generated.h"

class UBSMenuSubsystem;
class UBSNetOverlayWidget;
struct FBSMenuLaunch;

/** Signal d'équipe à l'écran ; un seul par joueur. */
struct FBSNetShownSignal
{
	FBSNetSignal Signal;
	/** Heure de pose (FPlatformTime::Seconds). */
	double AtS = 0.0;
	/** Unique et gardé toute sa vie : sa marque glisse à l'écran au lieu de sauter. */
	int32 Id = 0;
};

/**
 * Jeu en ligne, du salon à l'écran de fin (portage de net_session.gd, net_launch.gd et direct_lobby.gd). Il vit avec le jeu
 * lancé, donc d'une carte à l'autre : la liaison ne tombe pas pendant un chargement.
 *
 *   UBSNetSubsystem* Net = UBSNetSubsystem::Of(this);
 *   Net->Host(0, TEXT("severe"));                          // hôte : salon ouvert sur le port de net.json
 *   Net->Join(TEXT("192.168.1.20"), TEXT("breche"));       // invité : texte d'erreur, vide si l'appel part
 *   Net->SetReady(true);  Net->StartMatch();               // invité, puis hôte
 *
 * Sans écran de salon : `bs.Net host | join <adresse> | hero <id> | ready | start | leave | status`, ou au lancement
 * -BSNet=host[:port] | join:adresse[:port], -BSNetExpect=N (l'hôte part seul quand N invités sont prêts),
 * -BSNetLag=ms, -BSNetLoss=0..0.5 et -BSNetCut=T:D (mauvais réseau simulé, pour les essais).
 */
UCLASS()
class BESTSLAYER_API UBSNetSubsystem : public UGameInstanceSubsystem, public IBSNetHostHooks, public IBSNetGuestHooks
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Celui du jeu en cours ; nul hors d'une partie lancée. */
	static UBSNetSubsystem* Of(const UObject* Context);

	// --- Salon --------------------------------------------------------------------------------------------------------
	/** Ouvre un salon ; Port 0 : celui de net.json. Vide si c'est fait, sinon la phrase à montrer. */
	FString Host(int32 Port, const FString& HeroId);
	/** Rejoint une adresse. Vide si l'appel part, sinon la phrase à montrer ; la suite se lit à l'écran du salon. */
	FString Join(const FString& Address, const FString& HeroId);
	/** Quitte la session ; en partie, l'invité revient à l'accueil et l'hôte la ferme pour tous. */
	void Leave();
	bool ChooseHero(const FString& HeroId);
	/** Invité : prêt, ou plus prêt. */
	bool SetReady(bool bReady);
	/** Hôte : mode, difficulté, carte. Faux si le réglage n'existe pas ou n'est pas encore jouable en ligne (Débordement). */
	bool SetOptions(const FBSNetOptions& Options);
	/** Hôte : lance la partie quand tout le monde est prêt. Seed 0 : tirée au sort. */
	bool StartMatch(int32 Seed = 0);

	EBSNetState GetState() const;
	/** Salon du moment ; nul hors ligne. */
	const FBSNetLobby* GetLobby() const;
	bool IsHost() const { return HostSession.IsValid(); }
	bool IsGuest() const { return GuestSession.IsValid(); }
	bool IsOnline() const { return GetState() != EBSNetState::Offline; }
	/** Une partie en ligne se joue (ou se charge) : ni pause, ni ralenti, ni sauvegarde en cours de route. */
	bool IsOnlineMatch() const;
	/** Nom, dans le profil, de la partie en ligne que ce poste héberge ; vide hors ligne ou chez un invité. */
	FString GetHostedRunId() const;
	/** Mesures de l'hôte, prises comme celles de ses invités ; faux si aucune partie hébergée ne tourne. */
	bool ReadHostedRun(FBSNetRun& Out) const;
	int32 GetMySlot() const;
	/** Adresses à donner aux amis, port compris s'il n'est pas celui par défaut. */
	TArray<FString> GetShareAddresses() const;
	/** Hôte : ouverture automatique du port sur la box ; None hors de ce cas. */
	EBSNetNat GetNat() const { return PortOpener.GetNat(); }
	/** Aller-retour (ms) avec l'hôte, ou le pire des invités ; 0 : inconnu. */
	double GetPingMs() const;
	/** Invité en reprise : secondes avant l'abandon ; −1 sinon. */
	double GetReconnectSeconds() const;
	const FBSMenuTexts& GetTexts();

	// --- Partie -------------------------------------------------------------------------------------------------------
	/**
	 * « Rejouer » ou « Accueil » choisi dans un menu. Vrai : le réseau s'en charge (« Rejouer » ramène au salon, à l'accueil,
	 * pour changer de héros ; « Accueil » quitte la session) et le menu ne recharge rien lui-même.
	 */
	bool HandleMenuRestart(bool bToHome);
	/**
	 * « Lancer la partie » à l'accueil, avant que le menu n'efface la partie suspendue. Vrai : un salon est ouvert, ces choix
	 * sont ceux du groupe. L'hôte part dès que tous sont prêts, l'invité prend son héros et se dit prêt.
	 */
	bool HandleMenuLaunch(const FBSMenuLaunch& Choice);
	/** Montre un point à l'équipe (coordonnées du monde, cm) ; Target : ennemi ou objet visé, nul pour un ralliement. */
	bool SendTeamSignal(EBSNetSignal Kind, const FVector& WorldPos, const AActor* Target);
	const TArray<FBSNetShownSignal>& GetSignals() const { return Signals; }
	/** Acteur montré par un signal ; nul s'il est mort ou parti. */
	AActor* ActorOf(int32 EntityId) const;
	/** Cet acteur existe chez tous les joueurs : il peut être montré. */
	bool IsShared(const AActor* Actor) const;
	TArray<AActor*> SignalObjects() const;
	ACharacter* GetHeroOf(int32 Slot) const;
	const FBSNetSignalTuning& GetSignalTuning() const { return SignalTuning; }
	/** Nom du joueur, même juste après son départ ; « J2 » s'il n'en a pas. */
	FString NameOf(int32 Slot) const;
	/** Ce joueur est dans mon équipe : tous en coop, l'autre emplacement de mon camp au Débordement. */
	bool IsMate(int32 Slot) const;
	/** Joueur coupé en pleine partie, dont la place attend. */
	bool IsAway(int32 Slot) const;
	/** Nom choisi par ce joueur ; vide s'il n'en a pas, ou hors ligne. */
	FString ChosenNameOf(int32 Slot) const;

	/** Monde de l'invité ; nul chez l'hôte et hors ligne. Il survit à la session tant que son écran de fin est ouvert. */
	FBSNetGuestWorld* GetGuestWorld() const { return GuestWorld.Get(); }
	/** Image de l'invité, appelée par son contrôleur une fois les commandes lues : ticks dus, puis affichage. */
	void GuestFrame(UWorld& World, float DeltaSeconds);
	/** Ce monde est l'arène de la partie en ligne en cours. */
	bool IsMatchWorld(const UWorld* World) const;

	/** Commandes de console, voir la description de la classe. */
	void RunCommand(const TArray<FString>& Args);

	// --- IBSNetHostHooks, IBSNetGuestHooks ---
	virtual void OpenHostArena(const FBSNetSetup& Setup) override;
	virtual void HostLobbyReady() override;
	virtual void OpenGuestArena(const FBSNetSetup& Setup) override;
	virtual void GuestLobbyReady() override;
	virtual void GuestSessionOver(bool bPlayed) override;
	virtual void KeepTicket(const FBSNetTicket* Ticket) override;
	virtual void ShowTeamSignal(const FBSNetSignal& Signal) override;
	/** Débordement quitté par le joueur : fait à la prochaine image, la partie est encore en train de parler. */
	virtual void LeaveGuestMatch() override { bQuitDue = true; }

private:
	bool EnsureData();
	bool OpenSocket(int32 Port, FString& OutError);
	/** Datagramme de partie, ou question d'un joueur du même réseau qui cherche un salon. */
	void TakeDatagram(const FString& From, const TArray<uint8>& Bytes, int64 Now);
	/** Écran « Coop en ligne » ouvert, hors session : cherche les salons du réseau local ; sinon ferme la prise de recherche. */
	void SearchNearby();
	/** Codes des adresses à donner, au même rang ; vide sans code. */
	TArray<FString> CodesOf(const TArray<FString>& Addresses) const;
	/** Place gardée après un jeu fermé ou planté en pleine partie : secondes restantes (0 : aucune) et adresse de l'hôte. */
	int32 ReadResume(FString& OutAddress) const;
	/** Coupe la prise et oublie la session. Le monde de l'invité reste jusqu'à la fin de sa carte. */
	void Drop();
	void DropWorlds();
	bool Step(float DeltaTime);
	/** Réseau d'une image : arrivées, renvois, délais, avis. */
	void Pump();
	void TakeNotices();
	static TArray<FBSMenuOnlineArg> ArgsOf(const FBSNetNotice& Notice);
	FString Phrase(const FBSNetNotice& Notice);
	void OpenDueArena();
	/** Arène d'invité ouverte sans session (l'hôte est parti pendant le chargement) : retour à l'accueil. */
	void LeaveOrphanArena();
	void GoHome();
	void KeepWorldRunning();
	/** Hôte seul dans sa partie : un menu ou un écran de cartes ouvert la fige, comme en solo. */
	void PauseAlone(UWorld& World);
	/** Demande de l'écran « Coop en ligne » (BSMenuOnline.h). */
	void HandleOnlineRequest(const FString& Id, const FString& Arg);
	/** Donne l'état de la session à l'écran du salon et à celui de la reconnexion. */
	void PublishView();
	void PublishSession(UBSMenuSubsystem& Menus);
	/** Message pour l'écran du salon ; TextKey : clé de fr.po. */
	void Tell(const FString& TextKey, const TArray<FBSMenuOnlineArg>& Args = TArray<FBSMenuOnlineArg>());
	/** Tell, et la phrase pour le journal. */
	FString Fail(const FString& TextKey);
	/** Partie demandée par l'hôte avant que tous soient prêts : elle part au dernier « prêt ». */
	void StartWhenReady();
	/** Après la fin : au hub, chacun est chez soi, la session est quittée. */
	void LeaveAtHub();
	/** Accueil remis à l'écran après « Lancer la partie », en attendant les autres. */
	void ShowHomeAgain();
	void ShowOverlay();
	void RunLaunchOptions();
	void RunCut();
	void HandlePreTick(UWorld* World, ELevelTick TickType, float DeltaSeconds);
	void HandlePostTick(UWorld* World, ELevelTick TickType, float DeltaSeconds);
	void HandleWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources);
	UWorld* PlayWorld() const;
	static int64 NowMs();
	static int64 NowUnix();

	bool bDataTried = false;
	bool bDataOk = false;
	FBSNetConfig Config;
	FBSNetCatalog Catalog;
	FBSNetBuild Build;
	FBSNetSignalTuning SignalTuning;
	FBSMenuTexts Texts;
	bool bTextsTried = false;

	// Ordre de vie : chacun s'appuie sur ceux d'avant
	FBSNetSecureRandom Random;
	TUniquePtr<FBSNetUdpSocket> Socket;
	TUniquePtr<FBSNetUdpLink> Link;
	TUniquePtr<FBSNetHostWorld> HostWorld;
	TUniquePtr<FBSNetGuestWorld> GuestWorld;
	TUniquePtr<FBSNetHostSession> HostSession;
	TUniquePtr<FBSNetGuestSession> GuestSession;
	int32 OpenPort = 0;
	FBSNetPortOpener PortOpener;
	FString JoinAddress;
	/** L'invité a tapé un code : un hôte muet se dit autrement. */
	bool bJoinByCode = false;
	TUniquePtr<IBSNetSessionService> Finder;
	/** Prise de la recherche, à part de celle de la partie ; nulle quand rien ne cherche. */
	TUniquePtr<FBSNetUdpSocket> SearchSocket;
	/** La prise a été refusée : pas de nouvel essai avant la prochaine ouverture de l'écran. */
	bool bSearchFailed = false;
	uint32 TableSerial = 0;
	/** Billet de retour relu une fois par seconde, pas à chaque image. */
	double ResumeReadS = -100.0;
	FBSNetTicket ResumeTicket;
	bool bResumeTicket = false;
	/** Nom demandé par l'écran (« online.name »), gardé jusqu'à la fermeture du jeu. */
	FString MyName;
	/** Joueurs du dernier salon connu : un départ se dit encore avec son nom. */
	TArray<FBSNetPlayer> KnownPlayers;
	/** Session finie : prise à couper à cette heure (les adieux partent d'abord) ; 0 : rien à couper. */
	int64 DropAtMs = 0;
	bool bHomeDue = false;
	/** Accueil de secours après une partie perdue (FPlatformTime::Seconds) ; 0 : rien d'attendu. */
	double HomeAtS = 0.0;
	bool bHomeAgain = false;
	/** L'hôte a demandé la partie ; DueSeed : graine tapée à l'accueil, 0 au hasard. */
	bool bStartDue = false;
	int32 DueSeed = 0;
	/** L'arène en ligne vient de se fermer après sa fin : le prochain monde dit si le joueur garde le salon. */
	bool bAfterMatch = false;
	/** Pause mise par PauseAlone, à lever quand le menu se ferme. */
	bool bPausedAlone = false;

	/** Arène à ouvrir dès qu'aucun autre départ n'est en cours. */
	bool bArenaDue = false;
	bool bQuitDue = false;
	/** Le départ de l'accueil vers l'arène est le nôtre, pas un autre choix du joueur. */
	bool bTravels = false;
	FBSNetSetup DueSetup;
	/** Numéro de la partie, écrit dans l'adresse de sa carte (?BSNetMatch=). */
	int32 MatchSerial = 0;

	FBSNetTickClock Clock;
	double LastTickS = 0.0;
	int64 HostTick = 0;
	/** Tick de l'hôte ouvert avant le pas du monde, à refermer après. */
	bool bTickOpen = false;

	/** Message montré par l'écran du salon, et dernier état qui lui a été donné. */
	FBSMenuOnlineNotice Told;
	FBSMenuOnlineView SentView;
	bool bViewSent = false;
	bool bReconnectShown = false;
	/** Adresses de ce PC : les cartes réseau ne se relisent pas à chaque image. */
	TArray<FString> Shares;
	double SharesS = -100.0;
	EBSNetState ToldState = EBSNetState::Offline;
	TArray<FBSNetShownSignal> Signals;
	int32 SignalSerial = 0;
	double SignalSentS = -100.0;
	TWeakObjectPtr<UBSNetOverlayWidget> Overlay;

	FTSTicker::FDelegateHandle StepHandle;
	FDelegateHandle PreHandle;
	FDelegateHandle PostHandle;
	FDelegateHandle CleanupHandle;
	FDelegateHandle RequestHandle;
	FDelegateHandle ClosingHandle;

	/** Partie en ligne restée ouverte dans le profil : comptée perdue, sauf si un billet de retour frais l'attend encore. */
	void SettleLeftRun();

	// Options de lancement
	FBSNetLaunch LaunchAsk;
	bool bLaunchDone = true;
	int32 ExpectGuests = 0;
	bool bAutoReady = false;
	int32 FakeLagMs = 0;
	float FakeLoss = 0.f;
	FBSNetCutPlan Cut;
	double CutStartS = -1.0;
	bool bCutOn = false;
};
