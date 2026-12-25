#pragma once

#include "CoreMinimal.h"

/**
 * Taille de l'équipe suivie par un boss debout : un joueur parti l'allège, un joueur revenu le renforce, à la même part de
 * vie. Le départ n'agit qu'après LeaveDelayS (`bosses.json > coop.leave_delay_s`) : débrancher un instant n'offre aucune
 * fenêtre de dégâts. Le retour agit tout de suite. Délai négatif (clé absente) : PV fixés à l'apparition, comme dans Godot.
 */
struct BESTSLAYER_API FBSBossTeam
{
	float LeaveDelayS = -1.f;
	/** Équipe pour laquelle le boss est réglé. */
	int32 Size = 1;

	void Begin(int32 Heroes)
	{
		Size = FMath::Max(Heroes, 1);
		Missing = 0.f;
	}
	/** Vrai au pas où le boss doit prendre la taille Size. */
	bool Step(int32 Heroes, float Dt)
	{
		const int32 Now = FMath::Max(Heroes, 1);
		if (LeaveDelayS < 0.f || Now == Size)
		{
			Missing = 0.f;
			return false;
		}
		Missing += Dt;
		if (Now < Size && Missing < LeaveDelayS)
		{
			return false;
		}
		Size = Now;
		Missing = 0.f;
		return true;
	}

private:
	/** Temps écoulé avec moins de monde que prévu (s). */
	float Missing = 0.f;
};
