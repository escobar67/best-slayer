#pragma once

#include "CoreMinimal.h"
#include "Waves/BSWaveTables.h"

class FBSGameRng;

/** Mémoire du tirage des vagues spéciales (F4), sauvegardée avec la partie. */
struct BESTSLAYER_API FBSSpecialStreak
{
	int32 NormalStreak = 0;
	bool bLastSpecial = false;
};

/** Rythme des vagues (wave_schedule.gd ; GDD Vagues & apparitions F4, F5, R15). Logique pure. */
namespace BSWaveSchedule
{
	/** Vagues spéciales possibles à la vague W, triées. */
	BESTSLAYER_API TArray<FString> EligibleSpecials(int32 W, const FBSWaveTables& T);

	/**
	 * F4 : vague spéciale de la vague W, ou vide. Jamais avant special_from_wave, ni juste après un boss, ni deux d'affilée ;
	 * garantie après special_pity vagues normales ; sinon special_chance (flux « waves »).
	 */
	BESTSLAYER_API FString PickSpecial(int32 W, FBSSpecialStreak& State, bool bAfterBoss, const FBSWaveTables& T, FBSGameRng& Waves);

	/** F5, F7, R15 : plafond d'ennemis vivants à Minutes de partie. */
	BESTSLAYER_API int32 MaxAlive(double Minutes, int32 Heroes, double AliveMult, const FBSWaveTables& T);

	/** Places libres : plafond − vivants − annoncés, jamais négatif. */
	BESTSLAYER_API int32 FreeRoom(int32 Cap, int32 Alive, int32 Announced);

	/** Échelle d'XP d'une gemme : palier de temps / M(N). */
	BESTSLAYER_API double XpScale(double Tier, int32 Heroes, const FBSWaveTables& T);
}
