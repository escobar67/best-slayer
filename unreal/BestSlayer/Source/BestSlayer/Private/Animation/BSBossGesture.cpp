#include "Animation/BSBossGesture.h"

FVector FBSBossGesturePlayer::Shortest(const FVector& Deg)
{
	const float Turn = static_cast<float>(Deg.Size());
	return Turn > 180.f ? Deg * ((Turn - 360.f) / Turn) : Deg;
}

void FBSBossGesturePlayer::Aim(const TArray<FBSBossTurn>& Targets, float InRiseS)
{
	TArray<FMove> Next;
	for (const FBSBossTurn& Target : Targets)
	{
		FMove M;
		M.Bone = Target.Bone;
		M.To = Target.Deg;
		Next.Add(M);
	}
	for (const FBSBossTurn& Held : Now)
	{
		FMove* Same = nullptr;
		for (FMove& M : Next)
		{
			if (M.Bone == Held.Bone) { Same = &M; }
		}
		if (!Same)
		{
			Same = &Next.AddDefaulted_GetRef();
			Same->Bone = Held.Bone;
		}
		Same->From = Shortest(Held.Deg);
	}
	Moves = Next;
	RiseS = FMath::Max(InRiseS, 0.01f);
	Clock = 0.f;
}

void FBSBossGesturePlayer::Start(const FBSBossGesture& Gesture, float InRiseS)
{
	Aim(Gesture.Turns, InRiseS);
	ShakeDeg = Gesture.ShakeDeg;
	ShakeHz = Gesture.ShakeHz;
}

void FBSBossGesturePlayer::Release(float ReleaseS)
{
	Aim(TArray<FBSBossTurn>(), ReleaseS);
	ShakeDeg = 0.f;
}

void FBSBossGesturePlayer::Tick(float Dt)
{
	if (Moves.Num() == 0)
	{
		return;
	}
	Clock += Dt;
	const float T = FMath::Clamp(Clock / RiseS, 0.f, 1.f);
	const float Ease = 1.f - (1.f - T) * (1.f - T); // la silhouette se lit tôt, puis se tend jusqu'au coup
	Now.Reset();
	bool bHeld = false;
	for (int32 I = 0; I < Moves.Num(); ++I)
	{
		const FMove& M = Moves[I];
		FBSBossTurn Turn;
		Turn.Bone = M.Bone;
		Turn.Deg = M.From + (M.To - M.From) * static_cast<double>(Ease);
		if (ShakeDeg > 0.f)
		{
			// Chaque os bat à contretemps du précédent, dans son propre sens
			const FVector Way = M.To.GetSafeNormal();
			Turn.Deg += Way * static_cast<double>(ShakeDeg * Ease * FMath::Sin(2.f * PI * ShakeHz * Clock + 2.1f * static_cast<float>(I)));
		}
		bHeld = bHeld || !M.To.IsNearlyZero();
		Now.Add(Turn);
	}
	if (!bHeld && T >= 1.f)
	{
		Moves.Reset();
		Now.Reset();
	}
}
