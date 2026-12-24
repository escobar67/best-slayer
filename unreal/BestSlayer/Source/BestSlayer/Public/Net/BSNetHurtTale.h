#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetPrediction.h"

/**
 * Qui raconte un coup reçu au joueur distant ? Son accusé, quand le coup l'étourdit : chaque étourdissement porte un numéro,
 * que l'accusé répète jusqu'au suivant. Sinon le message du coup, marqué `FBSNetHit::Plain`. Une seule réaction par coup,
 * jamais deux, jamais aucune, quels que soient le délai, la gigue et les accusés perdus.
 */
class BESTSLAYER_API FBSNetHurtTeller
{
public:
	/** Hôte : un coup franc vient de porter. */
	void Strike(bool bStaggered)
	{
		bStruck = true;
		if (!bStaggered) { return; }
		bAckTells = true;
		Serial = (Serial + 1) % FBSNetAck::HitCount;
	}
	/** Hôte : une perte sans coup franc (brûlure) n'a ni son ni arc. */
	bool WasStruck() const { return bStruck; }
	/** Hôte : le message du coup doit porter `Plain`, aucun accusé ne le racontera. */
	bool IsPlain() const { return bStruck && !bAckTells; }
	/** Hôte : le héros vient de jouer son tick ; son étourdissement et son recul sont dans son état, l'accusé peut les raconter. */
	void Publish() { Told = Serial; }
	/** Hôte : numéro du dernier étourdissement raconté, à poser dans l'accusé. */
	int32 GetSerial() const { return Told; }
	/** Hôte : fin du tick. Le numéro reste, même quand le héros change de main. */
	void EndTick() { bStruck = bAckTells = false; }

private:
	int32 Serial = 0;
	int32 Told = 0;
	bool bStruck = false;
	bool bAckTells = false;
};

/** Pendant de FBSNetHurtTeller chez l'invité. */
class BESTSLAYER_API FBSNetHurtEcho
{
public:
	/**
	 * Numéro lu dans l'accusé du tick Tick. Vrai une seule fois par étourdissement ; le premier accusé d'une partie n'est pas un
	 * coup, et un accusé arrivé après un plus récent ne dit plus rien.
	 */
	bool Hear(uint32 Tick, int32 Serial)
	{
		if (Known >= 0 && static_cast<int32>(Tick - LastTick) < 0) { return false; }
		LastTick = Tick;
		const bool bNew = Known >= 0 && Serial != Known;
		Known = Serial;
		return bNew;
	}
	void Reset() { Known = -1; }

private:
	int32 Known = -1;
	uint32 LastTick = 0;
};
