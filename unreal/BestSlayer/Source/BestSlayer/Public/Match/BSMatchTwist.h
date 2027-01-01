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
	/** Chaque Élite arrive avec un second, d'un autre type et d'un autre affixe. */
	bool bElitePairs = false;
	/** Un ennemi abattu sur N est remplacé là où il est tombé ; 0 : jamais. */
	int32 RelayEvery = 0;
	/** Élites qui accompagnent un boss, et combien il en rappelle à chaque phase. */
	int32 GuardStart = 0;
	int32 GuardPhase = 0;
	/** Écart entre le boss et chaque garde (m). */
	double GuardSide = 4.0;
	/** Un ennemi abattu sur N laisse un éclat qui saute là où il tombe ; 0 : jamais. */
	int32 LastWordEvery = 0;
	/** Les ennemis connaissent leur deuxième attaque dès la première vague. */
	bool bEarlyLessons = false;
	/** Chance de Faille à chaque pause permise, et nombre par partie ; 0 : ceux des données. */
	double RiftChance = 0.0;
	int32 RiftMax = 0;

	static FBSMatchTwist From(const FBSMutatorSet& Set);
	void Apply(FBSWaveTables& Tables) const;
	/** Expérience d'une élimination une fois Xp appliqué ; Carry garde les restes, rien ne se perd à l'arrondi. */
	int32 KillXp(int32 Base, double& Carry, double Share = 1.0) const;
};
