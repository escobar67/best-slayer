#include "Hero/Control/BSHeroInput.h"

namespace
{
	/** Déplacement ramené à une longueur d'au plus 1. */
	FVector2D InputUnitMove(const FVector2D& Move)
	{
		return Move.SizeSquared() > 1.0 ? Move.GetSafeNormal() : Move;
	}

	bool InputBeat(int32 Tick, int32 Every, int32 Offset)
	{
		return Every > 0 && Tick % Every == Offset % Every;
	}
}

FBSHeroInputFrame FBSHeroInputFrame::Make(int32 InTick, const FVector2D& InMove, float InYawDeg, uint32 InButtons, uint32 InHeld)
{
	FBSHeroInputFrame Out;
	Out.Tick = InTick;
	Out.Move = InputUnitMove(InMove);
	Out.YawDeg = InYawDeg;
	Out.Buttons = InButtons;
	Out.Held = InHeld;
	return Out;
}

void FBSHeroInputFrame::SetAim(float InYawDeg, float InPitchDeg)
{
	bHasAim = true;
	AimYawDeg = InYawDeg;
	AimPitchDeg = InPitchDeg;
}

FVector FBSHeroInputFrame::WorldMove() const
{
	const double C = static_cast<double>(FMath::Cos(FMath::DegreesToRadians(YawDeg)));
	const double S = static_cast<double>(FMath::Sin(FMath::DegreesToRadians(YawDeg)));
	return FVector(C * Move.Y - S * Move.X, S * Move.Y + C * Move.X, 0.0);
}

FBSHeroInputFrame FBSHeroInputFrame::Repeat(const FBSHeroInputFrame& Last)
{
	FBSHeroInputFrame Out = Last;
	++Out.Tick;
	Out.Buttons = 0;
	return Out;
}

void FBSHeroInputBuffer::Press(uint32 Button)
{
	bFed = true;
	if (Blocked > 0)
	{
		return;
	}
	Pending |= Button;
	if (Button & BSHeroButton::Attack)
	{
		bAttackDown = true;
	}
}

void FBSHeroInputBuffer::SetAttackHeld(bool bDown)
{
	bFed = true;
	bAttackDown = bDown && Blocked == 0;
}

FBSHeroInputFrame FBSHeroInputBuffer::Build(int32 Tick, float YawDeg)
{
	if (Blocked > 0)
	{
		Pending = 0;
		bAttackDown = false;
		return FBSHeroInputFrame::Make(Tick, FVector2D::ZeroVector, YawDeg, 0, 0);
	}
	const uint32 Buttons = Pending;
	Pending = 0;
	return FBSHeroInputFrame::Make(Tick, Move, YawDeg, Buttons, bAttackDown ? BSHeroButton::Attack : 0u);
}

TArray<FBSHeroInputFrame> FBSHeroFrameClock::Emit(const FBSHeroInputFrame& Image, int32 Steps)
{
	Kept |= Image.Buttons;
	TArray<FBSHeroInputFrame> Out;
	for (int32 I = 0; I < Steps; ++I)
	{
		FBSHeroInputFrame One = Image;
		One.Tick = Tick++;
		One.Buttons = Kept;
		Kept = 0;
		Out.Add(One);
	}
	return Out;
}

void FBSHeroBotScript::Configure(int32 Slot)
{
	constexpr int32 Slots = 4;
	constexpr int32 PhaseStep = 37;
	const int32 Index = (((Slot - 1) % Slots) + Slots) % Slots;
	const float Turn = FMath::Abs(YawStepDeg);
	YawStartDeg = -90.f * static_cast<float>(Index);
	YawStepDeg = Index % 2 == 1 ? Turn : -Turn;
	Tick = Index * PhaseStep;
}

FBSHeroInputFrame FBSHeroBotScript::FrameFor(int32 InTick) const
{
	uint32 Buttons = 0;
	Buttons |= InputBeat(InTick, AttackEvery, 0) ? BSHeroButton::Attack : 0u;
	Buttons |= InputBeat(InTick, DashEvery, DashOffset) ? BSHeroButton::Dash : 0u;
	Buttons |= InputBeat(InTick, SkillEvery, SkillOffset) ? BSHeroButton::Skill : 0u;
	Buttons |= InputBeat(InTick, UltimateEvery, UltimateOffset) ? BSHeroButton::Ultimate : 0u;
	const bool bPause = PauseEvery > 0 && InTick % PauseEvery >= PauseEvery - PauseLength;
	return FBSHeroInputFrame::Make(InTick, bPause ? FVector2D::ZeroVector : Move, YawStartDeg + YawStepDeg * static_cast<float>(InTick), Buttons);
}

bool FBSHeroBotScript::ReviveFrame(const FVector& Pos, const TArray<FBSDownedAlly>& Downs, int32 OwnSlot, FBSHeroInputFrame& Out)
{
	double Best = static_cast<double>(ReviveSeekCm);
	FVector To = FVector::ZeroVector;
	bool bFound = false;
	for (const FBSDownedAlly& D : Downs)
	{
		const FVector Gap(D.Location.X - Pos.X, D.Location.Y - Pos.Y, 0.0);
		if (D.Slot != OwnSlot && Gap.Size() <= Best)
		{
			Best = Gap.Size();
			To = Gap;
			bFound = true;
		}
	}
	if (!bFound)
	{
		return false;
	}
	// Lacet 0 : avant = +X du monde, droite = +Y
	const FVector Dir = Best <= static_cast<double>(ReviveStopCm) ? FVector::ZeroVector : To.GetSafeNormal();
	Out = FBSHeroInputFrame::Make(0, FVector2D(Dir.Y, Dir.X), 0.f, 0);
	return true;
}
