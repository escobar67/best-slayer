#pragma once

#include "CoreMinimal.h"

struct FBSPvpEvent;
struct FBSTransformationDef;

/** Celui qui suit une partie de Débordement pour la raconter ailleurs (partie en ligne) : prévenu juste après chaque effet joué ici. */
class IBSPvpWitness
{
public:
	virtual ~IBSPvpWitness() = default;
	/** Évènement de la partie, dans l'ordre. */
	virtual void PvpPlayed(const FBSPvpEvent& E) = 0;
	/** Achat fait à la forge ; bGreat : mutation ou enchantement. */
	virtual void PvpForged(int32 Slot, bool bGreat) = 0;
	virtual void PvpFormed(int32 Slot, const FBSTransformationDef& Form) = 0;
	/** Ce combattant vient d'être ramené chez lui ou de revenir en jeu : son regard aussi. GuardS : protection de la nouvelle vie. */
	virtual void PvpPlaced(int32 Slot, float GuardS) = 0;
};
