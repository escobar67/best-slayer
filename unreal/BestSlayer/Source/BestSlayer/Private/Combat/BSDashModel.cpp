#include "Combat/BSDashModel.h"

int32 FBSDashModel::CooldownTicksFor(float CooldownMult) const
{
	const int32 Ticks = FMath::CeilToInt(CooldownSeconds * FMath::Max(CooldownMult, CooldownMultFloor) * TicksPerSecond - 0.0001f);
	const int32 MinTicks = DurationTicks + FMath::CeilToInt(CooldownMinExtraSeconds * TicksPerSecond - 0.0001f);
	return FMath::Max(1, FMath::Max(Ticks, MinTicks));
}

bool FBSDashModel::CanStart(bool bGrounded, bool bStaggered) const
{
	if (bStaggered || IsDashing() || CooldownTicksLeft > 0)
	{
		return false;
	}
	return bGrounded || AirDashesUsed < AirDashes;
}

bool FBSDashModel::TryStart(const FVector& Dir, bool bGrounded, bool bStaggered, float CooldownMult)
{
	if (!CanStart(bGrounded, bStaggered))
	{
		return false;
	}
	const FVector Flat(Dir.X, Dir.Y, 0.f);
	Direction = Flat.Size() > 0.0001f ? Flat.GetSafeNormal() : FVector(1, 0, 0);
	TicksLeft = DurationTicks;
	CooldownTicksTotal = CooldownTicksFor(CooldownMult);
	CooldownTicksLeft = CooldownTicksTotal;
	if (!bGrounded)
	{
		++AirDashesUsed;
	}
	return true;
}

bool FBSDashModel::Tick()
{
	if (CooldownTicksLeft > 0)
	{
		--CooldownTicksLeft;
	}
	if (TicksLeft > 0)
	{
		--TicksLeft;
		return TicksLeft == 0;
	}
	return false;
}

float FBSDashModel::CooldownRatio() const
{
	return FMath::Clamp(static_cast<float>(CooldownTicksLeft) / static_cast<float>(FMath::Max(CooldownTicksTotal, 1)), 0.f, 1.f);
}

void FBSDashModel::Reset()
{
	TicksLeft = 0;
	CooldownTicksLeft = 0;
	AirDashesUsed = 0;
}
