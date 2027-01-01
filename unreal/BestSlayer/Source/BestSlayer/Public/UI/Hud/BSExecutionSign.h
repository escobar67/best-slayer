#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuCanvas.h"

/**
 * Signe posé sur un boss à genoux : une lame d'ivoire, cernée de noir, qui pointe sur lui entre deux mâchoires, et la touche d'attaque dessous quand le
 * héros est assez près. SANS moteur : dessiné sur IBSMenuCanvas, donc testé et regardé au cloud.
 */
struct BESTSLAYER_API FBSExecutionSign
{
	/** Centre du signe, en base 1080. */
	float X = 0.f;
	float Y = 0.f;
	/** Taille choisie pour le HUD, et opacité. */
	float Zoom = 1.f;
	float Alpha = 1.f;
	/** Depuis qu'elle est offerte (s). */
	float AgeS = 0.f;
	/** Le héros est assez près : le signe s'allume et montre la touche. */
	bool bInReach = false;
	/** Mouvements réduits ou lumière réduite : rien ne bat. */
	bool bCalm = false;
	/** Nom de la touche d'attaque ; vide : aucune. */
	FString Key;

	/** Écart des mâchoires (px) : elles se referment, deux fois par seconde. */
	float Gap() const;
	/** Le signe et sa touche montent au-dessus de la tête du héros (base 1080) quand la caméra les superpose. */
	void ClearOf(float HeadX, float HeadY);
	void Paint(IBSMenuCanvas& C) const;
};
