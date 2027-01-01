#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetHostSession.h"
#include "Net/BSNetReplica.h"

/** Partie d'un invité : des répliques, son héros prédit et ses écrans. Aucune règle n'est décidée ici. */
class IBSNetGuestGame
{
public:
	virtual ~IBSNetGuestGame() = default;
	/** Charge l'arène ; la partie appelle ensuite ArenaReady. */
	virtual void LoadArena(const FBSNetSetup& Setup) = 0;
	virtual void ShowLobby() = 0;
	/** Session finie : retour au menu. Le motif est dans les notifications. */
	virtual void ShowMenu() = 0;
	/** La partie commence (ou reprend) : héros présents, mutateurs, héros sauvé si Go.bResume. */
	virtual void BeginMatch(const FBSNetGo& Go) = 0;
	/** Accusé de l'hôte pour le héros prédit. */
	virtual void OnAck(const FBSNetAck& Ack) = 0;
	/** Reprise après une coupure : le héros prédit repart du premier accusé. */
	virtual void RestartPrediction() = 0;
	/** Reprise à chaud : tous les objets pris, dans l'ordre. Une réponse perdue pendant la coupure se rattrape ici. */
	virtual void OnItems(const TArray<FBSNetCard>& Items, bool bFresh) = 0;
	/** État privé : Groups nomme les groupes qui viennent de changer. */
	virtual void OnSlotState(const FBSNetSlotState& State, int32 Groups) = 0;
	virtual void OnOffer(const FBSNetOffer& Offer) = 0;
	virtual void OnShop(const FBSNetShop& Shop) = 0;
	virtual void OnAnswer(const FBSNetAnswer& Answer) = 0;
	virtual void OnMarks(const TArray<FBSNetMark>& Marks) = 0;
	virtual void OnSignal(const FBSNetSignal& Signal) = 0;
	virtual void OnEnded(const FBSNetEnded& Ended) = 0;
	/** Billet de retour à écrire sur le disque, ou à effacer (nul). */
	virtual void StoreTicket(const FBSNetTicket* Ticket) = 0;
	/** Partie en cours perdue de vue (hôte parti, reprise impossible) : gains de la dernière vague notée. */
	virtual void SettleLost(const FBSNetRun& Run) = 0;
};

/**
 * Session d'un invité (portage de net_session.gd et de ses parties, côté invité). Une coupure en pleine partie n'est pas
 * une fin : l'invité rappelle l'hôte toutes les reconnect_retry_s jusqu'à la fin du délai de grâce, puis reçoit une image
 * complète du monde. Un jeu relancé retrouve sa place grâce au billet écrit sur le disque.
 */
class BESTSLAYER_API FBSNetGuestSession : public IBSNetTransportEvents
{
public:
	struct FCounters
	{
		int32 Malformed = 0;
		int32 Unexpected = 0;
		int32 Reconnects = 0;
	};

	FBSNetGuestSession(IBSNetTransport& InLink, IBSNetGuestGame& InGame, const FBSNetConfig& InConfig, const FBSNetCatalog& InCatalog,
		const FBSNetBuild& InBuild);

	/** Rejoint une adresse saisie ; vide si l'appel part, sinon le motif (« bad_address »…). Saved : billet lu sur le disque. */
	FString Join(const FString& Text, const FString& HeroId, const FBSNetTicket* Saved, int64 NowMs, int64 NowUnix);
	/** Départ volontaire. */
	void Leave();
	/** Avant Join : le nom part avec la demande d'entrée. */
	void SetName(const FString& Name) { NameChoice = Name; }
	bool ChooseHero(const FString& HeroId);
	bool SetReady(bool bReady);
	/**
	 * L'invité est encore derrière son voile (bVeiled) et l'hôte peut l'attendre : ne pas se dire prêt. Faux avant la limite
	 * dure de l'hôte (2 délais) : une machine très lente entre alors en jeu, le reste de ses fichiers arrive en fond.
	 */
	bool HoldsReady(bool bVeiled) const { return State == EBSNetState::Loading && bVeiled && Now < ReadyByMs; }
	/** Arène chargée ; InWorld : répliques de cette partie, à garder jusqu'à ShowLobby ou ShowMenu. */
	void ArenaReady(FBSNetReplica* InWorld);
	/** Trame que le héros local vient de jouer. */
	void SubmitFrame(const FBSNetInputFrame& Frame);
	void Request(const FBSNetRequest& R);
	/** Chaque image. NowUnix : date du billet. */
	void Tick(int64 NowMs, int64 NowUnix);
	/** Essai : coupe la liaison comme une panne. */
	void SimulateCut();

