#pragma once

#include "CoreMinimal.h"

class AActor;
class APawn;
class UWorld;

/**
 * Qui les monstres et les boss ont le droit de viser. Sans source inscrite : les pions des joueurs, comme toujours.
 * Une partie PvP inscrit la sienne pour y ajouter ses bots (sans manette, donc sans contrôleur de joueur) et pour
 * qu'un monstre ne voie que les héros présents dans sa moitié (GDD multijoueur-pvp D2).
 *
 * Exemple : BSHeroRoster::Set(*World, [](const AActor& Seeker, TArray<APawn*>& Out) { … });
 */
namespace BSHeroRoster
{
	/** Remplit Out avec les héros que Seeker peut viser, morts compris : le tri des vivants est fait ici. */
	using FSource = TFunction<void(const AActor& Seeker, TArray<APawn*>& Out)>;

	/** Inscrit la source d'un monde ; elle remplace la précédente. */
	BESTSLAYER_API void Set(const UWorld& World, FSource Source);

	/** Retire la source : retour aux pions des joueurs. À appeler à la fin de la partie. */
	BESTSLAYER_API void Clear(const UWorld& World);

	/** Visite chaque héros visable et vivant pour Seeker. */
	BESTSLAYER_API void ForEach(const AActor& Seeker, TFunctionRef<void(APawn&)> Visit);
}
