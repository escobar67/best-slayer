#pragma once

#include "CoreMinimal.h"

struct FBSWaveTables;
class FBSMutatorSet;

/**
 * Ce que les mutateurs changent au déroulé d'une partie : vagues, Élites, boss, vies. Les crochets de même nom de plusieurs
 * mutateurs se cumulent. Sans crochet, rien ne bouge et le hasard de la partie reste le même.
 */
struct BESTSLAYER_API FBSMatchTwist
{
	double Break = 1.0;
	double Budget = 1.0;
	double Alive = 1.0;
	double FoeHealth = 1.0;
	double BossHealth = 1.0;
	double EliteAdd = 0.0;
	/** 0 : vague de départ des données. */
	int32 EliteFrom = 0;
	/** 0 : nombre de portes des données. */
	int32 Gates = 0;
	int32 GroupAdd = 0;
	double Xp = 1.0;
	bool bNoLives = false;

	static FBSMatchTwist From(const FBSMutatorSet& Set);
	void Apply(FBSWaveTables& Tables) const;
	/** Expérience d'une élimination une fois Xp appliqué ; Carry garde les restes, rien ne se perd à l'arrondi. */
	int32 KillXp(int32 Base, double& Carry) const;
};
