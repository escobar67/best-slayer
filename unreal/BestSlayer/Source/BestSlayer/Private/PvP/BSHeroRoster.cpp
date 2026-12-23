#include "PvP/BSHeroRoster.h"

#include "Combat/BSEnemyHit.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

namespace BSHeroRosterImpl
{
	/** Une source par monde : en éditeur, plusieurs mondes de jeu peuvent tourner à la fois. */
	TMap<TWeakObjectPtr<const UWorld>, BSHeroRoster::FSource>& Sources()
	{
		static TMap<TWeakObjectPtr<const UWorld>, BSHeroRoster::FSource> Map;
		return Map;
	}
}

void BSHeroRoster::Set(const UWorld& World, FSource Source)
{
	BSHeroRosterImpl::Sources().Add(TWeakObjectPtr<const UWorld>(&World), MoveTemp(Source));
}

void BSHeroRoster::Clear(const UWorld& World)
{
	BSHeroRosterImpl::Sources().Remove(TWeakObjectPtr<const UWorld>(&World));
}

void BSHeroRoster::ForEach(const AActor& Seeker, TFunctionRef<void(APawn&)> Visit)
{
	TArray<APawn*> Pawns;
	const FSource* Source = BSHeroRosterImpl::Sources().Num() > 0
		? BSHeroRosterImpl::Sources().Find(TWeakObjectPtr<const UWorld>(Seeker.GetWorld())) : nullptr;
	if (Source && *Source)
	{
		(*Source)(Seeker, Pawns);
	}
	else
	{
		const int32 Players = UGameplayStatics::GetNumPlayerControllers(&Seeker);
		for (int32 i = 0; i < Players; ++i)
		{
			Pawns.Add(UGameplayStatics::GetPlayerPawn(&Seeker, i));
		}
	}
	for (APawn* Pawn : Pawns)
	{
		if (!Pawn)
		{
			continue;
		}
		if (const IBSHeroDamageable* Hero = Cast<IBSHeroDamageable>(Pawn); Hero && !Hero->IsTargetable())
		{
			continue;
		}
		Visit(*Pawn);
	}
}
