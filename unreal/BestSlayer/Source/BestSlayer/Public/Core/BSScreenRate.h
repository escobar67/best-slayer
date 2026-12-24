#pragma once

#include "CoreMinimal.h"

/** Fréquence de l'écran, lue dans Windows : Unreal ne donne que celle qu'il demande en plein écran exclusif. */
namespace BSScreenRate
{
	/** Images par seconde de l'écran qui montre la fenêtre du jeu. Known est rendu si la fenêtre n'a pas la main ou si Windows ne répond pas. */
	int32 Read(int32 Known);
}
