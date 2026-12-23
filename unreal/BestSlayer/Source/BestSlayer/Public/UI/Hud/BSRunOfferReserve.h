#pragma once

#include "CoreMinimal.h"

/**
 * Qui a le droit d'ouvrir une offre de cartes (levelup_ui.gd, décision D-06), SANS moteur. Deux raisons de la garder,
 * indépendantes : le réglage « Niveaux en réserve » du joueur, et la chute d'un boss que rien ne doit couper.
 */
struct FBSRunOfferReserve
{
	/** Réglage du joueur, posé par le HUD de la partie : il sait montrer le repère et lire la touche. */
	bool bPlayer = false;

	/** Une offre qui arrive attend-elle ? bBossFall : la partie retient les niveaux ; bReward : récompense, pas un niveau. */
	bool Holds(bool bBossFall, bool bReward) const { return bPlayer || (bBossFall && !bReward); }
	/** La partie rend la main (fin de la chute du boss) : seules les offres qu'elle retenait s'ouvrent. */
	bool OpensAfterFall() const { return !bPlayer; }
	/** Le joueur appuie sur la touche, ou son héros tombe. */
	bool OpensOnDemand(bool bBossFall) const { return !bBossFall; }
};
