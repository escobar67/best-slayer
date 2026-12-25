#include "Waves/BSWaveCompose.h"

#include "Progression/BSGameRng.h"
#include "Progression/BSProgressionNum.h"

#include <cmath>

namespace
{
	constexpr double BSWaveComposeEps = 0.0001;

	/** d² de la montée de fin de partie : d = vagues au-delà de late_from_wave. */
	double WaveLateSquare(int32 W, const FBSWaveTables& T)
	{
		const double Late = static_cast<double>(FMath::Max(W - T.LateFromWave, 0));
		return Late * Late;
	}

	void AddWaveSpent(TArray<FBSWaveValue>& Spent, const FString& Id, double Cost)
	{
		for (FBSWaveValue& V : Spent)
		{
			if (V.Id == Id)
			{
				V.Value += Cost;
				return;
			}
		}
		FBSWaveValue New;
		New.Id = Id;
		New.Value = Cost;
		Spent.Add(New);
	}

	FBSWaveEntry NormalWaveEntry(const FString& Id)
	{
		FBSWaveEntry E;
		E.TypeId = Id;
		return E;
	}

	/** F2 : achat pondéré. Shares nul : pas de part max. Left : points restants. */
	void BuyWaveEntries(int32 W, double Total, double Left, const TArray<FBSWaveValue>& Weights, const TArray<FBSWaveValue>* Shares,
		TArray<FBSWaveValue>& Spent, const FBSWaveTables& T, FBSGameRng& Waves, TArray<FBSWaveEntry>& Queue)
	{
		for (;;)
		{
			TArray<FString> Options;
			TArray<double> OptionWeights;
			for (const FBSWaveValue& Weight : Weights)
			{
				if (!FBSWaveTables::HasValue(T.TypeCosts, Weight.Id) || !BSWaveCompose::IsUnlocked(Weight.Id, W, T) || Weight.Value <= 0.0)
				{
					continue;
				}
				const double Cost = FBSWaveTables::ValueOf(T.TypeCosts, Weight.Id, 1.0);
				if (Cost > Left + BSWaveComposeEps)
				{
					continue;
				}
				if (Shares && FBSWaveTables::HasValue(*Shares, Weight.Id)
					&& FBSWaveTables::ValueOf(Spent, Weight.Id, 0.0) + Cost > FBSWaveTables::ValueOf(*Shares, Weight.Id, 0.0) * Total + BSWaveComposeEps)
				{
					continue;
				}
				Options.Add(Weight.Id);
				OptionWeights.Add(Weight.Value);
			}
			const int32 Picked = Waves.PickWeightedValues(OptionWeights);
			if (!Options.IsValidIndex(Picked))
			{
				return;
			}
			const FString Id = Options[Picked];
			const double Cost = FBSWaveTables::ValueOf(T.TypeCosts, Id, 1.0);
			Left -= Cost;
			AddWaveSpent(Spent, Id, Cost);
			Queue.Add(NormalWaveEntry(Id));
		}
	}

	/** Un type qui arrive à cette vague y est toujours, payé sur son budget ; rien n'est tiré au sort. */
	double BuyWaveNewcomers(int32 W, double Left, const FBSWaveTables& T, TArray<FBSWaveValue>& Spent, TArray<FBSWaveEntry>& Queue)
	{
		for (const FString& Id : T.Newcomers)
		{
			const double Cost = FBSWaveTables::ValueOf(T.TypeCosts, Id, 0.0);
			if (Cost > 0.0 && Cost <= Left + BSWaveComposeEps && W == static_cast<int32>(FBSWaveTables::ValueOf(T.TypeUnlock, Id, 1.0)))
			{
				Left -= Cost;
				AddWaveSpent(Spent, Id, Cost);
				Queue.Add(NormalWaveEntry(Id));
			}
		}
		return Left;
	}

	/** Feu d'artifice, Garde : chaque type de Share reçoit sa part, le reste est acheté parmi les autres types. */
	void BuyWaveQuota(int32 W, double Total, const FBSWaveSpecial& Sp, const FBSWaveTables& T, FBSGameRng& Waves, TArray<FBSWaveEntry>& Queue)
	{
		TArray<FBSWaveValue> Spent;
		double Left = BuyWaveNewcomers(W, Total, T, Spent, Queue);
		for (const FBSWaveValue& Share : Sp.Share)
		{
			if (!FBSWaveTables::HasValue(T.TypeCosts, Share.Id) || !BSWaveCompose::IsUnlocked(Share.Id, W, T))
			{
				continue;
			}
			const double Cost = FBSWaveTables::ValueOf(T.TypeCosts, Share.Id, 1.0);
			const int32 N = BSProgressionNum::Floor((Share.Value * Total + BSWaveComposeEps) / Cost);
			for (int32 i = 0; i < N; ++i)
			{
				Queue.Add(NormalWaveEntry(Share.Id));
			}
			AddWaveSpent(Spent, Share.Id, Cost * N);
			Left -= Cost * N;
		}
		TArray<FBSWaveValue> Rest;
		for (const FBSWaveValue& V : Sp.Types)
		{
			if (!FBSWaveTables::HasValue(Sp.Share, V.Id))
			{
				Rest.Add(V);
			}
		}
		BuyWaveEntries(W, Total, Left, Rest, nullptr, Spent, T, Waves, Queue);
	}
}

