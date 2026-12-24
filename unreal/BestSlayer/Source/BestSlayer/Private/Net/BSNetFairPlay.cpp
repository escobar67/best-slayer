#include "Net/BSNetFairPlay.h"
#include "Net/BSNetConfig.h"
#include "Net/BSNetTime.h"

float BSNetFairPlay::LagSeconds(double RttMs, int32 SnapshotHz, const FBSNetConfig& Config)
{
	// Ce qu'il voit a un demi-trajet et un délai d'affichage de retard ; son geste revient un demi-trajet et un tampon plus tard
	// Son affichage garde au moins deux envois d'avance (FBSNetReplica) : plus long quand l'hôte ralentit ses envois
	const double Shown = FMath::Max(static_cast<double>(Config.InterpDelayMs), 2000.0 / static_cast<double>(FMath::Max(SnapshotHz, 1)));
	return static_cast<float>((FMath::Max(RttMs, 0.0) + Shown + static_cast<double>(Config.BufferTarget) * FBSNetClock::TickMs) / 1000.0);
}

FBSNetHold BSNetFairPlay::HoldFor(double RttMs, int32 SnapshotHz, const FBSNetConfig& Config, bool bTimedGuard)
{
	const double MarginMs = bTimedGuard ? 0.0 : static_cast<double>(Config.LateDodgeMs);
	const double LagMs = static_cast<double>(LagSeconds(RttMs, SnapshotHz, Config)) * 1000.0;
	const double MostMs = bTimedGuard ? static_cast<double>(Config.GuardHoldMaxMs) : static_cast<double>(Config.RewindMaxMs);
	const double Ms = FMath::Clamp(LagMs - MarginMs, 0.0, MostMs);
	FBSNetHold Hold;
	Hold.Ticks = FMath::CeilToInt(static_cast<float>(Ms / FBSNetClock::TickMs - 0.001));
	Hold.LagS = static_cast<float>(FMath::Min(LagMs, Ms + MarginMs) / 1000.0);
	return Hold;
}

float BSNetFairPlay::GuardLead(const FBSNetHold& Hold, int32 WaitedTicks)
{
	return FMath::Max(Hold.LagS - static_cast<float>(WaitedTicks) / static_cast<float>(FBSNetConfig::TickHz), 0.f);
}

int32 BSNetFairPlay::HoldTicks(double RttMs, int32 SnapshotHz, const FBSNetConfig& Config)
{
	return HoldFor(RttMs, SnapshotHz, Config, false).Ticks;
}

int32 BSNetFairPlay::ShelterTicks(float Seconds)
{
	return FMath::CeilToInt(FMath::Max(Seconds, 0.f) * static_cast<float>(FBSNetConfig::TickHz) - 1e-3f);
}

bool BSNetFairPlay::MayHold(const FString& Tag, bool bSoft, bool bDuel)
{
	return !bSoft && !bDuel && !(Tag == FString(TEXT("hook")));
}

bool BSNetFairPlay::CanJumpOver(const FString& Tag)
{
	return Tag == FString(TEXT("shockwave")) || Tag == FString(TEXT("saw")) || Tag == FString(TEXT("chain"));
}

bool FBSNetShelterRule::Grant(double NowS, double EveryS)
{
	if (LastS >= 0.0 && NowS - LastS < EveryS)
	{
		return false;
	}
	LastS = NowS;
	return true;
}
