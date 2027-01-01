#pragma once

#include "CoreMinimal.h"

/**
 * Séparation entre ennemis (GDD IA ennemie R6, `separation.gd`), en logique pure et en cm : la part de la vitesse voulue
 * qui va vers un voisin proche est annulée (on fait la queue au lieu de pousser dans le tas), et une poussée
 * proportionnelle au chevauchement écarte ceux qui sont déjà trop près.
 */
struct BESTSLAYER_API FBSSeparation
{
	/** Directions au sol qui s'éloignent de chaque voisin à moins de MinDist × Lookahead. */
	TArray<FVector> Aways;
	/** Somme des chevauchements sous MinDist (cm). */
	FVector Push = FVector(0, 0, 0);

	/**
	 * Relève les voisins autour de Pos (lui exclu) ; assez précis pour resservir pendant les pas suivants.
	 * Ranks : rang de chaque voisin dans la vague entière quand Neighbours n'en contient qu'une partie (FBSCrowdGrid).
	 */
	void Sense(const FVector& Pos, const TArray<FVector>& Neighbours, double MinDist, double Lookahead, const TArray<int32>* Ranks = nullptr);
	/** Vrai si les deux centres sont confondus au sol : seul cas où le rang du voisin compte. */
	static bool IsSameSpot(const FVector& A, const FVector& B);
	/** Vitesse voulue corrigée (cm/s) ; Gain en 1/s. */
	FVector Apply(const FVector& Desired, double Gain) const;
};