double BSWaveCompose::Budget(int32 W, const FBSWaveTables& T)
{
	return T.BudgetBase + T.BudgetGrowth * static_cast<double>(W - 1) + T.BudgetGrowthLate * WaveLateSquare(W, T);
}

double BSWaveCompose::CoopScale(int32 Heroes, const FBSWaveTables& T)
{
	return 1.0 + T.CoopScalePerPlayer * static_cast<double>(FMath::Max(Heroes, 1) - 1);
}

double BSWaveCompose::CoopHealth(int32 Heroes, const FBSWaveTables& T)
{
	return 1.0 + T.CoopHealthPerPlayer * static_cast<double>(FMath::Max(Heroes, 1) - 1);
}

double BSWaveCompose::HealthMultiplier(int32 W, const FBSWaveTables& T, int32 Heroes)
{
	const double Growth = 1.0 + T.HealthGrowth * static_cast<double>(FMath::Max(W, 1) - 1) + T.HealthGrowthLate * WaveLateSquare(W, T);
	return Growth * T.EnemyHealthMult * CoopHealth(Heroes, T);
}

double BSWaveCompose::DamageMultiplier(int32 W, const FBSWaveTables& T)
{
	return (1.0 + T.DamageGrowth * static_cast<double>(FMath::Max(W, 1) - 1)) * T.EnemyDamageMult;
}

double BSWaveCompose::EliteExpectation(int32 W, int32 Heroes, const FBSWaveTables& T)
{
	if (W < T.EliteFromWave)
	{
		return 0.0;
	}
	return (T.EliteBase + T.EliteGrowth * static_cast<double>(W - 1)) * CoopScale(Heroes, T);
}

int32 BSWaveCompose::EliteCount(double E, FBSGameRng& Spawns)
{
	const double Whole = std::floor(E);
	const double Frac = E - Whole;
	int32 N = static_cast<int32>(Whole);
	if (Frac > BSWaveComposeEps && Spawns.Chance(Frac))
	{
		++N;
	}
	return N;
}

double BSWaveCompose::SecondAffixChance(int32 Heroes, const FBSWaveTables& T)
{
	return FMath::Clamp(T.CoopSecondAffixPerPlayer * static_cast<double>(Heroes - 2), 0.0, 1.0);
}

bool BSWaveCompose::IsUnlocked(const FString& TypeId, int32 W, const FBSWaveTables& T)
{
	return W >= static_cast<int32>(FBSWaveTables::ValueOf(T.TypeUnlock, TypeId, 1.0));
}

TArray<FString> BSWaveCompose::UnlockedTypes(int32 W, const FBSWaveTables& T)
{
	TArray<FString> Out;
	for (const FBSWaveValue& V : T.TypeCosts)
	{
		if (IsUnlocked(V.Id, W, T))
		{
			Out.Add(V.Id);
		}
	}
	return Out;
}

FBSWaveTables BSWaveCompose::RiftTables(const FBSWaveTables& T)
{
	FBSWaveTables Out = T;
	Out.BudgetBase *= T.Rift.BudgetMult;
	Out.BudgetGrowth *= T.Rift.BudgetMult;
	Out.BudgetGrowthLate *= T.Rift.BudgetMult;
	Out.EliteBase += T.Rift.EliteBonus;
	return Out;
}

TArray<FBSWaveEntry> BSWaveCompose::Compose(int32 W, const FString& Special, int32 Heroes, const FBSWaveTables& T,
	FBSGameRng& Waves, FBSGameRng& Spawns)
{
	const FBSWaveSpecial None;
	const FBSWaveSpecial* Found = T.FindSpecial(Special);
	const FBSWaveSpecial& Sp = Found ? *Found : None;
	const double Total = Budget(W, T) * Sp.BudgetMult * CoopScale(Heroes, T);
	TArray<FBSWaveEntry> Queue;
	if (Sp.bHasShare)
	{
		BuyWaveQuota(W, Total, Sp, T, Waves, Queue);
	}
	else
	{
		// R4 : les parts max ne valent que pour les vagues qui gardent le tirage normal
		TArray<FBSWaveValue> Spent;
		const double Left = BuyWaveNewcomers(W, Total, T, Spent, Queue);
		BuyWaveEntries(W, Total, Left, Sp.bHasTypes ? Sp.Types : T.TypeWeights, Sp.bHasTypes ? nullptr : &T.TypeMaxShare,
			Spent, T, Waves, Queue);
	}
	Waves.Shuffle(Queue);
	const int32 Elites = EliteCount(EliteExpectation(W, Heroes, T), Spawns) + Sp.ExtraElites;
	return InsertElites(Queue, Elites, W, Sp.bElitesFirst, T, Spawns, Heroes);
}

