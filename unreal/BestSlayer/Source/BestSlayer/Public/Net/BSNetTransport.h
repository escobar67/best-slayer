#pragma once

#include "CoreMinimal.h"

/** Canaux du protocole. Fiable : ordonné, jamais perdu. Les autres : jamais renvoyés, jamais en double, mais parfois
 * perdus ou dans le désordre : instantanés, accusés et entrées portent leur tick et s'en arrangent. */
enum class EBSNetChannel : uint8 { Reliable = 0, World = 1, Input = 2, Count = 3 };

/** Pourquoi une liaison se ferme : une panne (l'autre poste rappelle), ou un départ voulu (il n'y a plus personne à rappeler). */
enum class EBSNetBye : uint8 { Cut = 0, Left = 1 };

/** Ce que la liaison annonce à la session. */
class IBSNetTransportEvents
{
public:
	virtual ~IBSNetTransportEvents() = default;
	virtual void OnPeerConnected(int32 Peer) = 0;
	virtual void OnPeerDisconnected(int32 Peer, EBSNetBye Why) = 0;
	virtual void OnPeerMessage(int32 Peer, EBSNetChannel Channel, const TArray<uint8>& Bytes) = 0;
	/** Invité : l'hôte n'a pas répondu dans le délai. */
	virtual void OnConnectFailed() = 0;
};

/**
 * Liaison vue par une session. L'implémentation du jeu est FBSNetUdpLink ; un relais (Steam, EOS) n'aurait qu'à fournir
 * cette interface. Chez un invité, l'hôte est toujours le pair HostPeer.
 */
class IBSNetTransport
{
public:
	static constexpr int32 HostPeer = 1;
	virtual ~IBSNetTransport() = default;
	virtual void Send(int32 Peer, EBSNetChannel Channel, const TArray<uint8>& Bytes) = 0;
	/** Coupe un pair en lui disant pourquoi ; aucun OnPeerDisconnected n'est émis ici. */
	virtual void Disconnect(int32 Peer, EBSNetBye Why) = 0;
	/** Vrai : l'autre poste se fige en chargeant l'arène, délai de coupure allongé (loading_timeout_ms). */
	virtual void SetLoading(int32 Peer, bool bLoading) = 0;
	/** Perte (0 à 1) et aller-retour (ms) de la dernière seconde ; faux si rien n'est mesuré. */
	virtual bool Quality(int32 Peer, double& OutLoss, double& OutRttMs) const = 0;
	/** Invité : ouvre (ou rouvre) la liaison vers « adresse:port ». */
	virtual void Connect(const FString& Address) = 0;
};

/** Source d'aléa cryptographique (secrets, jetons) : jamais le tirage du gameplay. */
class IBSNetRandom
{
public:
	virtual ~IBSNetRandom() = default;
	virtual uint32 Next() = 0;
};
