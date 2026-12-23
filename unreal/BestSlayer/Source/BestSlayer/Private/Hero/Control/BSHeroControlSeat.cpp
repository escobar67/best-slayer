#include "Hero/Control/BSHeroControlSeat.h"

#include "GameFramework/Character.h"
#include "Hero/Control/BSHeroEntranceComponent.h"
#include "Hero/Control/BSHeroInputComponent.h"
#include "Hero/Control/BSHeroLensComponent.h"
#include "Hero/Control/BSHeroViewComponent.h"

namespace
{
	template <typename TPart>
	TPart* SeatHeroPart(ACharacter& Hero)
	{
		if (TPart* Already = Hero.FindComponentByClass<TPart>())
		{
			return Already;
		}
		TPart* Part = NewObject<TPart>(&Hero);
		Part->RegisterComponent();
		return Part;
	}
}

void BSHeroControl::Seat(ACharacter& Hero)
{
	// Dans cet ordre : chacun cherche les précédents à son lancement
	SeatHeroPart<UBSHeroEntranceComponent>(Hero);
	UBSHeroViewComponent* View = SeatHeroPart<UBSHeroViewComponent>(Hero);
	SeatHeroPart<UBSHeroLensComponent>(Hero);
	UBSHeroInputComponent* Input = SeatHeroPart<UBSHeroInputComponent>(Hero);
	if (!Input->SolveAim)
	{
		const TWeakObjectPtr<UBSHeroViewComponent> Look = View;
		Input->SolveAim = [Look](float& YawDeg, float& PitchDeg) { return Look.IsValid() && Look->SolveAim(YawDeg, PitchDeg); };
	}
}
