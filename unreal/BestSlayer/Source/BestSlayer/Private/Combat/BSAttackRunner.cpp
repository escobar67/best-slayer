#include "Combat/BSAttackRunner.h"

FVector2D FBSAttackRunner::Sector(int32 K, int32 N, float HalfArcDeg, bool bReverse)
{
	const float Arc = HalfArcDeg * 2.f;
	const float SafeN = static_cast<float>(FMath::Max(N, 1));
	const float A = -HalfArcDeg + Arc * static_cast<float>(K - 1) / SafeN;
	const float B = -HalfArcDeg + Arc * static_cast<float>(K) / SafeN;
	return bReverse ? FVector2D(-B, -A) : FVector2D(A, B);
}

int32 FBSAttackRunner::TotalTicks() const
{
	return Phases[0] + Phases[1] + Phases[2];
}

int32 FBSAttackRunner::TicksLeft() const
{
	switch (Phase)
	{
	case EPhase::Windup:
		return Left + Phases[1] + Phases[2];
	case EPhase::Active:
		return Left + Phases[2];
	case EPhase::Recovery:
		return Left;
	default:
		return 0;
	}
}

void FBSAttackRunner::Start(const TArray<int32>& InPhases)
{
	Phases = InPhases;
	while (Phases.Num() < 3)
	{
		Phases.Add(1);
	}
	Phase = EPhase::Windup;
	Left = Phases[0];
	ActiveIndex = 0;
	ComboWindowLeft = 0;
}

void FBSAttackRunner::Cancel(bool bKeepCombo)
{
	Phase = EPhase::Idle;
	ActiveIndex = 0;
	Left = 0;
	ComboWindowLeft = bKeepCombo ? ComboWindowTicks : 0;
}

FBSAttackRunner::EEvent FBSAttackRunner::Step()
{
	if (ComboWindowLeft > 0)
	{
		--ComboWindowLeft;
	}
	switch (Phase)
	{
	case EPhase::Idle:
		return EEvent::None;
	case EPhase::Windup:
		if (--Left <= 0)
		{
			Phase = EPhase::Active;
			Left = Phases[1];
			ActiveIndex = 0;
		}
		return EEvent::None;
	case EPhase::Active:
		++ActiveIndex;
		if (--Left <= 0)
		{
			Phase = EPhase::Recovery;
			Left = Phases[2];
			ComboWindowLeft = ComboWindowTicks;
		}
		return EEvent::Active;
	default: // Recovery
		ActiveIndex = 0;
		if (--Left <= 0)
		{
			Phase = EPhase::Idle;
			return EEvent::Done;
		}
		return EEvent::Recovery;
	}
}
