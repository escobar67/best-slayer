#pragma once

#include "CoreMinimal.h"

/** Graine saisie au lancement (launch_model.gd > parse_seed). */
struct FBSMenuSeedResult
{
	bool bOk = true;
	/** 0 : au hasard. */
	int64 Master = 0;
};

/**
 * Codes de graine partageables « BS-XXXXX-XXXXX-XXXC » (GDD Hasard à graine, F2 ; seed_code.gd) : 13 caractères Crockford
 * et un caractère de contrôle (SHA-256). Un code copié du jeu Godot s'ouvre ici, et l'inverse.
 */
namespace BSMenuSeed
{
	BESTSLAYER_API FString Encode(int64 Master);
	/** Champ de graine : vide = au hasard ; code BS-… vérifié ; tout autre texte devient une graine (même mot, même partie). */
	BESTSLAYER_API FBSMenuSeedResult Parse(const FString& Text);
	/** Graine 32 bits du directeur de vagues (ABSWaveDirector::Seed) : jamais 0. */
	BESTSLAYER_API int32 ToRunSeed(int64 Master);
	/** Premier octet du SHA-256 des 8 octets (petit-boutiste) de Master, réduit à 5 bits. */
	BESTSLAYER_API int32 Control(int64 Master);
}
