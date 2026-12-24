#pragma once

#include "CoreMinimal.h"
#include "PvP/BSPvpForgeRules.h"
#include "UI/BSOfferModels.h"

struct FBSPlayerProgress;
struct FBSProgressionData;

/** Suite d'une demande du joueur. Waiting : elle est partie chez l'hôte, la réponse viendra (TakeOfferAnswer, TakeBuyAnswer). */
enum class EBSPvpAnswer : uint8 { None, Waiting, Done, Denied };

/** Offre de la réserve, telle que la partie la tient. */
struct BESTSLAYER_API FBSPvpDeskOffer
{
	bool bBoss = false;
	int32 Level = 0;
	int32 Rerolls = 0;
	TArray<FBSOfferCard> Cards;
	/** Même ordre que Cards. */
	TArray<FBSItemDef> Items;
};

/**
 * Comptoir du joueur de ce poste au Débordement : ses cartes, sa bourse et sa forge. Le HUD ne connaît que lui : chez
 * l'hôte ou contre des bots il sert tout de suite (FBSPvpOwnDesk), chez un invité il demande à l'hôte (FBSNetPvpDesk).
 */
class IBSPvpDesk
{
public:
	virtual ~IBSPvpDesk() = default;

	/** Niveau, bourse, objets et stats ; nul tant que la progression ne tourne pas. */
	virtual const FBSPlayerProgress* Player() const = 0;
	virtual const FBSProgressionData* Data() const = 0;
	/** XP du palier en cours, jamais nulle. */
	virtual int32 XpNeeded() const = 0;

	/** Offres à choisir ; un choix parti chez l'hôte n'y compte plus. */
	virtual int32 OfferCount() const = 0;
	/** Première offre à montrer ; 0 : aucune. */
	virtual int32 NextOffer() = 0;
	virtual bool HasOffer(int32 OfferId) const = 0;
	virtual bool ReadOffer(int32 OfferId, FBSPvpDeskOffer& Out) = 0;
	virtual EBSPvpAnswer Choose(int32 OfferId, int32 Index) = 0;
	virtual EBSPvpAnswer Reroll(int32 OfferId) = 0;
	/** Réponse à la demande en attente ; None : pas encore là. */
	virtual EBSPvpAnswer TakeOfferAnswer() { return EBSPvpAnswer::None; }

	virtual const FBSPvpForgeConfig& ForgeConfig() const = 0;
	/** Le joueur peut payer quelque chose, chez lui. */
	virtual bool IsForgeWorthOpening() const = 0;
	virtual FBSForgeAccess ForgeAccess() const = 0;
	/** Clé de la phrase qui dit pourquoi elle est fermée ; vide s'il n'y a rien à dire. */
	virtual FString WhyForgeShut() const = 0;
	/** Change à chaque fois que la fiche est à refaire. */
	virtual int32 ForgeStamp() const = 0;
	virtual bool ForgeSheet(FBSForgeSheet& Out) = 0;
	virtual EBSPvpAnswer Buy(const FString& Request) = 0;
	virtual EBSPvpAnswer TakeBuyAnswer() { return EBSPvpAnswer::None; }
};
