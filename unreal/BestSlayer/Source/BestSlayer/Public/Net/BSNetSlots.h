#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetTransport.h"

/**
 * Emplacements des joueurs chez l'hôte (portage de slot_registry.gd et host_secret_identity.gd). Un invité n'écrit jamais
 * son emplacement : il se déduit de sa liaison. Chaque invité reçoit un secret de 128 bits, seule preuve admise pour
 * reprendre sa place après une coupure ; un secret n'est ni journalisé, ni montré, ni envoyé à un autre joueur.
 */
class BESTSLAYER_API FBSNetSlots
{
public:
	static constexpr int32 HostSlot = 1;
	static constexpr int32 SecretBytes = 16;

	FBSNetSlots(IBSNetRandom& InRandom, int32 InMaxPlayers, int32 InGraceTicks);

	/** Oublie tout ; l'hôte tient l'emplacement 1. */
	void Reset();
	/** Plus petit emplacement libre pour ce pair ; −1 si complet ou pair déjà connu. Un absent garde le sien. */
	int32 Accept(int32 Peer);
	/** Emplacement d'un pair, −1 inconnu. */
	int32 SlotOf(int32 Peer) const;
	/** Pair d'un emplacement, 0 si absent, hôte ou inconnu. */
	int32 PeerOf(int32 Slot) const;
	TArray<uint8> SecretOf(int32 Slot) const;
	/** Comparaison en temps constant. */
	bool HoldsSecret(int32 Slot, const TArray<uint8>& Secret) const;
	/** Liaison perdue : l'emplacement attend son joueur. Renvoie l'emplacement, −1 si inconnu. */
	int32 PeerLost(int32 Peer, int64 Tick);
	bool TryRejoin(int32 Peer, int32 Slot, const TArray<uint8>& Secret, int64 Tick);
	/** Libère et renvoie les emplacements dont le délai de grâce est dépassé. */
	TArray<int32> Expire(int64 Tick);
	void Release(int32 Slot);
	bool IsAbsent(int32 Slot) const;
	bool Has(int32 Slot) const { return Find(Slot) != nullptr; }
	/** Tous les emplacements tenus, hôte compris, triés. */
	TArray<int32> All() const;
	/** Invités présents, triés. */
	TArray<int32> Guests() const;

private:
	struct FEntry
	{
		int32 Slot = 0;
		int32 Peer = 0;
		int64 AbsentSince = -1;
		TArray<uint8> Secret;
	};
	const FEntry* Find(int32 Slot) const;
	FEntry* Find(int32 Slot);

	IBSNetRandom& Random;
	int32 MaxPlayers;
	int32 GraceTicks;
	/** Triés par emplacement. */
	TArray<FEntry> Entries;
};

/**
 * Billet de retour d'un invité (portage de rejoin_ticket.gd) : écrit sur le disque pendant la partie, il rend sa place à
 * un joueur dont le jeu s'est fermé. Une ligne de texte, sans donnée personnelle.
 */
struct BESTSLAYER_API FBSNetTicket
{
	/** « adresse:port » de l'hôte, en minuscules. */
	FString Target;
	int32 Slot = 0;
	TArray<uint8> Secret;
	/** Dernière preuve de vie (secondes Unix) et version des données. */
	int64 AliveUnix = 0;
	int32 DataVersion = 0;

	FString ToText() const;
	/** Faux si le texte n'est pas un billet. */
	bool FromText(const FString& Text);
	/** Vrai si le billet vaut encore pour cet hôte, à cette heure, avec ces données. */
	bool Usable(const FString& ForTarget, int64 NowUnix, double WindowS, int32 ForDataVersion) const;
	/** Durée de validité : grâce, plus le temps que l'hôte met à voir la coupure, plus une période d'écriture. */
	static double WindowS(const struct FBSNetConfig& Config);
};
