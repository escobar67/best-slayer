#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetGuestSession.h"

/**
 * Cartes que l'invité a sous les yeux, et ce que l'hôte en sait. La pause entre deux vagues attend celui qui choisit :
 * tout « ouvert » annoncé doit être suivi d'un « fermé », même quand la dernière carte vient d'être prise.
 */
struct FBSNetShownOffer
{
	/** Offre affichée ; 0 : aucune, ou carte déjà choisie. */
	int32 GetId() const { return Id; }

	/** Les cartes de cette offre sont montrées. Vrai : l'annoncer à l'hôte. */
	bool Show(int32 OfferId)
	{
		const bool bNew = Id != OfferId;
		Id = OfferId;
		bTold |= bNew;
		return bNew;
	}

	/** Carte choisie, ou offre suivante attendue : l'écran reste ouvert, sans offre à lui. */
	void Clear() { Id = 0; }

	/** L'écran se ferme. Vrai : l'annoncer à l'hôte. */
	bool Close()
	{
		const bool bTell = bTold;
		Id = 0;
		bTold = false;
		return bTell;
	}

private:
	int32 Id = 0;
	bool bTold = false;
};

namespace BSNetGuestScreens
{
	/** La forge reste ouverte à l'invité : en partie, et liaison présente (elle se ferme pendant une coupure). */
	inline bool ForgeReachable(const FBSNetGuestSession& Session)
	{
		return Session.GetState() == EBSNetState::Running && !Session.IsReconnecting();
	}

	/**
	 * Range une offre reçue comme l'écran les montre (FBSOfferQueue) : les récompenses de boss devant les niveaux, derrière
	 * celle dont le choix est parti (Asked) et celle à l'écran (Pinned).
	 */
	inline void PutOffer(TArray<FBSNetOffer>& Offers, const FBSNetOffer& Fresh, int32 Asked, int32 Pinned)
	{
		int32 At = Offers.Num();
		if (Pinned != 0 && Fresh.Id == Pinned)
		{
			// Retour de coupure : l'hôte renvoie tout, boss d'abord ; celle que le joueur lisait garde sa place
			At = Offers.Num() > 0 && Offers[0].Id == Asked ? 1 : 0;
		}
		else if (Fresh.bBoss)
		{
			At = 0;
			while (At < Offers.Num() && (Offers[At].bBoss || Offers[At].Id == Asked || Offers[At].Id == Pinned)) { ++At; }
		}
		Offers.Insert(Fresh, At);
	}

	/** Première offre dont le choix n'est pas déjà parti ; 0 : aucune. */
	inline int32 NextOffer(const TArray<FBSNetOffer>& Offers, int32 Asked)
	{
		for (const FBSNetOffer& O : Offers) { if (O.Id != Asked) { return O.Id; } }
		return 0;
	}
}
