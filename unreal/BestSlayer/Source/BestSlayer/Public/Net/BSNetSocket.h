#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetUdpLink.h"

class FInternetAddr;
class FSocket;
struct FBSNetResolver;

/** Aléa du système (secrets de reprise, défis de connexion). Jamais le tirage du jeu, jamais une graine. */
class BESTSLAYER_API FBSNetSecureRandom : public IBSNetRandom
{
public:
	virtual uint32 Next() override;
};

/** Mauvais réseau simulé, pour les essais : la moitié du retard et la perte s'appliquent à chaque sens. */
struct BESTSLAYER_API FBSNetFakeNetwork
{
	int32 LagMs = 0;
	float Loss = 0.f;
	bool IsOn() const { return LagMs > 0 || Loss > 0.f; }
};

/**
 * Prise UDP de la liaison : non bloquante, en IPv4 et en IPv6 quand le poste en a. Elle ne connaît que des datagrammes ;
 * connexion, renvois et accusés sont dans FBSNetUdpLink. Les noms (« ami.example ») sont cherchés sans figer l'image ; les
 * réponses reviennent ensuite sous le nom saisi, seule adresse que la liaison connaisse.
 */
class BESTSLAYER_API FBSNetUdpSocket : public IBSNetDatagrams
{
public:
	/** Datagrammes lus par image au plus : une avalanche ne fige pas le jeu. */
	static constexpr int32 MaxPerPoll = 2048;
	static constexpr int32 BufferBytes = 2048;
	/** Adresses gardées en mémoire. */
	static constexpr int32 CacheMax = 256;
	/** Prises IPv6 ouvertes une par une au plus (poste à plusieurs adresses). */
	static constexpr int32 OwnV6Max = 6;

	FBSNetUdpSocket();
	virtual ~FBSNetUdpSocket() override;
	FBSNetUdpSocket(const FBSNetUdpSocket&) = delete;
	FBSNetUdpSocket& operator=(const FBSNetUdpSocket&) = delete;

	/** Ouvre la prise ; Port 0 : port libre (invité). Faux et le motif si aucune famille d'adresses ne s'ouvre. */
	bool Open(int32 Port, FString& OutError);
	void Close();
	bool IsOpen() const { return Families.Num() > 0; }

	/** Reçoit un datagramme et l'adresse d'où il vient. */
	using FSink = TFunction<void(const FString&, const TArray<uint8>&)>;
	/** Remet tout ce qui est arrivé. */
	void Poll(const FSink& Sink, int64 NowMs);
	/** Autorise l'envoi à tout le réseau local (recherche de salons) ; faux si le système refuse. */
	bool AllowBroadcast();
	virtual void SendTo(const FString& Address, const TArray<uint8>& Bytes) override;

	/** La recherche du nom saisi a échoué ; vrai une seule fois. */
	bool TakeResolveFailure();

	/** Adresses de ce poste à donner aux amis (réseau local, puis tunnels comme Tailscale). */
	static TArray<FString> LocalAddresses();

	FBSNetFakeNetwork Fake;

private:
	struct FFamily
	{
		FSocket* Socket = nullptr;
		FName Protocol;
		/** Liée à une adresse précise du poste : ses réponses doivent partir d'elle. */
		bool bOwnAddress = false;
	};
	struct FKnown
	{
		FString Key;
		TSharedPtr<FInternetAddr> Address;
		uint64 UsedAt = 0;
		/** Prise par laquelle ce joueur est arrivé, si le poste en a plusieurs de la même famille ; nulle sinon. */
		FSocket* Via = nullptr;
	};
	struct FDelayed
	{
		int64 AtMs = 0;
		FString Address;
		TArray<uint8> Bytes;
		bool bOut = false;
	};

	/** At : adresse précise à lier ; nulle : toutes celles du poste. */
	bool OpenFamily(const FName& Protocol, int32 Port, FString& OutError, const FInternetAddr* At = nullptr);
	/** Hôte sous Windows : IPv6 sur chaque adresse à partager, quand « toutes » heurte la prise IPv4. */
	bool OpenOwnV6(int32 Port, FString& OutError);
	/** Retient par quelle prise ce joueur parle. */
	void NoteVia(const FString& Key, const FInternetAddr& From, const FFamily& Family);
	/** Adresse prête, ou nul si le nom est encore cherché. */
	TSharedPtr<FInternetAddr> Lookup(const FString& Key);
	void Remember(const FString& Key, const TSharedPtr<FInternetAddr>& Address);
	void TakeResolved();
	void SendNow(const FString& Address, const TArray<uint8>& Bytes);
	void DrainDelayed(const FSink& Sink, int64 NowMs);

	TArray<FFamily> Families;
	TArray<FKnown> Known;
	/** Nom saisi et son adresse numérique, une fois trouvée. */
	FString AliasName;
	FString AliasKey;
	TSharedPtr<FBSNetResolver> Resolver;
	bool bResolveFailed = false;
	uint64 Uses = 0;
	int64 LastMs = 0;
	TArray<FDelayed> Delayed;
	FBSNetSecureRandom Dice;
	TArray<uint8> Buffer;
	double LastSendWarnS = -100.0;
};
