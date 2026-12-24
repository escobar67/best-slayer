#pragma once

#include "CoreMinimal.h"

/** Place d'un nom d'allié à l'écran (px) : bas centré en (X, Y), largeur et hauteur du texte et de sa marge. */
struct BESTSLAYER_API FBSNetPlateBox
{
	float X = 0.f;
	float Y = 0.f;
	float W = 0.f;
	float H = 0.f;
	/** En entrée, remontée de l'image d'avant ; en sortie, remontée voulue pour ne toucher aucun autre nom. */
	float Lift = 0.f;
};

namespace BSNetPlates
{
	/**
	 * Empile les noms qui se touchent : le plus bas garde sa place, les autres montent juste au-dessus. Un nom déjà monté le
	 * reste tant que l'autre ne passe pas KeepPx plus haut que lui : deux alliés à la même hauteur n'échangent pas leur place.
	 */
	BESTSLAYER_API void Stack(TArray<FBSNetPlateBox>& Boxes, float KeepPx);
}
