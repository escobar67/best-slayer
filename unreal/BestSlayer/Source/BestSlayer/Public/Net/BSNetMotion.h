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

	/** Facteur d'un allié en un entier (numéro du facteur et millièmes) : ses gestes rejoués vont à sa vraie vitesse. */
	BESTSLAYER_API int32 Pack(int32 Index, float Value);
	/** Relit Pack ; faux si le numéro ou la valeur sortent des bornes. */
	BESTSLAYER_API bool Unpack(int32 Packed, int32 Count, int32& OutIndex, float& OutValue);
}

/**
 * Place d'un héros joué à 60 ticks par seconde et montré entre deux ticks. Le jeu (chaîne du Contremaître, langue de la
 * Mère-Crachat, corps d'un boss) pousse le corps MONTRÉ : cet écart est rendu à la place exacte, il ne se perd pas.
 */
struct BESTSLAYER_API FBSNetShownBody
{
	/** Au-delà, ce n'est plus une poussée : le jeu a posé le héros ailleurs (cm). */
	static constexpr double TeleportCm = 600.0;
	static constexpr double SlackCm = 0.01;

	/** Place exacte après le dernier tick, et après le précédent. */
	FVector Exact = FVector::ZeroVector;
	FVector Before = FVector::ZeroVector;
	/** Le corps est montré ailleurs qu'à sa place exacte. */
	bool bShown = false;

	void Reset(const FVector& At) { Exact = Before = At; bShown = false; }
	/** Place à montrer, à Alpha (0 à 1) entre les deux derniers ticks. */
	FVector Between(double Alpha) const;
	/** Le corps vient d'être posé en At pour l'image. */
	void Show(const FVector& At) { Shown = At; bShown = true; }
	/** Ce que le jeu a poussé depuis l'image montrée ; nul si rien n'a bougé. */
	FVector Push(const FVector& Now) const;
	/** Poussée réellement jouée depuis la place exacte (le décor a pu la raccourcir) : le tick précédent suit. */
	void Take(const FVector& Moved) { Exact += Moved; Before += Moved; }
	/** Place vraie du corps, qu'il soit montré ailleurs ou non. */
	FVector Place(const FVector& Now) const { return bShown ? Exact + Push(Now) : Now; }

private:
	FVector Shown = FVector::ZeroVector;
};
