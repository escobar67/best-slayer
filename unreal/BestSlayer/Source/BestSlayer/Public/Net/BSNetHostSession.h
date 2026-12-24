#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetConfig.h"
#include "Net/BSNetInput.h"
#include "Net/BSNetMessages.h"
#include "Net/BSNetPrediction.h"
#include "Net/BSNetPvp.h"
#include "Net/BSNetReplicator.h"
#include "Net/BSNetSlots.h"
#include "Net/BSNetTransport.h"

/** Où en est la session d'un poste. */
enum class EBSNetState : uint8 { Offline, Hosting, Joining, Lobby, Loading, Running };

/** Fait de la session à montrer au joueur ou à noter ; Code : clé de texte « net.<Code> » ou motif de refus. */
struct BESTSLAYER_API FBSNetNotice
{
	enum class EKind : uint8
	{
		/** Salon ou réglages changés. */
		LobbyChanged,
		/** Un joueur arrive, revient, est coupé, ou part pour de bon. */
		PlayerJoined, PlayerBack, PlayerCut, PlayerLeft,
		/** Hôte : invité refusé. Invité : entrée refusée, session finie, reprise en cours ou réussie. */
		Refused, Closed, Reconnecting, Resumed,
		/** Hôte : plus aucun invité au moment de partir, le salon rouvre. */
		LaunchDropped
	};
	EKind Kind = EKind::LobbyChanged;
	int32 Slot = 0;
	FString Code;
	FString Guest;
	FString Host;
};

/**
 * Partie de l'hôte vue par le réseau. L'hôte joue une partie normale ; cette interface la lit et lui soumet les gestes
 * et les demandes des invités. Les règles (coût, portée, droits) restent dans la partie : la session ne fait que
 * transmettre un emplacement sûr.
 */
class IBSNetHostGame
{
public:
	virtual ~IBSNetHostGame() = default;
	/** Charge l'arène ; la partie appelle ensuite ArenaReady. */
	virtual void LoadArena(const FBSNetSetup& Setup) = 0;
	/** Retour au salon après une partie. */
	virtual void ShowLobby() = 0;

	virtual TArray<int32> HeroSlots() const = 0;
	virtual FString HeroOf(int32 Slot) const = 0;
	virtual TArray<FString> Mutators() const = 0;
	/** Gestes d'un invité pour ce tick (0 à 2 trames ; bHold : le héros attend sur place). */
	virtual void SubmitInput(int32 Slot, const FBSNetHostInputs& Inputs) = 0;
	/** Joueur coupé, pendant le délai de grâce. Coop : son héros est immobile et invulnérable ; Débordement : un bot le mène. */
	virtual void SetAbsent(int32 Slot, bool bAbsent) = 0;
	/** Le joueur ne reviendra pas. Coop : son héros quitte la partie ; Débordement : un bot garde sa place. */
	virtual void LeaveMatch(int32 Slot) = 0;

	/** Relève le monde pour cet instantané ; les changements d'entités sont déjà passés par le réplicateur. */
	virtual void ReadWorld(TArray<FBSNetHeroState>& Heroes, TArray<FBSNetEntityState>& Entities) = 0;
	virtual bool ReadAck(int32 Slot, FBSNetAck& Out) = 0;
	virtual FBSNetSlotState ReadSlot(int32 Slot) = 0;
	virtual TArray<FBSNetMark> ReadMarks(int32 Slot) = 0;
	virtual FBSNetRun ReadRun(int32 Slot) = 0;
	virtual FBSNetHeroSave SaveHero(int32 Slot) = 0;

	/** Offres ouvertes d'un joueur, dans l'ordre. */
	virtual TArray<FBSNetOffer> OpenOffers(int32 Slot) = 0;
	/** Chaque demande renvoie un motif de refus, vide si elle est acceptée. */
	virtual FString ChooseOffer(int32 Slot, int32 OfferId, int32 Index) = 0;
	virtual FString Reroll(int32 Slot, int32 OfferId) = 0;
	/** Une carte de l'offre est au maximum : la remplacer. */
	virtual void RefreshOffer(int32 Slot, int32 OfferId) = 0;
	virtual FBSNetShop ReadShop(int32 Slot) = 0;
	virtual FString BuyAtMerchant(int32 Slot, int32 Index) = 0;
	/** Request : voir FBSForgeSession::Ask. Vide si payé et posé, sinon le numéro du refus (EBSForgeRefusal). */
	virtual FString BuyAtForge(int32 Slot, const FString& Request) = 0;
	/** L'écran d'offre ou de forge d'un invité est ouvert : la pause entre deux vagues l'attend. */
	virtual void SetScreenOpen(int32 Slot, bool bForge, bool bOpen) = 0;
	virtual FString PressInteract(int32 Slot) = 0;
	virtual FString SendPvp(int32 Slot, const FString& Kind, const FString& Affix) = 0;
	virtual void ShowSignal(const FBSNetSignal& Signal) = 0;
};

