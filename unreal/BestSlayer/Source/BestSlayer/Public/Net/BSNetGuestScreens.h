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
}
