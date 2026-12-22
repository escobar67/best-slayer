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

void UBSMatchFeed::SetHero(float NewLife, bool bNewDown)
{
	bHasHero = true;
	HeroLife = FMath::Clamp(NewLife, 0.f, 1.f);
	const bool bFalls = bNewDown && !bHeroDown;
	bHeroDown = bNewDown;
	if (bFalls)
	{
		OnHeroDown.Broadcast();
	}
}

void UBSMatchFeed::NotifyHeroReturn()
{
	bHeroDown = false;
	OnHeroReturn.Broadcast();
}

void UBSMatchFeed::NoteDealt(const FString& Tag, int32 Damage)
{
	if (Damage > 0)
	{
		Dealt.FindOrAdd(Tag) += Damage;
	}
}