/**
 * Session de l'hôte (portage de net_session.gd et de ses parties auth, lobby, tick, requests, resume). Logique pure : la
 * liaison, l'heure, l'aléa et la partie viennent de l'extérieur. L'hôte ne croit jamais un invité : son emplacement vient
 * de sa liaison, chaque message est borné, limité en débit et n'est lu que dans l'état où il sert.
 */
class BESTSLAYER_API FBSNetHostSession : public IBSNetTransportEvents
{
public:
	struct FCounters
	{
		int32 Refused = 0;
		int32 UnknownSender = 0;
		int32 RateLimited = 0;
		int32 Malformed = 0;
		int32 RefusedRequests = 0;
		int32 ImagesSent = 0;
		int32 ImagesRefused = 0;
		int32 BadPongs = 0;
	};
	static constexpr int32 SlotStateEvery = 15;
	static constexpr int32 LeadStep = 2;
	static constexpr int64 PingKeepMs = 5000;

	FBSNetHostSession(IBSNetTransport& InLink, IBSNetHostGame& InGame, IBSNetRandom& InRandom, const FBSNetConfig& InConfig,
		const FBSNetCatalog& InCatalog, const FBSNetBuild& InBuild);

	// --- Salon --------------------------------------------------------------------------------------------------------
	void Open(const FString& HeroId, int64 NowMs);
	/** Nom de l'hôte dans le salon. */
	void SetName(const FString& Name);
	/** Salon seulement : renvoie un invité, prêt ou non. Faux si la place n'est pas celle d'un invité présent. */
	bool RemoveGuest(int32 Slot);
	/** Ferme la session en prévenant les invités. La liaison se coupe refusal_linger_ms plus tard, à l'appelant de la fermer. */
	void Close();
	bool ChooseHero(const FString& HeroId);
	bool SetOptions(const FBSNetOptions& Options);
	/** Lance la partie ; Seed 0 : tirée au sort. Faux hors du salon. */
	bool Start(int32 Seed = 0);
	const FBSNetLobby& GetLobby() const { return Lobby; }
	const FBSNetConfig& GetConfig() const { return Config; }

	// --- Partie -------------------------------------------------------------------------------------------------------
	/** L'arène de l'hôte est chargée et sa partie prête : tout le monde part. */
	void ArenaReady(int64 Tick);
	/** Chaque tick de la partie, avant son pas : gestes des invités et départs. */
	void BeginTick(int64 Tick);
	/** Après le pas du même tick : monde, accusés et états privés. L'accusé décrit donc bien la dernière trame jouée. */
	void EndTick(int64 Tick);
	/** Fin : gagnée ou perdue, tout le monde retourne au salon ; abandonnée, la session se ferme. */
	void MatchEnded(const FBSNetEnded& Result);
	/** Une offre s'ouvre ou change pour ce joueur ; l'étal du Marchand s'ouvre ou change. */
	void OfferChanged(int32 Slot, int32 OfferId);
	void ShopChanged(int32 Slot);
	/** Un objet est entré dans l'inventaire d'un invité : sa liste complète lui repart, il pose ce qui lui manque. */
	void ItemsChanged(int32 Slot);
	/** Signal d'équipe de l'hôte. */
	void SendSignal(const FBSNetSignal& Signal);
	/** Entités, coups et événements passent par lui ; nul hors partie. */
	FBSNetReplicator* World() { return bWorld ? &Replicator : nullptr; }
	/** Rembobinage des duels ; nul hors du Débordement. */
	FBSNetPvpRewind* Rewind() { return bWorld && Setup.Options.IsPvp() ? &PvpRewind : nullptr; }

	/** Chaque image : délais, pings, départ des refusés. */
	void Tick(int64 NowMs);

	EBSNetState GetState() const { return State; }
	const FBSNetSetup& GetSetup() const { return Setup; }
	const FBSNetSlots& GetSlots() const { return Slots; }
	int32 GetSnapshotHz() const { return Rate.Hz; }
	/** Aller-retour (ms) mesuré avec un invité, 0 inconnu. */
	double RttOf(int32 Slot) const;
	TArray<FBSNetNotice> TakeNotices();
	FCounters Counters;

