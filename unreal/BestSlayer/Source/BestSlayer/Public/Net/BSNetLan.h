#pragma once

#include "CoreMinimal.h"

/**
 * Parties ouvertes sur le réseau local. Le chercheur crie une question, chaque hôte répond à lui seul. Ces datagrammes sont à
 * part du protocole de partie et ne changent pas de forme avec lui : deux versions du jeu se voient encore, et le disent.
 * Logique pure : la prise et l'heure viennent de l'extérieur.
 */

/** Ce qu'un hôte dit de son salon. Ni adresse publique, ni code : seulement la marque de ses codes. */
struct BESTSLAYER_API FBSNetLanCard
{
	enum class EState : uint8 { Open = 0, Full = 1, Playing = 2 };
	int32 Protocol = 0;
	/** Début de l'empreinte des données : même protocole mais autres fichiers, l'entrée serait refusée. */
	FString Content;
	FString Name;
	FString Mode;
	int32 Players = 0;
	int32 MaxPlayers = 0;
	EState State = EState::Open;
	/** Tirée à l'ouverture du salon : le même hôte vu par deux cartes réseau ne compte qu'une fois. */
	uint32 Serial = 0;
	/** BSNetCode::Mark de chaque code donné par l'hôte. */
	TArray<uint32> Marks;
};

/** Salon trouvé. */
struct BESTSLAYER_API FBSNetLanFound
{
	FString Address;
	FBSNetLanCard Card;
	/** Ce jeu et celui de l'hôte peuvent jouer ensemble. */
	bool bSameGame = false;
	int64 SeenMs = 0;
};

namespace BSNetLan
{
	/** Question bourrée : aucune réponse n'est plus longue qu'elle. */
	constexpr int32 AskBytes = 256;
	constexpr int32 MarksMax = 4;
	/** Une question part toutes les… ; un salon muet depuis… disparaît. */
	constexpr int64 AskEveryMs = 1500;
	constexpr int64 ForgetMs = 5000;
	/** Réponses par seconde au plus, pour tout le monde. */
	constexpr int32 AnswersPerS = 10;
	/** Et pour tout le réseau : un poste bavard ne fait pas taire l'hôte pour les autres. */
	constexpr int32 AnswersPerSAll = 200;
	constexpr int32 ShownMax = 6;

	BESTSLAYER_API TArray<uint8> Ask(uint32 Nonce);
	BESTSLAYER_API bool ReadAsk(const TArray<uint8>& Bytes, uint32& OutNonce);
	BESTSLAYER_API TArray<uint8> Answer(uint32 Nonce, const FBSNetLanCard& Card);
	BESTSLAYER_API bool ReadAnswer(const TArray<uint8>& Bytes, uint32& OutNonce, FBSNetLanCard& Out);
	/** Datagramme de cette recherche, et pas de la liaison de partie. */
	BESTSLAYER_API bool IsMine(const TArray<uint8>& Bytes);
	/** « adresse:port » auxquels crier : tout le réseau, puis le réseau de chaque carte (Windows n'en sert qu'une sinon). */
	BESTSLAYER_API TArray<FString> Targets(const TArray<FString>& Mine, int32 Port, int32 Ports);
}

/** Hôte : répond aux questions venues du réseau local, jamais à une adresse d'Internet. */
class BESTSLAYER_API FBSNetLanHost
{
public:
	/** Vrai si le datagramme était pour lui ; OutReply vide : pas de réponse. Card n'est fabriquée que pour répondre. */
	bool Take(const FString& From, const TArray<uint8>& Bytes, TFunctionRef<FBSNetLanCard()> Card, int64 NowMs, TArray<uint8>& OutReply);

private:
	int64 WindowMs = -1;
	int32 InWindow = 0;
	/** Réponses déjà données à chaque adresse dans la seconde, sans le port : en changer ne donne pas droit à plus. */
	struct FAsker { FString Host; int32 Count = 0; };
	TArray<FAsker> Askers;
};

/** Chercheur : tient la liste des salons vus. */
class BESTSLAYER_API FBSNetLanSearch
{
public:
	void Start(uint32 InNonce, int32 InProtocol, const FString& InContent);
	/** Vrai quand une question est à envoyer. */
	bool Due(int64 NowMs);
	uint32 GetNonce() const { return Nonce; }
	bool Take(const FString& From, const TArray<uint8>& Bytes, int64 NowMs);
	/** Salons vus il y a peu : rejoignables d'abord, puis par nom, sans changer de place à chaque réponse. */
	TArray<FBSNetLanFound> List(int64 NowMs) const;
	/** Adresse locale du salon qui a donné ce code ; vide s'il n'est pas sur ce réseau. */
	FString AddressOf(const FString& Code, int64 NowMs) const;

private:
	uint32 Nonce = 0;
	int32 Protocol = 0;
	FString Content;
	int64 NextAskMs = 0;
	TArray<FBSNetLanFound> Seen;
};
