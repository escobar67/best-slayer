#include "Combat/BSCombatMath.h"

namespace BSCombatMath
{
	float ResolveDamageExact(float Base, float DamageStat, bool bCrit, float CritDamage, float Resistance, float Armor, bool bPhysical)
	{
		if (Base <= 0.f)
		{
			return 0.f;
		}
		float D = Base * DamageStat;
		if (bCrit)
		{
			D *= CritDamage;
		}
		D *= (1.f - Resistance);
		if (bPhysical)
		{
			D *= (1.f - FMath::Min(Armor / (Armor + ArmorK), ArmorMax));
		}
		return D;
	}

	int32 ResolveDamage(float Base, float DamageStat, bool bCrit, float CritDamage, float Resistance, float Armor, bool bPhysical)
	{
		if (Base <= 0.f)
		{
			return 0;
		}
		return FMath::Max(1, FMath::RoundToInt(ResolveDamageExact(Base, DamageStat, bCrit, CritDamage, Resistance, Armor, bPhysical)));
	}

	int32 PhaseTicks(int32 BaseTicks, float AttackSpeed)
	{
		return FMath::Max(1, FMath::RoundToInt(static_cast<float>(BaseTicks) / FMath::Max(AttackSpeed, MinAttackSpeed)));
	}

	TArray<int32> ScaledPhases(const TArray<int32>& Base, float AttackSpeed)
	{
		TArray<int32> Out;
		for (const int32 B : Base)
		{
			Out.Add(PhaseTicks(B, AttackSpeed));
		}
		return Out;
	}

	float EffectiveKnockback(float Knockback, float Resist)
	{
		return Knockback * (1.f - FMath::Clamp(Resist, 0.f, KnockbackResistMax));
	}

	float KnockbackDistance(float Knockback, float Resist)
	{
		const float V = EffectiveKnockback(Knockback, Resist);
		return V * V / (2.f * KnockbackDecel);
	}

	bool Interrupts(float Knockback, float Resist, bool bElite)
	{
		return !bElite && EffectiveKnockback(Knockback, Resist) >= InterruptThreshold;
	}

	int32 HitstopEnd(int32 CurrentEndTick, int32 NowTick, int32 DurationTicks)
	{
		return FMath::Max(CurrentEndTick, NowTick + DurationTicks);
	}
}
