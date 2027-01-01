#pragma once

#include "CoreMinimal.h"

class FBSNetReader;
class FBSNetWriter;

/** Identité d'un jeu : deux postes ne jouent ensemble que si tout est égal. */
struct BESTSLAYER_API FBSNetBuild
{
	/** Version de ce protocole (109 : place du pas imposé dans les trames, chaleur dans l'accusé ; 110 : cause de la mort, boss et règles de partie dans le bilan ; 111 : forge de l'invité avec mutations, dettes, braises et relances ; 112 : Arpenteur, Bourdon et Glaneur, leurs coups et leurs jauges ; 113 : objets de duel, pris et en action ; 114 : annonces à morceaux, lues par chacun dans sa langue ; 116 : boss déjà vus au salon, arrivée courte, épreuves du Banc et leurs poinçons, bilan d'équipe, boss restant et cause des K.O., départ sans mort des survivants ; 117 : pièges laissés dans l'arène par les boss ; 119 : exécution d'un boss étourdi, 118 étant pris par le butin au sol de la PR 586). Les versions 1 à 6 sont celles du jeu Godot : les deux jeux ne se parlent pas. */
	static constexpr int32 ProtocolVersion = 119;

	int32 Protocol = ProtocolVersion;
	/** Version et empreinte des JSON de assets/data, version de l'arène, version du jeu. */
	int32 DataVersion = 0;
	FString ContentHash;
	int32 GenVersion = 0;
	FString VersionId;
};

/** Premier message d'un invité (portage de handshake.gd). */
struct BESTSLAYER_API FBSNetHello
{
	FBSNetBuild Build;
	FString HeroId;
	/** Nom choisi par l'invité ; vide : « J2 ». L'hôte le nettoie toujours lui-même (BSNetName::Clean). */
	FString Name;
	/** Retour à sa place, prouvé par le secret reçu à l'entrée. Cold : jeu relancé, l'arène est à recharger. */
	bool bRejoin = false;
	int32 RejoinSlot = 0;
	TArray<uint8> Secret;
	bool bCold = false;
	/** Faux : message illisible (seul le numéro de protocole a pu être lu). */
	bool bReadable = false;

	void Write(FBSNetWriter& W) const;
	/** Le protocole est lu d'abord : une version étrangère est refusée avec son numéro, même si le reste a changé. */
	void Read(FBSNetReader& R);
};

/** Réponse de l'hôte. Code vide : accepté. Texte montré au joueur : clé « net.refuse.<Code> ». */
struct BESTSLAYER_API FBSNetVerdict
{
	FString Code;
	/** Les deux valeurs qui diffèrent, pour un message utile. */
	FString Guest;
	FString Host;
	bool IsOk() const { return Code.IsEmpty(); }
};

namespace BSNetHandshake
{
	/** Codes de refus, dans l'ordre où ils sont vérifiés. */
	inline const TCHAR* Malformed() { return TEXT("malformed"); }
	inline const TCHAR* Protocol() { return TEXT("protocol"); }
	inline const TCHAR* DataVersion() { return TEXT("data_version"); }
	inline const TCHAR* ContentHash() { return TEXT("content_hash"); }
	inline const TCHAR* GenVersion() { return TEXT("gen_version"); }
	inline const TCHAR* GameVersion() { return TEXT("game_version"); }
	inline const TCHAR* Full() { return TEXT("full"); }
	inline const TCHAR* InProgress() { return TEXT("in_progress"); }
	inline const TCHAR* BadRejoin() { return TEXT("bad_rejoin"); }
	inline const TCHAR* RejoinBusy() { return TEXT("rejoin_busy"); }

	BESTSLAYER_API FBSNetVerdict Refuse(const TCHAR* Code, const FString& Guest = FString(), const FString& Host = FString());
	/** Versions : le premier écart décide. */
	BESTSLAYER_API FBSNetVerdict Check(const FBSNetHello& Hello, const FBSNetBuild& Host);
}

/** Adresse saisie par un invité et adresses à donner aux amis (portage de direct_lobby.gd). */
namespace BSNetAddress
{
	enum class EKind : uint8 { None, Loopback, LinkLocal, Private, Tunnel, Public };

	struct FTarget
	{
		FString Address;
		int32 Port = 0;
		/** « empty », « bad_address », « bad_port » ; vide si l'adresse est utilisable. */
		FString Error;
		bool IsOk() const { return Error.IsEmpty(); }
		/** « adresse:port » en minuscules (IPv6 entre crochets). */
		FString Key() const;
	};

	/** « 192.168.1.20 », « ami.example:24680 », « [::1]:24680 » ou IPv6 nue. */
	BESTSLAYER_API FTarget Parse(const FString& Text, int32 DefaultPort);
	/** Genre d'une adresse IPv4 ; Tunnel : 100.64.0.0/10, celle de Tailscale. */
	BESTSLAYER_API EKind KindOf(const FString& Address);
	/** Adresses utiles à un ami, sans doublon : réseau local et publiques, puis tunnels. */
	BESTSLAYER_API TArray<FString> Shareable(const TArray<FString>& Addresses);
}
