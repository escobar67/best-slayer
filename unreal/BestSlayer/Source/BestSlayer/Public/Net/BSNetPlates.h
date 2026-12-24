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
	 * Taken : ce qui est déjà dessiné et ne bouge pas (pointes de danger).
	 */
	BESTSLAYER_API void Stack(TArray<FBSNetPlateBox>& Boxes, float KeepPx, const TArray<FBSNetPlateBox>& Taken = TArray<FBSNetPlateBox>());
	/**
	 * Alliés hors de l'image : directions du bord (longueur 1) écartées d'au moins GapDeg, les premières gardent la leur.
	 * Deux joueurs tombés l'un près de l'autre restent deux flèches. Fixed : les premières, déjà dessinées, ne bougent jamais.
	 */
	BESTSLAYER_API void Fan(TArray<FVector2D>& Ways, float GapDeg, int32 Fixed = 1);

	/** Cadre des flèches d'alliés, en part de l'image depuis son centre, et recul de leur nom vers l'intérieur (px). */
	struct BESTSLAYER_API FEdgeFrame
	{
		FVector2D Screen = FVector2D(1920.0, 1080.0);
		double Wide = 0.0;
		double High = 0.0;
		double Inset = 0.0;
	};
	/** Place d'une flèche sur ce cadre (px). */
	BESTSLAYER_API FVector2D EdgeSpot(const FVector2D& Way, const FEdgeFrame& Frame);
	/**
	 * Noms des flèches, une boîte par direction (W, H et Lift d'avant en entrée) : vers l'intérieur de sa flèche, et deux noms qui
	 * se toucheraient s'empilent vers le centre de l'image. Avoid : pointes de danger (px, centre), de rayon AvoidPx, jamais couvertes. En sortie : X, Y et Lift ; la place finale se lit avec LabelTop.
	 */
	BESTSLAYER_API void EdgeLabels(TArray<FBSNetPlateBox>& Labels, const TArray<FVector2D>& Ways, const FEdgeFrame& Frame, float KeepPx,
		const TArray<FVector2D>& Avoid = TArray<FVector2D>(), float AvoidPx = 0.f);
	/** Haut du nom à l'écran (px), Lift compris. */
	BESTSLAYER_API double LabelTop(const FBSNetPlateBox& Label, const FVector2D& Way);
}
