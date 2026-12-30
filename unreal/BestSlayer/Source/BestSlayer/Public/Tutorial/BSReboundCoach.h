#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroReflex.h"

/**
 * Apprend la Frappe au rebond au hub et au tutoriel : nomme ce qui vient d'arriver, et souffle la règle à qui enchaîne
 * les coups sans la trouver. Rend le nom d'un repère (BSTutorial::ComboTextFor), vide s'il n'y a rien à dire.
 */
class FBSReboundCoach
{
public:
	/** Coups donnés sans clic juste avant de souffler la règle ; elle revient au même rythme tant qu'elle n'est pas trouvée. */
	static constexpr int32 HintEverySwings = 6;

	FString Hear(const FBSHeroReflexEvent& Event)
	{
		switch (Event.Kind)
		{
		case EBSHeroReflexKind::Rebound:
			// Un clic juste peut être un hasard : la règle est trouvée à pleine chaleur
			bFound = bFound || Event.Ratio() >= 1.f;
			return Event.Ratio() >= 1.f ? TEXT("rebound_full") : TEXT("rebound");
		case EBSHeroReflexKind::Temper:
			bFound = true;
			return TEXT("rebound_temper");
		case EBSHeroReflexKind::HeatLost: return TEXT("rebound_lost");
		case EBSHeroReflexKind::RushTired: return TEXT("rush_tired");
		default: return FString();
		}
	}
	/** À chaque image. */
	FString Watch(const FBSHeroReflex& Reflex)
	{
		const int32 Now = Reflex.CurrentSwing();
		const int32 Fresh = FMath::Max(Now - LastSwing, 0);
		LastSwing = Now;
		if (bFound || !Reflex.Config.HasRebound() || Fresh == 0) { return FString(); }
		Quiet += Fresh;
		if (Quiet < HintEverySwings) { return FString(); }
		Quiet = 0;
		return TEXT("rebound_hint");
	}

private:
	bool bFound = false;
	int32 LastSwing = 0;
	int32 Quiet = 0;
};
