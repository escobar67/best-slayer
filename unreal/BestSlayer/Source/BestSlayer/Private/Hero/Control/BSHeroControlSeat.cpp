#include "Hero/Control/BSHeroControlSeat.h"

#include "GameFramework/Character.h"
#include "Hero/Control/BSHeroEntranceComponent.h"
#include "Hero/Control/BSHeroInputComponent.h"
#include "Hero/Control/BSHeroLensComponent.h"
#include "Hero/Control/BSHeroLockComponent.h"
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
	UBSHeroEntranceComponent* Entrance = SeatHeroPart<UBSHeroEntranceComponent>(Hero);
	UBSHeroViewComponent* View = SeatHeroPart<UBSHeroViewComponent>(Hero);
	SeatHeroPart<UBSHeroLensComponent>(Hero);
	SeatHeroPart<UBSHeroLockComponent>(Hero);
	const bool bNewInput = !Hero.FindComponentByClass<UBSHeroInputComponent>();
	UBSHeroInputComponent* Input = SeatHeroPart<UBSHeroInputComponent>(Hero);
	if (bNewInput)
	{
		// Attaque ou dash du joueur pendant l'arrivée : elle se passe (H-04) ; un bot, lui, va au bout (hero_life.gd)
		const TWeakObjectPtr<UBSHeroEntranceComponent> Show = Entrance;
		Input->IsHeldBack = [Show]() { return Show.IsValid() && Show->IsLocked(); };
		const TWeakObjectPtr<UBSHeroInputComponent> Hands = Input;
		Input->OnFrame.AddLambda([Show, Hands](const FBSHeroInputFrame& Frame)
		{
			const bool bPlayer = Hands.IsValid() && Hands->Source == EBSHeroInputSource::Local;
			if (bPlayer && Show.IsValid() && Show->IsLocked() && (Frame.Has(BSHeroButton::Attack) || Frame.Has(BSHeroButton::Dash))) { Show->RequestSkip(); }
		});
	}
	if (!Input->SolveAim)
	{
		const TWeakObjectPtr<UBSHeroViewComponent> Look = View;
		Input->SolveAim = [Look](float& YawDeg, float& PitchDeg) { return Look.IsValid() && Look->SolveAim(YawDeg, PitchDeg); };
	}
}
