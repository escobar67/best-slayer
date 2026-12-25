#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetLan.h"

struct FBSNetConfig;
struct FBSNetBuild;
struct FBSNetLobby;

/** Où joindre l'hôte demandé par le joueur. */
struct BESTSLAYER_API FBSNetWay
{
	/** À passer à IBSNetTransport::Connect. */
	FString Address;
	/** « code_typo », « code_letters », « code_length », ou un motif de BSNetAddress ; vide si c'est bon. */
	FString Error;
	bool bByCode = false;
	bool IsOk() const { return Error.IsEmpty(); }
};

/**
 * Comment des joueurs se trouvent : le code à donner, les parties visibles, et ce que vaut ce que tape l'invité. La partie
 * elle-même passe par IBSNetTransport. Brancher Steam ou EOS, c'est écrire une classe de chaque côté (amis et invitations
 * ici, relais là) et l'ajouter à BSNetSessions::Make ; ni la session, ni l'écran ne changent.
 */
class IBSNetSessionService
{
public:
	virtual ~IBSNetSessionService() = default;
	/** Hôte : code à donner pour cette adresse ; vide s'il n'y en a pas. */
	virtual FString CodeOf(const FString& Address, int32 OpenPort) const = 0;
	/** Hôte : datagramme reçu sur la prise de partie. Vrai s'il était pour la recherche ; OutReply à renvoyer s'il n'est pas vide. */
	virtual bool HostTake(const FString& From, const TArray<uint8>& Bytes, TFunctionRef<FBSNetLanCard()> Card, int64 NowMs, TArray<uint8>& OutReply) = 0;
	/** Invité : commence à chercher. */
	virtual void SearchStart(uint32 Nonce, const FBSNetBuild& Build) = 0;
	/** Invité : datagrammes à envoyer maintenant, un par adresse rendue ; Mine : adresses de ce poste. */
	virtual TArray<FString> SearchTick(const TArray<FString>& Mine, int64 NowMs, TArray<uint8>& OutBytes) = 0;
	virtual void SearchTake(const FString& From, const TArray<uint8>& Bytes, int64 NowMs) = 0;
	virtual TArray<FBSNetLanFound> Found(int64 NowMs) const = 0;
	/** Code, ou adresse tapée à la main. */
	virtual FBSNetWay Resolve(const FString& Typed, int64 NowMs) const = 0;
};

/** Sans serveur ni compte : codes qui contiennent l'adresse, et recherche sur le réseau local. */
class BESTSLAYER_API FBSNetDirectSessions : public IBSNetSessionService
{
public:
	explicit FBSNetDirectSessions(int32 InPort) : Port(InPort) {}
	virtual FString CodeOf(const FString& Address, int32 OpenPort) const override;
	virtual bool HostTake(const FString& From, const TArray<uint8>& Bytes, TFunctionRef<FBSNetLanCard()> Card, int64 NowMs, TArray<uint8>& OutReply) override;
	virtual void SearchStart(uint32 Nonce, const FBSNetBuild& Build) override;
	virtual TArray<FString> SearchTick(const TArray<FString>& Mine, int64 NowMs, TArray<uint8>& OutBytes) override;
	virtual void SearchTake(const FString& From, const TArray<uint8>& Bytes, int64 NowMs) override { Search.Take(From, Bytes, NowMs); }
	virtual TArray<FBSNetLanFound> Found(int64 NowMs) const override { return Search.List(NowMs); }
	virtual FBSNetWay Resolve(const FString& Typed, int64 NowMs) const override;

private:
	/** net.json > port. */
	int32 Port = 0;
	FBSNetLanHost Host;
	FBSNetLanSearch Search;
};

namespace BSNetSessions
{
	/** Service de coop.json > session_service. « direct » est le seul branché ; tout autre nom rend « direct » et dit pourquoi. À l'appelant de le détruire. */
	BESTSLAYER_API IBSNetSessionService* Make(const FBSNetConfig& Config, FString& OutWhy);
	/** Ce que l'hôte dit de son salon à qui cherche. bPlaying : partie lancée. */
	BESTSLAYER_API FBSNetLanCard CardOf(const FBSNetLobby& Lobby, const FBSNetBuild& Build, bool bPlaying, uint32 Serial, const TArray<FString>& Codes);
}
