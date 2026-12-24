#include "Net/BSNetFixedZone.h"

#include "GameFramework/Actor.h"

namespace
{
	FBSNetFixedZone::FInside& StrikingZone()
	{
		static FBSNetFixedZone::FInside Zone; // fil du jeu seulement
		return Zone;
	}
}

FBSNetFixedZone::FBSNetFixedZone(const FInside& Inside)
	: Before(StrikingZone())
{
	StrikingZone() = Inside;
}

FBSNetFixedZone::FBSNetFixedZone(const FVector& Center, float RadiusCm)
	: FBSNetFixedZone([Center, RadiusCm](const AActor& Hero)
	{
		return FVector::Dist2D(Hero.GetActorLocation(), Center) <= RadiusCm + Hero.GetSimpleCollisionRadius();
	})
{
}

FBSNetFixedZone::~FBSNetFixedZone()
{
	StrikingZone() = Before;
}

const FBSNetFixedZone::FInside& FBSNetFixedZone::Current()
{
	return StrikingZone();
}
