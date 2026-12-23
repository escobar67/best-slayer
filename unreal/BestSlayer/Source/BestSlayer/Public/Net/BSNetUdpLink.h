#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetTransport.h"

struct FBSNetConfig;

/** Sortie de datagrammes (une prise UDP, ou un réseau simulé dans les tests). Address : « ip:port ». */
class IBSNetDatagrams
{
public:
	virtual ~IBSNetDatagrams() = default;
	virtual void SendTo(const FString& Address, const TArray<uint8>& Bytes) = 0;
};

/**
 * Liaison UDP du jeu : remplace ENet (Godot). Connexion en deux allers-retours avec un défi sans mémoire (une adresse
 * usurpée ne coûte rien à l'hôte), accusés et mesure d'aller-retour sur chaque paquet, messages fiables ordonnés
 * découpés en morceaux et renvoyés, messages non fiables livrés dès leur arrivée, jamais deux fois.
 * Logique pure : la prise, l'heure et l'aléa viennent de l'extérieur. Rien n'est chiffré, comme avec ENet.
 */
class BESTSLAYER_API FBSNetUdpLink : public IBSNetTransport
{
public:
	/** Morceau d'un message fiable, charge d'un paquet et taille d'un message au plus (octets). */
	static constexpr int32 ChunkBytes = 1000;
	static constexpr int32 PayloadBytes = 1201;
	static constexpr int32 HostMessageMax = 512 * 1024;
	/** Un invité n'a rien de long à dire. */
	static constexpr int32 GuestMessageMax = 4096;
	/** Demande de connexion bourrée : la réponse de l'hôte est toujours plus petite (pas d'amplification). */
	static constexpr int32 HelloBytes = 512;

	struct FCounters
	{
		int32 Sent = 0;
		int32 Received = 0;
		int32 Resent = 0;
		int32 Late = 0;
		int32 Malformed = 0;
		int32 Foreign = 0;
	};

	FBSNetUdpLink(IBSNetDatagrams& InOut, IBSNetRandom& InRandom, const FBSNetConfig& InConfig);

	/** Session à prévenir ; à poser avant Listen ou Connect. */
	IBSNetTransportEvents* Events = nullptr;
	FCounters Counters;

	/** Hôte : accepte les connexions. */
	void Listen();
	/** Coupe tout, en prévenant les pairs. */
	void Close();
	/** Datagramme reçu. */
	void Receive(const FString& Address, const TArray<uint8>& Bytes, int64 NowMs);
	/** Renvois, accusés, délais de coupure ; à chaque image. */
	void Tick(int64 NowMs);

	virtual void Send(int32 Peer, EBSNetChannel Channel, const TArray<uint8>& Bytes) override;
	virtual void Disconnect(int32 Peer, EBSNetBye Why) override;
	virtual void SetLoading(int32 Peer, bool bLoading) override;
	virtual bool Quality(int32 Peer, double& OutLoss, double& OutRttMs) const override;
	virtual void Connect(const FString& Address) override;

	int32 PeerCount() const { return Peers.Num(); }
	bool IsConnecting() const { return Dial != EDial::Idle; }
	/** Octets fiables encore à envoyer à un pair. */
	int32 Backlog(int32 Peer) const;

private:
	enum class EDial : uint8 { Idle, Asking, Answering };
	struct FChunk
	{
		int32 Id = 0;
		int32 Flags = 0;
		TArray<uint8> Bytes;
		int64 SentMs = -1;
		int32 Tries = 0;
	};
	struct FSent
	{
		int32 Seq = 0;
		int64 AtMs = 0;
		/** Porte un message : l'autre poste l'accuse tout de suite, l'aller-retour se mesure dessus. */
		bool bAnswered = false;
		TArray<int32> Chunks;
	};
	struct FPeer
	{
		int32 Id = 0;
		FString Address;
		uint32 TokenA = 0;
		uint32 TokenB = 0;
		int32 OutSeq = 0;
		int32 InSeq = 0;
		uint32 InBits = 0;
		bool bHeard = false;
		bool bAckDue = false;
		bool bLoading = false;
		int64 LastHeardMs = 0;
		int64 LastSentMs = 0;
		double RttMs = 100.0;
		double RttVar = 50.0;
		bool bRttKnown = false;
		TArray<FSent> Sent;
		TArray<FChunk> Out;
		int32 NextChunk = 0;
		double Credit = 8.0;
		int32 NextIn = 0;
		TArray<FChunk> In;
		TArray<uint8> Assembly;
		// Seconde en cours et résultat de la précédente
		int64 WindowMs = 0;
		int32 WindowAcked = 0;
		int32 WindowLost = 0;
		double Loss = 0.0;
		bool bDrop = false;
	};

	FPeer* Find(int32 Id);
	const FPeer* Find(int32 Id) const;
	FPeer& AddPeer(int32 Id, const FString& Address, uint32 A, uint32 B, int64 NowMs);
	void Cookie(const FString& Address, uint32 SaltA, uint32 SaltB, uint32& OutA, uint32& OutB) const;
	void SendHandshake(const FString& Address, int32 Kind, uint32 A, uint32 B, uint32 C, uint32 D, bool bPad);
	void SendPacket(FPeer& P, const TArray<uint8>& Payload, const TArray<int32>& Chunks);
	void FlushReliable(FPeer& P, double DeltaMs);
	void OnHandshake(const FString& Address, int32 Kind, const TArray<uint8>& Bytes);
	void OnData(int32 PeerId, const TArray<uint8>& Bytes, bool bHasAck);
	void OnAck(FPeer& P, int32 Ack, uint32 Bits);
	bool TakeChunk(FPeer& P, const FChunk& Chunk);
	void Farewell(const FPeer& P, EBSNetBye Why);

	IBSNetDatagrams& Out;
	IBSNetRandom& Random;
	const FBSNetConfig& Config;
	TArray<FPeer> Peers;
	bool bHost = false;
	int32 NextPeer = 2;
	int64 Now = 0;
	/** Heure du dernier Tick. */
	int64 TickedMs = 0;
	bool bClock = false;
	uint32 Key[4] = {};
	// Invité : connexion en cours
	EDial Dial = EDial::Idle;
	FString DialAddress;
	uint32 DialSalt[2] = {};
	uint32 DialCookie[2] = {};
	int64 DialUntilMs = -1;
	int64 DialNextMs = 0;
};
