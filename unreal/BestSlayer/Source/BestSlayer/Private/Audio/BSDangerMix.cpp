#include "Audio/BSDangerMix.h"

namespace BSDangerMixImpl
{
	/** Deux annonces du même endroit sont la même (les tics d'une mèche, l'appel et le geste d'un boss). */
	constexpr float SamePlaceCm = 150.f;
	/** Portée d'une attaque au corps à corps (m), quand reach_m ne dit rien. */
	constexpr float MeleeReachM = 3.f;

	float ReachOf(const FBSDangerRules& Rules, const FString& EventId)
	{
		return FMath::Max(Rules.Reach.Get(EventId, MeleeReachM), 0.5f);
	}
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

void FBSFxPush::Feed(const FBSFxPushRules& Rules, bool bBoss)
{
	if (!Rules.bOn) { return; }
	HoldS = (Rules.AttackMs + Rules.HoldMs) / 1000.f;
	if (bBoss) { BossHoldS = HoldS; }
}

float FBSFxPush::Tick(const FBSFxPushRules& Rules, float Dt)
{
	HoldS = FMath::Max(HoldS - Dt, 0.f);
	BossHoldS = FMath::Max(BossHoldS - Dt, 0.f);
	float Goal = HoldS > 0.f ? 1.f : 0.f;
	if (Goal > 0.f && BossHoldS <= 0.f && Rules.BudgetS > 0.f)
	{
		Goal = FMath::Clamp(1.5f - SpentS / Rules.BudgetS, 0.f, 1.f);   // entier jusqu'à la moitié du budget, nul à une fois et demie
	}
	Share = Goal > Share ? FMath::Min(Share + Dt * 1000.f / FMath::Max(Rules.AttackMs, 1.f), Goal)
		: FMath::Max(Share - Dt * 1000.f / FMath::Max(Rules.ReleaseMs, 1.f), Goal);
	SpentS = FMath::Max(SpentS + (Share - SpentS / FMath::Max(Rules.BudgetOverS, 0.1f)) * Dt, 0.f);
	return Share;
}

FBSVoiceScope FBSVoiceScope::Open(float InDb, bool bHero) const
{
	FBSVoiceScope Out;
	Out.Db = FMath::Min(FMath::Min(Db, InDb), 0.f);
	Out.bMine = bHero && (bMine || (Db >= 0.f && InDb >= 0.f));   // à moi, un recul voulu (murmure « prêt ») ne change rien ; à un allié, rien ne me le rend
	return Out;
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

bool FBSDangerMix::Covers(const FBSDangerRules& Rules, const FString& EventId, EBSDangerCall Kind, float DistM)
{
	return Kind == EBSDangerCall::Boss || (Kind == EBSDangerCall::Enemy && DistM <= BSDangerMixImpl::ReachOf(Rules, EventId));
}

float FBSDangerMix::Score(const FBSDangerRules& Rules, const FString& EventId, EBSDangerCall Kind, float DistM, float MateDistM, bool bBehind)
{
	if (Kind == EBSDangerCall::Boss) { return -2.f; }
	// Elle va me toucher : devant toutes les autres, la plus proche d'abord, qu'elle vienne de devant ou du dos
	if (Covers(Rules, EventId, Kind, DistM)) { return FMath::Min(DistM * 0.01f, 1.f) - 1.f; }
	// Plus près d'un allié que de moi : c'est à lui qu'elle parle
	const float Far = DistM + (MateDistM >= 0.f && MateDistM < DistM ? Rules.MateM : 0.f);
	return Far / BSDangerMixImpl::ReachOf(Rules, EventId) * (bBehind ? Rules.UnseenShare : 1.f);
}

bool FBSDangerMix::Front(const FBSDangerRules& Rules, bool bCovers, int32 Rank)
{
	return !Rules.bOn || bCovers || Rank < Rules.FullCount;
}

bool FBSDangerMix::InCrowd(const FBSFxPushRules& Rules, const FBSSoundEventDef& Ev, EBSDangerCall Kind, bool bMine)
{
	return Rules.bOn && !bMine && Kind == EBSDangerCall::None && !Ev.bUi && Ev.Priority >= 2 && Ev.Bus == TEXT("Effets") && !Rules.Events.Has(Ev.Id);
}

float FBSDangerMix::CrowdDb(const FBSFxPushRules& Rules, int32 Priority, int32 Voices, int32 Closer)
{
	if (!Rules.bOn || Closer < Rules.CrowdNear) { return 0.f; }
	const float Share = FMath::Clamp((static_cast<float>(Voices) - Rules.CrowdFrom) / FMath::Max(Rules.CrowdFull - Rules.CrowdFrom, 1.f), 0.f, 1.f);
	return FMath::Min(Rules.CrowdDb, 0.f) * Share * (Priority == 2 ? 0.5f : 1.f);
}

float FBSDangerMix::PushDb(const FBSFxPushRules& Rules, const FBSSoundEventDef& Ev, EBSDangerCall Kind, int32 Priority, bool bMine)
{
	if (!Rules.bOn || Kind != EBSDangerCall::None || Ev.bUi || Ev.Bus == TEXT("Interface")) { return 0.f; }
	const float ByPriority = Priority <= 1 ? Rules.P1Db : (Priority == 2 ? Rules.P2Db : (Priority == 3 ? Rules.P3Db : Rules.P4Db));
	return FMath::Min(Rules.Events.Get(Ev.Id, bMine ? FMath::Max(ByPriority, Rules.MineDb) : ByPriority), 0.f);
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
