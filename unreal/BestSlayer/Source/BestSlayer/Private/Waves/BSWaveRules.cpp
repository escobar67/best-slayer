// Règles pures des vagues : mêmes formules que wave_composer.gd, wave_schedule.gd et wave_gates.gd (jeu Godot).

#include "Waves/BSWaveRules.h"

namespace
{
	constexpr float Eps = 0.0001f;

	int32 PickIndex(const TArray<int32>& From, FRandomStream& Rng)
	{
		return From[Rng.RandRange(0, From.Num() - 1)];
	}
}

float BSWaveRules::Budget(int32 W, const FBSWaveData& Cfg)
{
	return Cfg.GetNumber(TEXT("budget_base"), 12.f) + Cfg.GetNumber(TEXT("budget_growth"), 1.3f) * static_cast<float>(W - 1);
}

float BSWaveRules::HealthMultiplier(int32 W, const FBSWaveData& Cfg)
{
	return 1.f + Cfg.GetNumber(TEXT("health_growth_per_wave"), 0.12f) * static_cast<float>(FMath::Max(W, 1) - 1);
}

float BSWaveRules::DamageMultiplier(int32 W, const FBSWaveData& Cfg)
{
	return 1.f + Cfg.GetNumber(TEXT("damage_growth_per_wave"), 0.f) * static_cast<float>(FMath::Max(W, 1) - 1);
}

int32 BSWaveRules::MaxAlive(float TMin, const FBSWaveData& Cfg)
{
	const float Ramp = FMath::Clamp(TMin / FMath::Max(Cfg.GetNumber(TEXT("max_alive_ramp_minutes"), 20.f), 0.01f), 0.f, 1.f);
	const float Start = Cfg.GetNumber(TEXT("max_alive_start"), 6.f);
	const float Value = Start + (Cfg.GetNumber(TEXT("max_alive_end"), 30.f) - Start) * Ramp;
	return FMath::Min(FMath::RoundToInt(Value), FMath::RoundToInt(Cfg.GetNumber(TEXT("max_alive_cap"), 60.f)));
}

int32 BSWaveRules::SpawnRoom(int32 Cap, int32 Alive, int32 Announced)
{
	return FMath::Max(Cap - Alive - Announced, 0);
}

FName BSWaveRules::PickWeighted(const TMap<FName, float>& Weights, FRandomStream& Rng)
{
	TArray<FName> Keys;
	Weights.GetKeys(Keys);
	Keys.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
	float Total = 0.f;
	for (const FName& K : Keys)
	{
		Total += FMath::Max(Weights[K], 0.f);
	}
	if (Total <= 0.f)
	{
		return NAME_None;
	}
	float R = Rng.FRand() * Total;
	for (const FName& K : Keys)
	{
		const float Wk = FMath::Max(Weights[K], 0.f);
		if (Wk > 0.f && R < Wk)
		{
			return K;
		}
		R -= Wk;
	}
	for (int32 i = Keys.Num() - 1; i >= 0; --i)
	{
		if (Weights[Keys[i]] > 0.f)
		{
			return Keys[i];
		}
	}
	return NAME_None;
}

TArray<FName> BSWaveRules::Compose(int32 W, const FBSWaveData& Cfg, const TMap<FName, int32>& Unlock,
	const TMap<FName, float>& Costs, FRandomStream& Waves)
{
	const float Total = Budget(W, Cfg);
	float Left = Total;
	TMap<FName, float> Spent;
	TArray<FName> Queue;
	while (true)
	{
		TMap<FName, float> Options;
		for (const TPair<FName, float>& Pair : Cfg.TypeWeights)
		{
			const int32* UnlockWave = Unlock.Find(Pair.Key);
			const float* Cost = Costs.Find(Pair.Key);
			// Coût nul ou négatif ignoré : la boucle ne finirait jamais.
			if (!UnlockWave || W < *UnlockWave || !Cost || *Cost <= 0.f || Pair.Value <= 0.f || *Cost > Left + Eps)
			{
				continue;
			}
			const float* Share = Cfg.TypeMaxShare.Find(Pair.Key);
			if (Share && Spent.FindRef(Pair.Key) + *Cost > *Share * Total + Eps)
			{
				continue;
			}
			Options.Add(Pair.Key, Pair.Value);
		}
		const FName Picked = PickWeighted(Options, Waves);
		if (Picked.IsNone())
		{
			break;
		}
		const float C = Costs[Picked];
		Left -= C;
		Spent.FindOrAdd(Picked) += C;
		Queue.Add(Picked);
	}
	for (int32 i = Queue.Num() - 1; i > 0; --i)
	{
		Queue.Swap(i, Waves.RandRange(0, i));
	}
	return Queue;
}

float BSWaveRules::WidestGapDeg(const TArray<FVector2D>& Points, const TArray<int32>& Ids)
{
	if (Ids.Num() < 2)
	{
		return 360.f;
	}
	TArray<float> Angles;
	for (int32 Id : Ids)
	{
		float A = FMath::Atan2(Points[Id].Y, Points[Id].X);
		if (A < 0.f)
		{
			A += UE_TWO_PI;
		}
		Angles.Add(A);
	}
	Angles.Sort();
	float Widest = UE_TWO_PI - Angles.Last() + Angles[0];
	for (int32 k = 1; k < Angles.Num(); ++k)
	{
		Widest = FMath::Max(Widest, Angles[k] - Angles[k - 1]);
	}
	return FMath::RadiansToDegrees(Widest);
}

TArray<int32> BSWaveRules::PickGates(const TArray<FVector2D>& Points, int32 N, const TArray<int32>& Previous,
	const FBSWaveData& Cfg, FRandomStream& Rng, const TArray<int32>& Usable)
{
	TArray<int32> Best;
	if (Points.IsEmpty() || N <= 0)
	{
		return Best;
	}
	TArray<int32> All = Usable;
	if (All.IsEmpty())
	{
		for (int32 i = 0; i < Points.Num(); ++i)
		{
			All.Add(i);
		}
	}
	All.Sort();
	TArray<int32> Pool = All.FilterByPredicate([&Previous](int32 i) { return !Previous.Contains(i); });
	if (Pool.Num() < FMath::Min(N, All.Num()))
	{
		Pool = All;
	}
	const float MinSep = Cfg.GetGate(TEXT("min_separation"), 0.f);
	const float MaxGap = Cfg.GetGate(TEXT("max_gap_deg"), 360.f);
	const int32 Tries = N >= 3 ? FMath::Max(FMath::RoundToInt(Cfg.GetGate(TEXT("pick_attempts"), 1.f)), 1) : 1;
	float BestGap = TNumericLimits<float>::Max();
	for (int32 Attempt = 0; Attempt < Tries; ++Attempt)
	{
		TArray<int32> Out;
		TArray<int32> Candidates = Pool;
		while (Out.Num() < N && !Candidates.IsEmpty())
		{
			const TArray<int32> Far = Candidates.FilterByPredicate([&](int32 i)
			{
				for (int32 j : Out)
				{
					if (FVector2D::Distance(Points[i], Points[j]) < MinSep)
					{
						return false;
					}
				}
				return true;
			});
			const int32 Choice = PickIndex(Far.IsEmpty() ? Candidates : Far, Rng);
			Out.Add(Choice);
			Candidates.Remove(Choice);
		}
		const float Gap = WidestGapDeg(Points, Out);
		if (Gap < BestGap)
		{
			BestGap = Gap;
			Best = Out;
		}
		if (Gap <= MaxGap)
		{
			break;
		}
	}
	Best.Sort();
	return Best;
}
