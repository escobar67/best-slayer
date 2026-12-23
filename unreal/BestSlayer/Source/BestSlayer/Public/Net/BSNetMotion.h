#pragma once

#include "CoreMinimal.h"

class FBSHeroStats;

/** Multiplicateurs de mouvement que l'hôte envoie à un invité (vitesse, dash, saut, recharges). Sans moteur. */
namespace BSNetMotion
{
	/**
	 * Part de Stat que la copie de l'invité ne connaît pas : ce facteur, posé en couche « mult » sur ce qu'elle calcule
	 * seule, redonne la valeur de l'hôte. bKitReadsItems : le kit pose lui-même les stats des objets reçus (Brèche) ;
	 * ces objets sont alors retirés du facteur, pour ne pas compter deux fois.
	 */
	BESTSLAYER_API float Share(const FBSHeroStats& Stats, const FString& Stat, bool bKitReadsItems);

	/** Ce modificateur vient-il d'un objet dont le kit relit les stats (donc pas d'un Unique fabriqué) ? */
	BESTSLAYER_API bool IsKitItem(const FString& Source);
}
