#pragma once

#include "CoreMinimal.h"
#include "Progression/BSItemCatalog.h"

/**
 * Registre des offres et compteur de relances, portés de `src/gameplay/items/offer_ledger.gd` et `reroll_state.gd`
 * (GDD Écran d'amélioration R6, R10 ; Objets & raretés R4, R5, R11 ; ADR-0006). Tenus par l'autorité : un choix n'est
 * accepté qu'une fois, pour la bonne offre et le bon joueur.
 */
struct BESTSLAYER_API FBSLootOffer
{
	int32 Id = 0;
	int32 Slot = 0;
	/** Récompense (boss, Faille, Autel) : servie avant les montées de niveau. */
	bool bBoss = false;
	/** Niveau atteint qui l'a donnée ; 0 pour une récompense. */
	int32 Level = 0;
	/** Rareté minimale des cartes, gardée pour la relance et les remplacements ; vide : toutes. */
	FString MinRarity;
	/** Carte reprise à « Ton bourreau » : l'offre la nomme et la garde aux relances ; vide : offre ordinaire. */
	FString Payback;
	bool bResolved = false;
	TArray<FBSItemDef> Cards;
};

/** Pourquoi une demande sur une offre est refusée. */
enum class EBSOfferRefusal : uint8
{
	None, NotAuthority, MatchOver, UnknownOffer, WrongSlot, AlreadyResolved, NoHero, BadIndex, Maxed, NoRerolls
};

/** Réponse à une demande sur une offre. */
struct BESTSLAYER_API FBSOfferAnswer
{
	EBSOfferRefusal Refusal = EBSOfferRefusal::None;
	/** Objet pris (choix accepté seulement). */
	FBSItemDef Item;
	bool IsOk() const { return Refusal == EBSOfferRefusal::None; }
};

class BESTSLAYER_API FBSOfferLedger
{
public:
	/** Enregistre une offre tirée ; renvoie son identifiant (> 0). */
	int32 Register(int32 Slot, const TArray<FBSItemDef>& Cards, bool bBoss = false, int32 Level = 0, const FString& MinRarity = FString(), const FString& Payback = FString());
	/** nullptr si l'offre est inconnue. Valable jusqu'au prochain Register. */
	const FBSLootOffer* Find(int32 OfferId) const;
	EBSOfferRefusal Refusal(int32 Slot, int32 OfferId) const;
	/** Valide un choix ; accepté, il ferme l'offre. */
	FBSOfferAnswer Choose(int32 Slot, int32 OfferId, int32 Index);
	/** Nouvelles cartes d'une offre encore ouverte (relance). */
	bool Replace(int32 Slot, int32 OfferId, const TArray<FBSItemDef>& Cards);
	/** Offres ouvertes du joueur : récompenses d'abord, puis niveaux, chacune dans l'ordre de tirage. */
	TArray<int32> Queue(int32 Slot) const;
	int32 OpenCount(int32 Slot, bool bBossOnly = false) const;
	/** Fin de partie : tout est annulé sans choix. */
	void CancelAll();
	/** Le joueur quitte la partie. */
	void CancelSlot(int32 Slot);
	void Reset();

private:
	FBSLootOffer* FindOpen(int32 Slot, int32 OfferId);
	TArray<FBSLootOffer> Offers;
	int32 NextId = 1;
};

/** Relances d'offres : un compteur par joueur pour la partie, plus une réserve gratuite (offres de niveau seulement). */
class BESTSLAYER_API FBSRerollState
{
public:
	void Reset(int32 InPerGame);
	int32 Remaining(int32 Slot, bool bWithBonus = true) const;
	int32 Bonus(int32 Slot) const;
	/** Ajoute des relances gratuites sans dépasser MaxStored ; renvoie la réserve. */
	int32 GrantBonus(int32 Slot, int32 Count, int32 MaxStored);
	bool CanReroll(int32 Slot, bool bLevelOffer = true) const { return Remaining(Slot, bLevelOffer) > 0; }
	/** Consomme une relance (une gratuite d'abord) ; faux et sans effet s'il n'en reste plus. */
	bool Consume(int32 Slot, bool bLevelOffer = true);
	/** Reprise d'une partie : fixe les relances restantes, réserve gratuite vidée. */
	void SetRemaining(int32 Slot, int32 Value);

private:
	struct FEntry { int32 Slot = 0; int32 Used = 0; int32 Bonus = 0; };
	const FEntry* Find(int32 Slot) const;
	FEntry& Entry(int32 Slot);
	TArray<FEntry> Entries;
	int32 PerGame = 3;
};
