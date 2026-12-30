#pragma once

#include "CoreMinimal.h"

/**
 * Grille partagée des ennemis, en logique pure et en cm : trouver ses voisins ne demande plus de parcourir toute la vague.
 * Elle ne dit que « qui peut être proche » ; l'appelant lit la vraie position et l'état de chacun. Les voisins sortent dans
 * l'ordre d'arrivée en jeu, avec le rang qu'ils auraient dans la liste complète : FBSSeparation donne donc le même résultat,
 * au bit près, qu'avec tous les ennemis (test BestSlayer.Livrable.Voisins.MemeResultat).
 */
struct BESTSLAYER_API FBSCrowdGrid
{
	FBSCrowdGrid();

	/** Place d'un ennemi de plus ; elle resservira une fois rendue. */
	int32 Add(const FVector& Pos);
	void Move(int32 Id, const FVector& Pos);
	void Remove(int32 Id);
	int32 Num() const { return Live; }

	/** Places dont la case touche le cercle au sol (Self exclu), de la plus ancienne arrivée à la plus récente. */
	void Around(int32 Self, const FVector& Pos, double RadiusCm, TArray<int32>& OutIds) const;

	/** Rang de Id parmi les ennemis arrivés avant lui que Keep(place) garde ; Self n'est jamais compté. */
	template <typename TKeep>
	int32 RankOf(int32 Id, int32 Self, const TKeep& Keep) const
	{
		int32 Rank = 0;
		for (int32 Other = 0; Other < Slots.Num(); ++Other)
		{
			if (Other != Self && Slots[Other].Arrival >= 0 && Slots[Other].Arrival < Slots[Id].Arrival && Keep(Other)) { ++Rank; }
		}
		return Rank;
	}

private:
	struct FSlot
	{
		int32 CellX = 0;
		int32 CellY = 0;
		int32 Next = -1;
		int32 Prev = -1;
		/** Numéro d'arrivée ; -1 : place libre. */
		int32 Arrival = -1;
	};
	static int32 CellOf(double Cm);
	static int32 BucketOf(int32 X, int32 Y);
	void Link(int32 Id);
	void Unlink(int32 Id);

	TArray<FSlot> Slots;
	TArray<int32> Heads;
	TArray<int32> Free;
	int32 Arrivals = 0;
	int32 Live = 0;
};