	EBSNetState GetState() const { return State; }
	const FBSNetLobby& GetLobby() const { return Lobby; }
	const FBSNetSetup& GetSetup() const { return Setup; }
	const FBSNetSlotState& GetSlotState() const { return Mine; }
	int32 GetSlot() const { return MySlot; }
	/** Reprise en cours, et secondes avant l'abandon. */
	bool IsReconnecting() const { return Phase != EPhase::None; }
	double SecondsLeft() const;
	/** Aller-retour annoncé par l'hôte (Débordement), sinon mesuré par la liaison. */
	double RttMs() const;
	/**
	 * Débordement : tick de l'hôte auquel ma prochaine trame sera jouée, pour dater les Brèches annoncées. SimTick : dernière
	 * trame jouée par le héros prédit.
	 */
	double PredictedHostTick(uint32 SimTick) const;
	TArray<FBSNetNotice> TakeNotices();
	/** Boss déjà vus entrer dans le profil de ce joueur, un bit chacun ; dit à l'hôte avec le héros et « prêt ». */
	TFunction<int32()> SeenBosses;
	/** Carte promise par son Foyer (BSHearth::PromiseRank), dite avec eux. */
	TFunction<int32()> Promise;
	FCounters Counters;

	virtual void OnPeerConnected(int32 Peer) override;
	virtual void OnPeerDisconnected(int32 Peer, EBSNetBye Why) override;
	virtual void OnPeerMessage(int32 Peer, EBSNetChannel Channel, const TArray<uint8>& Bytes) override;
	virtual void OnConnectFailed() override;

private:
	/** Reprise : liaison à rouvrir, puis image attendue. */
	enum class EPhase : uint8 { None, Calling, WaitingImage };

	void Note(FBSNetNotice::EKind Kind, const FString& Code = FString(), const FString& Guest = FString(), const FString& Host = FString());
	void Send(const FBSNetWriter& W);
	void SendChoice();
	void BeginReconnect();
	void GiveUp(const TCHAR* Code);
	/** Fin de session vers le menu. */
	void Drop(const FString& Code, const FString& Guest = FString(), const FString& Host = FString());
	/** Partie finie sans bilan (hôte parti, renvoi) : gains notés gardés, puis menu. */
	void LoseMatch(const FString& Code);
	/** Dernier instantané arrivé trop tôt (avant « go » ou avant l'image). */
	void PlayPending();
	void ToLobby();
	void ClearMatch();
	void SaveTicket(int64 NowUnix);
	void OnAccept(FBSNetReader& R);
	void OnRefuse(FBSNetReader& R);
	void OnGo(FBSNetReader& R);
	void OnImage(const TArray<uint8>& Batch);
	void OnWorld(EBSNetMsg Type, const TArray<uint8>& Rest);

	IBSNetTransport& Link;
	IBSNetGuestGame& Game;
	const FBSNetConfig& Config;
	const FBSNetCatalog& Catalog;
	FBSNetBuild Build;
	EBSNetState State = EBSNetState::Offline;
	EPhase Phase = EPhase::None;
	/** Dernier état dit des écrans qui font attendre la pause entre deux vagues. */
	FBSNetRequest OfferScreen;
	FBSNetRequest ForgeScreen;
	FBSNetLobby Lobby;
	FBSNetSetup Setup;
	FBSNetReplica* World = nullptr;
	FBSNetInputSender Sender;
	FBSNetSlotState Mine;
	FString Target;
	FString HeroChoice;
	FString NameChoice;
	bool bReadyChoice = false;
	int32 MySlot = 0;
	TArray<uint8> Secret;
	bool bCold = false;
	bool bLinked = false;
	bool bArenaReady = false;
	bool bAwaitingImage = false;
	/** Heure de la dernière demande d'image : sans réponse (trop rapprochée, l'hôte l'a refusée), elle repart. */
	int64 ImageAskedMs = 0;
	TArray<uint8> PendingSnapshot;
	TArray<FBSNetNotice> Notices;
	int64 Now = 0;
	int64 DeadlineMs = 0;
	int64 RetryMs = 0;
	int64 BeatMs = 0;
	/** Dernier instant où il peut encore se dire prêt sans être renvoyé. */
	int64 ReadyByMs = 0;
	int64 TicketMs = 0;
	double HostRttMs = 0.0;
};
