#pragma once

#include "CoreMinimal.h"

/**
 * Onde d'entraînement du mannequin, SANS moteur (training_dummy.gd) : devant Brèche, il prend son élan puis frappe, pour
 * que la garde se travaille au hub. L'onde ne touche que la garde levée : personne ne meurt au hub.
 */
class BESTSLAYER_API FBSHubPractice
{
public:
	/** Portée (m), attente avant la première onde, élan, rythme (s). */
	static constexpr float RangeM = 4.f;
	static constexpr float FirstS = 1.8f;
	static constexpr float WindupS = 0.85f;
	/** Repos après chaque onde (hub.gd > _practice_next), puis l'élan recommence. */
	static constexpr float RestS = 2.6f;
	static constexpr float Damage = 8.f;

	enum class EBeat : uint8 { None, Windup, Blocked, Missed };

	/** Un moment de l'onde, au plus un par appel. bNear : Brèche est à portée ; bGuarding : sa garde est levée. */
	EBeat Tick(float Dt, bool bNear, bool bGuarding);
	/** 0 au repos ; monte à 1 pendant l'élan. */
	float Windup() const { return bWinding ? FMath::Clamp(1.f - Left / WindupS, 0.f, 1.f) : 0.f; }

private:
	bool bWinding = false;
	/** Temps avant le prochain moment. */
	float Left = FirstS;
};
