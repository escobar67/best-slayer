#include "Hero/Common/BSUltimateGauge.h"

void FBSUltimateGauge::Configure(float InChargeMax, float InGainHit, float InGainKill, float InGainBurst, float InGainInterrupt,
	float InGainPer5DamageTaken, const TArray<FString>& InTags)
{
	MaxCharge = FMath::Max(InChargeMax, 1.f);
	GainHitValue = InGainHit;
	GainKillValue = InGainKill;
	GainBurstValue = InGainBurst;
	GainInterruptValue = InGainInterrupt;
	DamageGain = InGainPer5DamageTaken;
	UltimateTags = InTags;
	Charge = FMath::Min(Charge, MaxCharge);
}

float FBSUltimateGauge::EventValue(EEvent Event) const
{
	switch (Event)
	{
	case EEvent::Hit: return GainHitValue;
	case EEvent::Kill: return GainKillValue;
	case EEvent::Burst: return GainBurstValue;
	case EEvent::Interrupt: return GainInterruptValue;
	}
	return 0.f;
}

float FBSUltimateGauge::Gain(EEvent Event, int32 Count)
{
	const float Mult = Event == EEvent::Hit || Event == EEvent::Kill ? MonsterMult : 1.f;
	return Add(EventValue(Event) * Mult * static_cast<float>(FMath::Max(Count, 0)));
}

float FBSUltimateGauge::GainScaled(EEvent Event, float Mult)
{
	return Add(EventValue(Event) * FMath::Max(Mult, 0.f));
}

float FBSUltimateGauge::GainHit(const FString& Tag)
{
	const bool bSkip = bSkipHit;
	bSkipHit = false;
	if (bSkip || UltimateTags.Contains(Tag))
	{
		return 0.f;
	}
	return Gain(EEvent::Hit);
}

float FBSUltimateGauge::TakeDamage(float Amount)
{
	if (Amount <= 0.f)
	{
		return 0.f;
	}
	DamageAcc += Amount * MonsterMult;
	const int32 Slices = static_cast<int32>(DamageAcc / DamageSlice);
	DamageAcc -= static_cast<float>(Slices) * DamageSlice;
	return Add(DamageGain * static_cast<float>(Slices));
}

float FBSUltimateGauge::Add(float Amount)
{
	if (Amount <= 0.f)
	{
		return 0.f;
	}
	const float Before = Charge;
	Charge = FMath::Min(Charge + Amount, MaxCharge);
	if (Charge >= MaxCharge && Before < MaxCharge)
	{
		bFilledSignal = true;
	}
	return Charge - Before;
}

bool FBSUltimateGauge::Consume()
{
	if (!IsFull())
	{
		return false;
	}
	Charge = 0.f;
	return true;
}

void FBSUltimateGauge::SetCharge(float Value)
{
	Charge = FMath::Clamp(Value, 0.f, MaxCharge);
}

void FBSUltimateGauge::Reset()
{
	DamageAcc = 0.f;
	bFilledSignal = false;
	bSkipHit = false;
	SetCharge(0.f);
}

bool FBSUltimateGauge::ConsumeFilledSignal()
{
	const bool bWas = bFilledSignal;
	bFilledSignal = false;
	return bWas;
}
