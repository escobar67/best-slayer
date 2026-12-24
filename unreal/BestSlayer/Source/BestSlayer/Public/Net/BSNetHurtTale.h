#pragma once

#include "CoreMinimal.h"

/**
 * Qui raconte un coup reçu au joueur distant ? Son accusé, quand le coup l'étourdit et que son poste peut jouer la réaction ;
 * sinon le message du coup, marqué `FBSNetHit::Plain`. Une seule réaction par coup, jamais deux, jamais aucune.
 *
 * Les deux postes tiennent le même compte. Un accusé ne raconte que le début d'un étourdissement, et l'invité refuse d'en
 * jouer un autre pendant sa protection de blessure. Tout coup reçu pendant ce temps, ou déjà étourdi, est marqué par l'hôte.
 */
class BESTSLAYER_API FBSNetHurtTeller
{
public:
	/** Hôte : un coup franc vient de porter. */
	void Strike(bool bStaggered)
	{
		bStruck = true;
		bAckTells |= bStaggered && Quiet <= 0 && !bDizzy;
	}
	/** Hôte : une perte sans coup franc (brûlure) n'a ni son ni arc. */
	bool WasStruck() const { return bStruck; }
	/** Hôte : le message du coup doit porter `Plain`, aucun accusé ne le racontera. */
	bool IsPlain() const { return bStruck && !bAckTells; }
	/** Hôte : fin du tick. GuardTicks : protection de blessure du héros, en ticks ; bStillDizzy : ce que dit l'accusé du tick. */
	void EndTick(int32 GuardTicks, bool bStillDizzy)
	{
		bDizzy = bStillDizzy;
		Quiet = bAckTells ? FMath::Max(GuardTicks, 0) : FMath::Max(Quiet - 1, 0);
		bStruck = bAckTells = false;
	}

private:
	int32 Quiet = 0;
	bool bDizzy = false;
	bool bStruck = false;
	bool bAckTells = false;
};

/** Pendant de FBSNetHurtTeller chez l'invité : ce que son poste joue quand un accusé le dit étourdi. */
class BESTSLAYER_API FBSNetHurtEcho
{
public:
	/** Un accusé de plus, étourdi ou non. Vrai une seule fois par coup : sa réaction (ou son seul bruit) se joue maintenant. */
	bool Hear(bool bStaggered, int32 GuardTicks)
	{
		const bool bBegins = bStaggered && !bDizzy;
		bDizzy = bStaggered;
		if (!bBegins || Quiet > 0) { return false; }
		Quiet = FMath::Max(GuardTicks, 0);
		return true;
	}
	/** Un tick joué de plus. */
	void Step() { Quiet = FMath::Max(Quiet - 1, 0); }
	void Reset()
	{
		Quiet = 0;
		bDizzy = false;
	}

private:
	int32 Quiet = 0;
	bool bDizzy = false;
};
