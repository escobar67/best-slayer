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
	OwnReleaseS = Gesture.ReleaseS;
	FreeFeet = Gesture.FreeFeet;
	LiftFrom = Lift;
	LiftTo = Gesture.LiftM;
}

void FBSBossGesturePlayer::Release(float DefaultS)
{
	Aim(TArray<FBSBossTurn>(), OwnReleaseS > 0.f ? OwnReleaseS : DefaultS);
	ShakeDeg = 0.f;
	OwnReleaseS = -1.f;
	FreeFeet.Reset();
	LiftFrom = Lift;
	LiftTo = 0.f;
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
	// Il monte avant de basculer et ne redescend qu'une fois redressé
	const float Rise = FMath::Clamp(LiftTo > LiftFrom ? T * 2.5f : (T - 0.3f) / 0.7f, 0.f, 1.f);
	Lift = LiftFrom + (LiftTo - LiftFrom) * Rise * Rise * (3.f - 2.f * Rise);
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

void BSBossGesturePose::Apply(const TArray<int32>& Parents, const TArray<int32>& Bones, const TArray<FVector>& Turns, const FVector& Lift, TArray<FBSPoseBone>& Locals)
{
	const auto RotationOf = [&Parents, &Locals](int32 Bone)
	{
		FBSPoseQuat Out;
		for (; Bone >= 0; Bone = Parents[Bone]) { Out = Locals[Bone].Rot * Out; }
		return Out;
	};
	for (int32 Bone = 0; Bone < Locals.Num(); ++Bone) // le parent d'abord : l'enfant tourne à partir de lui
	{
		for (int32 I = 0; I < Bones.Num() && I < Turns.Num(); ++I)
		{
			const double Angle = Turns[I].Size();
			if (Bones[I] != Bone || Angle < 1e-5) { continue; }
			const FBSPoseQuat Held = RotationOf(Parents[Bone]);
			Locals[Bone].Rot = (Held.Inverse() * FBSPoseQuat::AroundAxis(Turns[I] / Angle, Angle) * Held * Locals[Bone].Rot).Normalized();
		}
	}
	if (Locals.Num() > 0) { Locals[0].Pos = Locals[0].Pos + Lift; }
}
