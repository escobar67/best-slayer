#include "Hub/BSHubComboCue.h"

#include "Combat/BSHeroCombatComponent.h"
#include "GameFramework/Pawn.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Common/BSHeroReflexLink.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"

void UBSHubComboCue::Follow(const APawn* Hero)
{
	if (Hero == nullptr)
	{
		return;
	}
	if (Heard.Get() == Hero)
	{
		if (const FBSHeroReflex* Reflex = BSHeroReflexLink::Of(*Hero)) { Say(Coach.Watch(*Reflex)); }
		return;
	}
	Heard = Hero;
	BSHeroReflexLink::Listen(*Hero, this, [this](const FBSHeroReflexEvent& Event) { Say(Coach.Hear(Event)); });
	Opening = FString();
	if (UBSHeroCombatComponent* Fantassin = Hero->FindComponentByClass<UBSHeroCombatComponent>())
	{
		Fantassin->OnCombatEvent.AddWeakLambda(this, [this](const FBSCombatEventData& Event)
		{
			switch (Event.Type)
			{
			case EBSCombatEvent::LungeStart: Opening = Event.bCharge ? TEXT("charge_followup") : TEXT("dash_followup"); break;
			case EBSCombatEvent::PlungeDive: Opening = TEXT("plunge_followup"); break;
			case EBSCombatEvent::FollowUpOpened: Say(Opening); break;
			case EBSCombatEvent::ReturnCutReady: Say(TEXT("return_cut_ready")); break;
			case EBSCombatEvent::ReturnCutSpent: Say(TEXT("return_cut_spent")); break;
			case EBSCombatEvent::ChargeReady: Say(TEXT("charge_ready")); break;
			case EBSCombatEvent::ChargeFull: Say(TEXT("charge_full")); break;
			default: break;
			}
		});
	}
	if (UBSSevereKitComponent* Severe = Hero->FindComponentByClass<UBSSevereKitComponent>())
	{
		Severe->OnSevereEventBP.AddUniqueDynamic(this, &UBSHubComboCue::HandleSevere);
	}
	if (UBSDemain9KitComponent* Demain = Hero->FindComponentByClass<UBSDemain9KitComponent>())
	{
		Demain->OnDemain9EventBP.AddUniqueDynamic(this, &UBSHubComboCue::HandleDemain9);
	}
	if (UBSBrecheComponent* Breche = Hero->FindComponentByClass<UBSBrecheComponent>())
	{
		Breche->OnBrecheEvent.AddWeakLambda(this, [this](const FBSBrecheEventInfo& Event)
		{
			if (Event.Kind == EBSBrecheEventKind::ComboCue) { Say(Event.Name.ToString()); }
		});
	}
}

void UBSHubComboCue::HandleSevere(const FBSSevereEventInfo& Event)
{
	if (Event.Kind == EBSSevereEventKind::ComboCue) { Say(Event.Name.ToString()); }
}

void UBSHubComboCue::HandleDemain9(const FBSDemain9EventInfo& Event)
{
	if (Event.Kind != EBSDemain9EventKind::Cue) { return; }
	if (Event.Cue == EBSDemain9CueKind::DashFollowUp) { Say(TEXT("dash_followup")); }
	else if (Event.Cue == EBSDemain9CueKind::EchoRipe) { Say(TEXT("echo_ripe")); }
	else if (Event.Cue == EBSDemain9CueKind::ChargeFollowUp) { Say(TEXT("charge_followup")); }
}
