#include "Combat/BSCombatMath.h"

namespace BSCombatMath
{
	namespace
	{
		/** Calcul en double, comme Godot (float 64 bits) : en float 32 bits, 7 × 0,75 × (1 − 50/150) tombait à 3,4999998
		 *  et s'arrondissait à 3 au lieu de 4. */
		double ResolveDamageDouble(double Base, double DamageStat, bool bCrit, double CritDamage, double Resistance, double Armor, bool bPhysical)
		{
			double D = Base * DamageStat;
			if (bCrit)
			{
				D *= CritDamage;
			}
			D *= (1.0 - Resistance);
			if (bPhysical)
			{
				D *= (1.0 - FMath::Min(Armor / (Armor + static_cast<double>(ArmorK)), static_cast<double>(ArmorMax)));
			}
			return D;
		}
	}

	float ResolveDamageExact(double Base, double DamageStat, bool bCrit, double CritDamage, double Resistance, double Armor, bool bPhysical)
	{
		if (Base <= 0.0)
		{
			return 0.f;
		}
		return static_cast<float>(ResolveDamageDouble(Base, DamageStat, bCrit, CritDamage, Resistance, Armor, bPhysical));
	}

	int32 ResolveDamage(double Base, double DamageStat, bool bCrit, double CritDamage, double Resistance, double Armor, bool bPhysical)
	{
		if (Base <= 0.0)
		{
			return 0;
		}
		const double D = ResolveDamageDouble(Base, DamageStat, bCrit, CritDamage, Resistance, Armor, bPhysical);
		return FMath::Max(1, static_cast<int32>(FMath::RoundToDouble(D)));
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
