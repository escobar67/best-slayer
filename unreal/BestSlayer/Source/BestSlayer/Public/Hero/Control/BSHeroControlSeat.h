#pragma once

#include "CoreMinimal.h"

class ACharacter;

/**
 * Pose sur un héros tout ce que ce dossier apporte : mises en scène, regard, plans de caméra et commandes. Un appel par
 * héros (joueur, allié ou bot), dans le BeginPlay du pion ou à son apparition ; sans effet s'ils y sont déjà.
 *
 * Exemple (mode de jeu, après l'apparition du héros) :
 *   BSHeroControl::Seat(*Hero);
 *   Hero->FindComponentByClass<UBSHeroEntranceComponent>()->BeginEntrance();
 */
namespace BSHeroControl
{
	BESTSLAYER_API void Seat(ACharacter& Hero);
}