	virtual void OnPeerConnected(int32 Peer) override;
	virtual void OnPeerDisconnected(int32 Peer, EBSNetBye Why) override;
	virtual void OnPeerMessage(int32 Peer, EBSNetChannel Channel, const TArray<uint8>& Bytes) override;
	virtual void OnConnectFailed() override {}

private:
	/** Liaison, acceptée ou non. */
	struct FLinkPeer
	{
		int32 Id = 0;
		int64 SinceMs = 0;
		int32 Hellos = 0;
		bool bRefused = false;
		int64 CutAtMs = -1;
		/** Débit de la seconde en cours. */
		int64 RateMs = 0;
		int32 InputCount = 0;
		int32 ReliableCount = 0;
		int32 PongCount = 0;
	};
	struct FPing
	{
		int32 Seq = 0;
		int64 AtMs = 0;
	};
	/** Invité dans une partie. */
	struct FGuest
	{
		int32 Slot = 0;
		FBSNetInputReceiver Rx;
		int32 Held = 0;
		int32 DepthSum = 0;
		int32 DepthTicks = 0;
		int32 Starved = 0;
		bool bReady = false;
		int64 ReadyDeadlineMs = 0;
		/** Jeu relancé : il recharge l'arène avant de reprendre sa place. */
		bool bCold = false;
		FBSNetSlotState Known;
		bool bKnown = false;
		TArray<FBSNetMark> Marks;
		int64 ImageMs = -1000000;
		int64 SignalMs = -1000000;
		int64 LastInputTick = -1;
		TArray<FPing> Pings;
		double RttMs = 0.0;
		bool bRtt = false;
	};

	FLinkPeer* FindPeer(int32 Peer);
	FGuest* FindGuest(int32 Slot);
	FGuest& NewGuest(int32 Slot);
	void DropGuest(int32 Slot);
	void Note(FBSNetNotice::EKind Kind, int32 Slot = 0, const FString& Code = FString());

	void SendTo(int32 Slot, const FBSNetWriter& W);
	void SendAll(const FBSNetWriter& W);
	/** bFresh : reprise, les offres connues de l'invité n'ont plus cours. */
	void SendItems(int32 Slot, bool bFresh);
	void SendOffer(int32 Slot, const FBSNetOffer& Offer);
	void SendAnswer(int32 Slot, const FBSNetRequest& R, const FString& Reason);
	void BroadcastLobby();
	void Refuse(FLinkPeer& P, const FBSNetVerdict& Verdict);
	void CutLater(int32 Peer);
	/** Renvoie un invité : motif, place libérée, liaison coupée un peu après. */
	void Kick(int32 Slot, const TCHAR* Code);
	void BackToLobby();

	void OnHello(int32 Peer, FBSNetReader& R);
	void OnRequest(int32 Slot, const FBSNetRequest& R);
	void OnOfferChoice(int32 Slot, const FBSNetRequest& R);
	void OnPong(FGuest& G, int32 Seq);
	void CheckAllReady();
	void ResumeGuest(int32 Slot, bool bCold);
	/** Retire de Setup les joueurs dont la place n'est plus tenue, et les nomme. */
	TArray<int32> DropGhosts();
	/** Plus un invité alors que la partie en attendait : retour au salon ; vrai si le départ est annulé. */
	bool DropLaunch();
	/** En partie : place rendue tout de suite, héros retiré. */
	void ReleaseSeat(int32 Slot, const TCHAR* Code);
	void BeginCold(int32 Slot);
	void FinishCold(int32 Slot);
	FBSNetGo GoInfo() const;
	void SendImage(int32 Slot);
	void SendWorld(int64 Tick);
	void SendSlotStates(int64 Tick);
	void SendMarks();
	void BroadcastSignal(const FBSNetSignal& Signal);
	/** Ces deux joueurs se montrent des points : la même équipe. */
	bool ShareSignals(int32 A, int32 B) const;
	void ClearMatch();

	IBSNetTransport& Link;
	IBSNetHostGame& Game;
	IBSNetRandom& Random;
	const FBSNetConfig& Config;
	const FBSNetCatalog& Catalog;
	FBSNetBuild Build;
	FBSNetSlots Slots;
	FBSNetReplicator Replicator;
	FBSNetPvpRewind PvpRewind;
	FBSNetSendRate Rate;
	EBSNetState State = EBSNetState::Offline;
	FBSNetLobby Lobby;
	FBSNetSetup Setup;
	TArray<FLinkPeer> Peers;
	TArray<FGuest> Guests;
	TArray<FBSNetNotice> Notices;
	bool bWorld = false;
	bool bLaunched = false;
	int64 Now = 0;
	int64 MatchTick = 0;
	int64 ReadyHardMs = 0;
	int64 RateNextMs = 0;
	int64 PingNextMs = 0;
	int64 HostSignalMs = -1000000;
	int32 PingSeq = 0;
};