namespace BSWaveComposeDetail
{
	/** Une valeur au hasard parmi List, différente de Not ; Not s'il n'y a rien d'autre. */
	FString Other(const TArray<FString>& List, const FString& Not, FBSGameRng& Spawns)
	{
		TArray<FString> Left = List;
		Left.RemoveAll([&Not](const FString& Id) { return Id == Not; });
		return Left.Num() > 0 ? Left[Spawns.PickIndex(Left.Num())] : Not;
	}

	FBSWaveEntry Partner(const FBSWaveEntry& First, const TArray<FString>& Unlocked, const FBSWaveTables& T, FBSGameRng& Spawns)
	{
		FBSWaveEntry Out;
		Out.bElite = true;
		Out.TypeId = Other(Unlocked, First.TypeId, Spawns);
		Out.Affix = Other(T.Affixes, First.Affix, Spawns);
		return Out;
	}
}

TArray<FBSWaveEntry> BSWaveCompose::InsertElites(const TArray<FBSWaveEntry>& Queue, int32 N, int32 W, bool bFirst,
	const FBSWaveTables& T, FBSGameRng& Spawns, int32 Heroes)
{
	const TArray<FString> Unlocked = UnlockedTypes(W, T);
	if (N <= 0 || Unlocked.Num() == 0)
	{
		return Queue;
	}
	using BSWaveComposeDetail::Partner;
	struct FRanked
	{
		int32 Rank = 0;
		int32 Order = 0;
		FBSWaveEntry Entry;
	};
	const int32 Normals = Queue.Num();
	const int32 Lo = BSProgressionNum::Ceil(static_cast<double>(Normals) * (1.0 - T.EliteTailShare) - BSWaveComposeEps);
	const double P2 = SecondAffixChance(Heroes, T);
	TArray<FRanked> Elites;
	for (int32 i = 0; i < N; ++i)
	{
		FRanked R;
		R.Order = i;
		R.Entry.bElite = true;
		R.Entry.TypeId = Unlocked[Spawns.PickIndex(Unlocked.Num())];
		const int32 First = Spawns.PickIndex(T.Affixes.Num());
		if (T.Affixes.IsValidIndex(First))
		{
			R.Entry.Affix = T.Affixes[First];
		}
		if (P2 > 0.0 && T.Affixes.Num() > 1 && Spawns.Chance(P2))
		{
			TArray<FString> Others;
			for (const FString& A : T.Affixes)
			{
				if (A != R.Entry.Affix)
				{
					Others.Add(A);
				}
			}
			R.Entry.Affix2 = Others[Spawns.PickIndex(Others.Num())];
		}
		R.Rank = bFirst ? 0 : Spawns.IntRange(FMath::Min(Lo, Normals), Normals);
		Elites.Add(R);
	}
	Elites.Sort([](const FRanked& A, const FRanked& B) { return A.Rank < B.Rank || (A.Rank == B.Rank && A.Order < B.Order); });
	TArray<FBSWaveEntry> Out;
	int32 K = 0;
	for (int32 i = 0; i <= Normals; ++i)
	{
		while (K < Elites.Num() && Elites[K].Rank == i)
		{
			Out.Add(Elites[K].Entry);
			if (T.bElitePairs) { Out.Add(Partner(Elites[K].Entry, Unlocked, T, Spawns)); }
			++K;
		}
		if (i < Normals)
		{
			Out.Add(Queue[i]);
		}
	}
	return Out;
}

bool BSWaveCompose::PlaceNemesis(TArray<FBSWaveEntry>& Queue, const FString& TypeId, int32 Pick, const FBSWaveTables& T)
{
	if (Queue.Num() == 0)
	{
		return false;
	}
	FBSWaveEntry* Found = Queue.FindByPredicate([](const FBSWaveEntry& E) { return E.bElite; });
	if (!Found) { Found = Queue.FindByPredicate([&TypeId](const FBSWaveEntry& E) { return E.TypeId == TypeId; }); }
	FBSWaveEntry& Place = Found ? *Found : Queue[0];
	if (!Place.bElite) { Place.InPlaceOf = Place.TypeId; }
	Place.TypeId = TypeId;
	Place.bElite = true;
	Place.bNemesis = true;
	if (Place.Affix.IsEmpty() && T.Affixes.Num() > 0) { Place.Affix = T.Affixes[FMath::Abs(Pick) % T.Affixes.Num()]; }
	return true;
}
