#pragma once

#include "CoreMinimal.h"

/**
 * « Appuyer » au lieu de « Maintenir » (option de confort), SANS moteur. Un appui bref reste un coup : seul un appui tenu
 * au moins LatchS secondes s'accroche. La charge continue alors sans la main, et l'appui suivant la fait partir.
 */
struct FBSHoldLatch
{
	float LatchS = 0.3f;

	/** Vrai : l'appui donne un coup. Faux : il vient de relâcher ce qui était accroché, et ne fait rien d'autre. */
	bool Press(double Now)
	{
		bDown = true;
		if (bLatched)
		{
			bLatched = false;
			bSwallowed = true;
			return false;
		}
		bSwallowed = false;
		Since = Now;
		return true;
	}
	/** Bouton encore enfoncé : l'attaque doit-elle être vue comme tenue ? */
	bool WhileDown() const { return !bSwallowed; }
	/** Bouton rendu ; vrai : l'attaque reste tenue. */
	bool Release(double Now, bool bToggle)
	{
		bLatched = bToggle && bDown && !bSwallowed && Now - Since >= static_cast<double>(LatchS);
		bDown = bSwallowed = false;
		return bLatched;
	}
	/** Menu, mise à terre, option changée : plus rien n'est tenu. */
	void Drop() { bLatched = bDown = bSwallowed = false; }
	bool IsLatched() const { return bLatched; }
	/** À chaque image, avec l'état du héros ; vrai quand il vient de tomber ou de revenir : tout est décroché, l'attaque est à relâcher. */
	bool Follow(bool bUp)
	{
		if (bUp == bWasUp) { return false; }
		bWasUp = bUp;
		Drop();
		return true;
	}

private:
	bool bWasUp = true;
	double Since = 0.0;
	bool bDown = false;
	bool bLatched = false;
	bool bSwallowed = false;
};

/** Touche d'un panneau (fiche du héros) : tenue, ou un appui pour ouvrir et un pour fermer. */
struct FBSKeyToggle
{
	bool Read(bool bDown, bool bToggle)
	{
		if (bToggle && bDown && !bWas) { bOpen = !bOpen; }
		bWas = bDown;
		if (!bToggle) { bOpen = false; }
		return bToggle ? bOpen : bDown;
	}
	void Close() { bOpen = false; }

private:
	bool bWas = false;
	bool bOpen = false;
};
