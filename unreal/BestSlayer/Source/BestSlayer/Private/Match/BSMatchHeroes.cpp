#include "Match/BSMatchHeroes.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Match/BSMatchBody.h"
#include "Match/BSMatchHeroRig.h"
#include "Presentation/BSModelPresenter.h"
#include "Presentation/BSPresentationData.h"

namespace
{
	UBSModelPresenter* MatchHeroModel(ACharacter& Hero, FName Id)
	{
		UBSModelPresenter* Model = Hero.CreateDefaultSubobject<UBSModelPresenter>(TEXT("Model"));
		Model->ModelId = Id;
		BSPresentation::ApplyBody(Hero.GetCapsuleComponent(), Id);
		return Model;
	}

	UBSMatchBody* MatchHeroStand(ACharacter& Hero, FName Id)
	{
		UBSMatchBody* Stand = Hero.CreateDefaultSubobject<UBSMatchBody>(TEXT("Stand"));
		Stand->BodyId = Id;
		return Stand;
	}
}

ABSMatchFantassin::ABSMatchFantassin()
{
	Rig = UBSMatchHeroRig::Build(*this, TEXT("fantassin"), false);
}

float ABSMatchFantassin::ReceiveEnemyHit(const FBSEnemyHitPacket& Packet)
{
	FBSEnemyHitPacket Scaled = Packet;
	Scaled.Damage *= Rig && !Packet.bDuel ? Rig->GetFantassinTakenMult() : 1.f;
	return Super::ReceiveEnemyHit(Scaled);
}

ABSMatchSevere::ABSMatchSevere()
{
	Rig = UBSMatchHeroRig::Build(*this, TEXT("severe"), true);
	Model = MatchHeroModel(*this, TEXT("severe"));
	Stand = MatchHeroStand(*this, TEXT("severe"));
}

ABSMatchDemain9::ABSMatchDemain9()
{
	Rig = UBSMatchHeroRig::Build(*this, TEXT("demain_9"), true);
	Model = MatchHeroModel(*this, TEXT("demain_9"));
	Stand = MatchHeroStand(*this, TEXT("demain_9"));
}

ABSMatchBreche::ABSMatchBreche()
{
	Rig = UBSMatchHeroRig::Build(*this, TEXT("breche"), true);
	Model = MatchHeroModel(*this, TEXT("breche"));
	Stand = MatchHeroStand(*this, TEXT("breche"));
}

UClass* BSMatchHeroes::ClassFor(const FString& HeroId)
{
	if (HeroId == TEXT("fantassin")) { return ABSMatchFantassin::StaticClass(); }
	if (HeroId == TEXT("severe")) { return ABSMatchSevere::StaticClass(); }
	if (HeroId == TEXT("demain_9")) { return ABSMatchDemain9::StaticClass(); }
	if (HeroId == TEXT("breche")) { return ABSMatchBreche::StaticClass(); }
	return nullptr;
}
