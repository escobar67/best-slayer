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

/**
 * Premières cartes d'un joueur neuf (U12) : elles s'ouvrent seules, au calme entre deux vagues, puis la réserve lui est expliquée
 * une fois. Un joueur qui trouve la touche avant avance tout aussi bien. Éteint tant que Openings vaut 0.
 */
struct FBSRunFirstOffers
{
	enum class EBeat : uint8 { None, Open, Explain };
	/** Choix ouverts à sa place, et calme attendu avant de couvrir l'image (s). */
	int32 Openings = 0;
	float CalmS = 1.2f;

	bool IsOver() const { return Openings <= 0 || bDone; }
	/** Waiting : offres en réserve ; bShown : l'écran de cartes est ouvert ; bCalm : entre deux vagues, héros debout. */
	EBeat Tick(float Dt, int32 Waiting, bool bShown, bool bCalm)
	{
		if (IsOver()) { return EBeat::None; }
		if (bShown && !bWasShown) { Seen += Before > Waiting ? Before - Waiting : 1; }
		bWasShown = bShown;
		Before = Waiting;
		Quiet = bCalm && !bShown ? Quiet + Dt : 0.f;
		if (Quiet < CalmS) { return EBeat::None; }
		if (Seen >= Openings)
		{
			bDone = true;
			return EBeat::Explain;
		}
		if (Waiting <= 0) { return EBeat::None; }
		Quiet = 0.f;
		return EBeat::Open;
	}

private:
	int32 Seen = 0;
	int32 Before = 0;
	float Quiet = 0.f;
	bool bWasShown = false;
	bool bDone = false;
};
