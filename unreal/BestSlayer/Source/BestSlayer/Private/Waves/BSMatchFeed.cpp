#include "Waves/BSMatchFeed.h"

#include "Engine/World.h"

UBSMatchFeed* UBSMatchFeed::Of(const UObject* Context)
{
	const UWorld* World = Context != nullptr ? Context->GetWorld() : nullptr;
	return World != nullptr ? World->GetSubsystem<UBSMatchFeed>() : nullptr;
}

void UBSMatchFeed::SetPhase(EBSMatchPhase NewPhase, int32 NewWave)
{
	if (bLive && NewPhase == Phase && NewWave == Wave)
	{
		return;
	}
	bLive = true;
	Phase = NewPhase;
	Wave = NewWave;
	OnPhase.Broadcast(Phase, Wave);
}

void UBSMatchFeed::SetCounts(int32 NewAlive, int32 NewFinalWave, float NewCountdown)
{
	Alive = NewAlive;
	FinalWave = NewFinalWave;
	Countdown = NewCountdown;
}

void UBSMatchFeed::NotifyBoss(ABSBossBase* Boss)
{
	OnBoss.Broadcast(Boss);
}

void UBSMatchFeed::NotifyHeroReturn()
{
	OnHeroReturn.Broadcast();
}
