#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetConfig.h"

#include <string>
#include <vector>

/** Résultat de l'ouverture automatique du port de l'hôte (portage de upnp_helper.gd). */
enum class EBSNetNat : uint8
{
	/** Pas tentée (invité, réglage coupé). */
	None,
	Searching,
	/** Port ouvert : l'adresse publique est à donner aux amis. */
	Open,
	/** L'opérateur partage l'adresse entre ses clients (100.64.0.0/10). */
	Cgnat,
	/** Box derrière une autre box. */
	DoubleNat,
	NoUpnp,
	/** La box a refusé, ou n'a pas donné d'adresse. */
	Failed
};

/** Service de la box qui ouvre les ports. */
struct BESTSLAYER_API FBSNetGateway
{
	/** Adresse IPv4 de la box et port de son service. */
	std::string Host;
	int32 Port = 0;
	std::string Path;
	/** « urn:schemas-upnp-org:service:WANIPConnection:1 », par exemple. */
	std::string Service;
	/** Adresse de ce PC sur le réseau de cette box. */
	std::string LocalAddress;
	/** Port ouvert côté Internet ; il diffère de celui du jeu quand un autre PC de la maison tient déjà le même. 0 : pas encore ouvert. */
	int32 OuterPort = 0;
	bool IsValid() const { return !Host.empty() && Port > 0 && !Service.empty(); }
};

/** Réponse d'une box à une recherche, et l'adresse de ce PC qui l'a reçue. */
struct BESTSLAYER_API FBSNetUpnpAnswer
{
	std::string Text;
	std::string From;
	std::string LocalAddress;
};

/** Accès au réseau d'une recherche UPnP : prises du système, ou une fausse box pour les tests. */
class IBSNetUpnpWire
{
public:
	virtual ~IBSNetUpnpWire() = default;
	/** Envoie Messages en multidiffusion et rend les réponses arrivées avant TimeoutMs ; s'arrête dès qu'une box répond. */
	virtual std::vector<FBSNetUpnpAnswer> Discover(const std::vector<std::string>& Messages, int32 TimeoutMs) = 0;
	/** Une requête HTTP ; réponse brute, vide si la box ne répond pas. */
	virtual std::string Exchange(const std::string& Host, int32 Port, const std::string& Request) = 0;
};

/** Résultat d'une recherche. */
struct BESTSLAYER_API FBSNetUpnpResult
{
	EBSNetNat Nat = EBSNetNat::NoUpnp;
	/** Adresse publique ; remplie seulement quand le port est ouvert. */
	FString PublicAddress;
	FBSNetGateway Gateway;
	bool IsMapped() const { return Nat == EBSNetNat::Open; }
};

/**
 * Protocole UPnP IGD (box internet), SANS moteur : recherche SSDP, description XML, appels SOAP. Tout ce qui vient du
 * réseau est borné et vérifié : une box ne peut envoyer le jeu parler qu'à elle-même.
 *
 *   FBSNetUpnpResult R = BSNetUpnp::Open(Wire, 24680, Config);   // bloquant : dans un fil
 *   if (R.IsMapped()) { … BSNetUpnp::Close(Wire, R.Gateway, 24680); }
 */
namespace BSNetUpnp
{
	/** Taille maximale d'une réponse HTTP lue (octets). */
	constexpr int32 AnswerMax = 256 * 1024;

	/** Cherche la box, classe son adresse externe et ouvre Port (UDP) vers ce PC pour Config.UpnpLeaseS secondes. Port déjà
	 *  pris sur la box par un autre PC : les autres ports qu'un code sait dire (Gateway.OuterPort dit lequel). */
	BESTSLAYER_API FBSNetUpnpResult Open(IBSNetUpnpWire& Wire, int32 Port, const FBSNetConfig& Config);
	/** Ouvre de nouveau la même redirection avant la fin de sa durée. */
	BESTSLAYER_API bool Renew(IBSNetUpnpWire& Wire, const FBSNetGateway& Gateway, int32 Port, const FBSNetConfig& Config);
	/** Supprime la redirection. */
	BESTSLAYER_API bool Close(IBSNetUpnpWire& Wire, const FBSNetGateway& Gateway, int32 Port);

	/** Messages de recherche SSDP, un par genre de box. */
	BESTSLAYER_API std::vector<std::string> SearchMessages(int32 WaitS);
	/** Adresse de la description, si la réponse vient d'une box et la désigne elle-même ; vide sinon. */
	BESTSLAYER_API std::string LocationOf(const FBSNetUpnpAnswer& Answer);
	/** « http://hôte:port/chemin » ; faux pour toute autre forme. */
	BESTSLAYER_API bool ParseUrl(const std::string& Url, std::string& OutHost, int32& OutPort, std::string& OutPath);
	/** Service d'ouverture de ports d'une description XML ; faux s'il manque ou se trouve sur une autre machine. */
	BESTSLAYER_API bool FindService(const std::string& Xml, const std::string& Location, FBSNetGateway& Out);
	/** Code et corps d'une réponse HTTP (Transfer-Encoding: chunked compris) ; faux si elle est illisible. */
	BESTSLAYER_API bool ParseHttp(const std::string& Raw, int32& OutCode, std::string& OutBody);
	/** Vrai quand la réponse est entière (longueur annoncée ou dernier morceau). */
	BESTSLAYER_API bool IsHttpComplete(const std::string& Raw);
	/** Texte d'une balise, espace de noms ignoré ; vide si elle manque. */
	BESTSLAYER_API std::string TagText(const std::string& Xml, const std::string& Tag);
	/** Texte du jeu (fr.po) d'un résultat : « net.nat.open » ; vide pour None. */
	BESTSLAYER_API FString TextKey(EBSNetNat Nat);
}
