#include "Tutorial/BSPracticeRules.h"

namespace BSPracticeRulesDetail
{
	static const int32 DamageSteps[] = {1, 3, 10};
	static constexpr int32 NumDamageSteps = 3;
}

bool FBSPracticeMeter::Tick(float Dt, int64 TotalDealt)
{
	Clock += Dt;
	if (Clock < 1.f)
	{
		return false;
	}
	Clock = FMath::Min(Clock - 1.f, 1.f);
	Samples.Add(TotalDealt);
	if (Samples.Num() > WindowS + 1)
	{
		Samples.RemoveAt(0);
	}
	const int32 Span = Samples.Num() - 1;
	Dps = Span > 0 ? static_cast<int32>(FMath::Max<int64>(Samples[Span] - Samples[0], 0) / Span) : 0;
	return true;
}

void FBSPracticeMeter::Reset(int64 TotalDealt)
{
	Samples.Reset();
	Samples.Add(TotalDealt);
	Clock = 0.f;
	Dps = 0;
}

FString BSPractice::Source()
{
	return FString(TEXT("practice"));
}

TArray<FString> BSPractice::BossOrder()
{
	return {TEXT("contremaitre"), TEXT("mere_crachat"), TEXT("grand_recycleur"), TEXT("astrarique")};
}

int32 BSPractice::DamageStep(int32 Current, int32 Step)
{
	using namespace BSPracticeRulesDetail;
	for (int32 I = 0; I < NumDamageSteps; ++I)
	{
		if (DamageSteps[I] == Current)
		{
			return DamageSteps[(I + (Step < 0 ? NumDamageSteps - 1 : 1)) % NumDamageSteps];
		}
	}
	return DamageSteps[0];
}

TArray<FBSPracticeMod> BSPractice::Modifiers(const FBSPracticeCheats& Cheats)
{
	TArray<FBSPracticeMod> Out;
	if (Cheats.DamageMult != 1)
	{
		const float Mult = static_cast<float>(Cheats.DamageMult);
		Out.Add(FBSPracticeMod{TEXT("damage_mult"), Mult});
		Out.Add(FBSPracticeMod{TEXT("skill_damage_mult"), Mult});
	}
	if (Cheats.bFastCooldowns)
	{
		Out.Add(FBSPracticeMod{TEXT("skill_cooldown_mult"), FastCooldownMult});
		Out.Add(FBSPracticeMod{TEXT("dash_cooldown_mult"), FastCooldownMult});
		Out.Add(FBSPracticeMod{TEXT("attack_cooldown_mult"), FastCooldownMult});
	}
	return Out;
}

int32 BSPractice::XpToNextLevel(int32 Xp, int32 Needed)
{
	return FMath::Max(Needed - Xp, 1);
}

bool BSPractice::Available(bool bShipping)
{
	return !bShipping;
}
