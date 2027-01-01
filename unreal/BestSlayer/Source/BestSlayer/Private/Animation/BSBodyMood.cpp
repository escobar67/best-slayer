#include "Animation/BSBodyMood.h"

namespace
{
	/** La silhouette est lisible à cette part de la préparation ; le reste du temps, elle se tend encore un peu. */
	constexpr float MoodReadableAt = 0.45f;
	constexpr float MoodPlates = 4.f;
}

const TCHAR* FBSFoeMood::Key(EBSBodyPosture Posture)
{
	switch (Posture)
	{
	case EBSBodyPosture::Flinch: return TEXT("flinch");
	case EBSBodyPosture::Broken: return TEXT("broken");
	case EBSBodyPosture::Worn: return TEXT("worn");
	case EBSBodyPosture::LateWindup: return TEXT("late_windup");
	case EBSBodyPosture::LateStrike: return TEXT("late_strike");
	default: return TEXT("");
	}
}

FBSFoeMood FBSFoeMood::OfBoss(bool bStunned, bool bStruck, const FVector& BlowWay)
{
	FBSFoeMood Out;
	Out.bBroken = bStunned;
	Out.bFlinch = bStunned && bStruck;
	Out.bWalks = !bStunned;
	Out.bLooks = !bStunned;
	Out.Push = Out.bFlinch ? BlowWay : FVector::ZeroVector;
	return Out;
}

void FBSFoeMood::Shares(float Out[static_cast<int32>(EBSBodyPosture::Count)]) const
{
	const auto Put = [Out](EBSBodyPosture Posture, float Share) { Out[static_cast<int32>(Posture)] = Share; };
	const float T = FMath::Clamp(Telegraph, 0.f, 1.f);
	const float Early = FMath::Clamp(T / MoodReadableAt, 0.f, 1.f);
	Put(EBSBodyPosture::Flinch, bFlinch ? 1.f : 0.f);
	Put(EBSBodyPosture::Broken, bBroken ? 1.f : 0.f);
	Put(EBSBodyPosture::Worn, bBroken ? 0.f : FMath::Clamp(static_cast<float>(LostPlates) / MoodPlates, 0.f, 1.f));
	Put(EBSBodyPosture::LateWindup, bLate && bWindup ? Early * Early * (3.f - 2.f * Early) * (0.85f + 0.15f * T) : 0.f);
	Put(EBSBodyPosture::LateStrike, bLate && bActive ? 1.f : 0.f);
}
