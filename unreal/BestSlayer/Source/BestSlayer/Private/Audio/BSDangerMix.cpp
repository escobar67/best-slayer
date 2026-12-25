#include "Audio/BSDangerMix.h"

namespace BSDangerMixImpl
{
	/** Deux annonces du même endroit sont la même (les tics d'une mèche, l'appel et le geste d'un boss). */
	constexpr float SamePlaceCm = 150.f;
	/** Portée d'une attaque au corps à corps (m), quand reach_m ne dit rien. */
	constexpr float MeleeReachM = 3.f;
}

int32 FBSDangerRank::Take(const FBSDangerRules& Rules, const FVector& At, float Score, int64 NowMs)
{
	int32 Ahead = 0;
	for (int32 I = Calls.Num() - 1; I >= 0; --I)
	{
		if (NowMs - Calls[I].Ms >= static_cast<int64>(Rules.WindowS * 1000.f) || (Calls[I].At - At).Size() <= BSDangerMixImpl::SamePlaceCm)
		{
			Calls.RemoveAt(I);
			continue;
		}
		Ahead += Calls[I].Score < Score ? 1 : 0;
	}
	FCall& Mine = Calls.AddDefaulted_GetRef();
	Mine.At = At;
	Mine.Score = Score;
	Mine.Ms = NowMs;
	return Ahead;
}

void FBSFxPush::Feed(const FBSFxPushRules& Rules)
{
	if (Rules.bOn) { HoldS = (Rules.AttackMs + Rules.HoldMs) / 1000.f; }
}

float FBSFxPush::Tick(const FBSFxPushRules& Rules, float Dt)
{
	HoldS = FMath::Max(HoldS - Dt, 0.f);
	Share = HoldS > 0.f ? FMath::Min(Share + Dt * 1000.f / FMath::Max(Rules.AttackMs, 1.f), 1.f)
		: FMath::Max(Share - Dt * 1000.f / FMath::Max(Rules.ReleaseMs, 1.f), 0.f);
	return Share;
}

EBSDangerCall FBSDangerMix::Of(const FBSAudioConfig& Cfg, const FString& EventId, int32 Priority)
{
	if (Priority > 1) { return EBSDangerCall::None; }
	if (EventId.Contains(TEXT("_windup_")) || EventId.StartsWith(TEXT("telegraph_court_"))) { return EBSDangerCall::Boss; }
	for (const FString& Own : Cfg.BossTelegraphs.Values)
	{
		if (Own == EventId) { return EBSDangerCall::Boss; }
	}
	return EventId.StartsWith(TEXT("telegraph")) || Cfg.Danger.Also.Contains(EventId) ? EBSDangerCall::Enemy : EBSDangerCall::None;
}

float FBSDangerMix::Score(const FBSDangerRules& Rules, const FString& EventId, EBSDangerCall Kind, float DistM, float MateDistM, bool bBehind)
{
	if (Kind == EBSDangerCall::Boss) { return -1.f; }
	// Plus près d'un allié que de moi : c'est à lui qu'elle parle
	const float Far = DistM + (MateDistM >= 0.f && MateDistM < DistM ? Rules.MateM : 0.f);
	return Far / FMath::Max(Rules.Reach.Get(EventId, BSDangerMixImpl::MeleeReachM), 0.5f) * (bBehind ? Rules.UnseenShare : 1.f);
}

bool FBSDangerMix::Front(const FBSDangerRules& Rules, EBSDangerCall Kind, int32 Rank)
{
	return !Rules.bOn || Kind != EBSDangerCall::Enemy || Rank < Rules.FullCount;
}

float FBSDangerMix::PushDb(const FBSFxPushRules& Rules, const FBSSoundEventDef& Ev, EBSDangerCall Kind, int32 Priority)
{
	if (!Rules.bOn || Kind != EBSDangerCall::None || Ev.bUi || Ev.Bus == TEXT("Interface")) { return 0.f; }
	const float ByPriority = Priority <= 1 ? Rules.P1Db : (Priority == 2 ? Rules.P2Db : (Priority == 3 ? Rules.P3Db : Rules.P4Db));
	return FMath::Min(Rules.Events.Get(Ev.Id, ByPriority), 0.f);
}

float FBSDangerMix::DipDb(const FBSFxPushRules& Rules, float PushDb, float Share, float AgeS)
{
	const float Grown = Rules.PunchMs > 0.f ? FMath::Clamp(AgeS * 1000.f / Rules.PunchMs, 0.f, 1.f) : 1.f;
	return PushDb * Share * Grown;
}

float FBSDangerMix::FilterHz(const FBSDangerRules& Rules, EBSDangerCall Kind, bool bFront, bool bBehind)
{
	if (!Rules.bOn || Kind == EBSDangerCall::None) { return 0.f; }
	return bFront ? (bBehind ? Rules.BehindHz : 0.f) : Rules.OtherHz;
}

FBSMasterDynamics FBSDangerMix::Dynamics(const FBSAudioConfig& Cfg, bool bNight)
{
	FBSMasterDynamics Out = Cfg.Master;
	if (bNight)
	{
		Out.CompThresholdDb = Cfg.Night.CompThresholdDb;
		Out.CompRatio = Cfg.Night.CompRatio;
		Out.CompGainDb = Cfg.Night.CompGainDb;
	}
	return Out;
}
