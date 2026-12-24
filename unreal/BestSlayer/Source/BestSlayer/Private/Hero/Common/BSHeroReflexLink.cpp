#include "Hero/Common/BSHeroReflexLink.h"

#include "Combat/BSHeroCombatComponent.h"
#include "GameFramework/Actor.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"

const FBSHeroReflex* BSHeroReflexLink::Of(const AActor& Hero)
{
	if (const UBSSevereKitComponent* S = Hero.FindComponentByClass<UBSSevereKitComponent>()) { return &S->GetKit().GetBody().Reflex; }
	if (const UBSDemain9KitComponent* D = Hero.FindComponentByClass<UBSDemain9KitComponent>()) { return &D->GetKit().GetBody().Reflex; }
	if (const UBSBrecheComponent* B = Hero.FindComponentByClass<UBSBrecheComponent>()) { return &B->GetKit().GetBody().Reflex; }
	const UBSHeroCombatComponent* F = Hero.FindComponentByClass<UBSHeroCombatComponent>();
	return F ? &F->GetCombat().GetReflex() : nullptr;
}

void BSHeroReflexLink::Listen(const AActor& Hero, UObject* Owner, TFunction<void(const FBSHeroReflexEvent&)> Hear)
{
	if (UBSSevereKitComponent* S = Hero.FindComponentByClass<UBSSevereKitComponent>()) { S->OnHeroReflex.AddWeakLambda(Owner, Hear); }
	else if (UBSDemain9KitComponent* D = Hero.FindComponentByClass<UBSDemain9KitComponent>()) { D->OnHeroReflex.AddWeakLambda(Owner, Hear); }
	else if (UBSBrecheComponent* B = Hero.FindComponentByClass<UBSBrecheComponent>()) { B->OnHeroReflex.AddWeakLambda(Owner, Hear); }
	else if (UBSHeroCombatComponent* F = Hero.FindComponentByClass<UBSHeroCombatComponent>()) { F->OnHeroReflex.AddWeakLambda(Owner, Hear); }
}
