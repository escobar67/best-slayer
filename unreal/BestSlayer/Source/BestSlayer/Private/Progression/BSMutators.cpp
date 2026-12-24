#include "Progression/BSMutators.h"

#include "Hero/Common/BSFlatJson.h"
#include "Progression/BSGameRng.h"
#include "Progression/BSProgressionNum.h"

namespace BSMutatorsDetail
{
	bool KnownScope(const FString& S)
	{
		return S == TEXT("players") || S == TEXT("enemies") || S == TEXT("both");
	}

	FString SourceOf(const FBSMutatorDef& M)
	{
		return FString(TEXT("mutator:")) + M.Id;
	}
}

bool FBSMutatorCatalog::Load(const FBSFlatJson& MutatorsJson, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	const FString File = TEXT("mutators.json > ");
	Mutators.Reset();
	Counts.Reset();
	ThreatMin = MutatorsJson.IntOr(TEXT("threat_min"), -2);
	ThreatMax = MutatorsJson.IntOr(TEXT("threat_max"), 2);
	MaxAttempts = FMath::Max(MutatorsJson.IntOr(TEXT("max_attempts"), 8), 1);
	BannerDelay = MutatorsJson.NumberOr(TEXT("banner_delay"), BannerDelay);
	BannerSeconds = MutatorsJson.NumberOr(TEXT("banner_seconds"), BannerSeconds);

	const FString Prefix = TEXT("mutators.");
	const FString Suffix = TEXT(".weight");
	const FString CountPrefix = TEXT("count_by_mode.");
	for (const FBSFlatJson::FEntry& E : MutatorsJson.Entries)
	{
		if (E.Key.StartsWith(CountPrefix) && E.Key.EndsWith(TEXT(".0")))
		{
			FModeCount C;
			C.Mode = E.Key.Mid(CountPrefix.Len(), E.Key.Len() - CountPrefix.Len() - 2);
			C.Min = FMath::Max(BSProgressionNum::Round(E.Number), 0);
			C.Max = FMath::Max(MutatorsJson.IntOr(CountPrefix + C.Mode + TEXT(".1"), 0), C.Min);
			Counts.Add(C);
			continue;
		}
		if (!E.Key.StartsWith(Prefix) || !E.Key.EndsWith(Suffix) || E.Key.Len() <= Prefix.Len() + Suffix.Len())
		{
			continue;
		}
		FBSMutatorDef M;
		M.Id = E.Key.Mid(Prefix.Len(), E.Key.Len() - Prefix.Len() - Suffix.Len());
		const FString Root = Prefix + M.Id;
		M.Weight = BSProgressionNum::Exact(E.Number);
		M.Label = MutatorsJson.TextOr(Root + TEXT(".label"), M.Id);
		M.Description = MutatorsJson.TextOr(Root + TEXT(".desc"), FString());
		M.Threat = MutatorsJson.IntOr(Root + TEXT(".threat"), 0);
		M.Epreuve = FMath::Max(MutatorsJson.IntOr(Root + TEXT(".epreuve"), 0), 0);
		M.Scope = MutatorsJson.TextOr(Root + TEXT(".scope"), FString());
		M.Incompatible = MutatorsJson.Texts(Root + TEXT(".incompatible"));
		M.Loads = MutatorsJson.Texts(Root + TEXT(".pese_sur"));
		if (M.Threat < ThreatMin || M.Threat > ThreatMax) { OutErrors.Add(File + Root + TEXT(".threat : hors des bornes")); }
		if (!BSMutatorsDetail::KnownScope(M.Scope)) { OutErrors.Add(File + Root + TEXT(".scope : portée inconnue « ") + M.Scope + TEXT(" »")); }
		const FString ModsRoot = Root + TEXT(".modifiers");
		for (int32 i = 0; i < MutatorsJson.ArrayNum(ModsRoot); ++i)
		{
			const FString ModRoot = FBSFlatJson::Key(ModsRoot, i);
			FBSMutatorModifier Mod;
			Mod.Stat = MutatorsJson.TextOr(ModRoot + TEXT(".stat"), FString());
			Mod.Value = BSProgressionNum::Exact(MutatorsJson.NumberOr(ModRoot + TEXT(".value"), 0.f));
			Mod.Scope = MutatorsJson.TextOr(ModRoot + TEXT(".scope"), M.Scope);
			if (!FBSHeroStats::ParseLayer(MutatorsJson.TextOr(ModRoot + TEXT(".layer"), FString()), Mod.Layer))
			{
				OutErrors.Add(File + ModRoot + TEXT(".layer : couche inconnue"));
			}
			if (!BSMutatorsDetail::KnownScope(Mod.Scope)) { OutErrors.Add(File + ModRoot + TEXT(".scope : portée inconnue")); }
			M.Modifiers.Add(Mod);
		}
		const FString HookPrefix = Root + TEXT(".hooks.");
		for (const FBSFlatJson::FEntry& H : MutatorsJson.Entries)
		{
			if (H.bIsNumber && H.Key.StartsWith(HookPrefix))
			{
				FBSItemStat Hook;
				Hook.Key = H.Key.Mid(HookPrefix.Len(), H.Key.Len() - HookPrefix.Len());
				Hook.Value = BSProgressionNum::Exact(H.Number);
				M.Hooks.Add(Hook);
			}
		}
		Mutators.Add(M);
	}
	Mutators.Sort([](const FBSMutatorDef& A, const FBSMutatorDef& B) { return BSProgressionNum::Less(A.Id, B.Id); });
	for (const FBSMutatorDef& M : Mutators)
	{
		for (const FString& Other : M.Incompatible)
		{
			if (!Find(Other)) { OutErrors.Add(File + M.Id + TEXT(".incompatible : mutateur inconnu « ") + Other + TEXT(" »")); }
		}
	}
	return OutErrors.Num() == Before;
}

const FBSMutatorDef* FBSMutatorCatalog::Find(const FString& Id) const
{
	for (const FBSMutatorDef& M : Mutators)
	{
		if (M.Id == Id) { return &M; }
	}
	return nullptr;
}

void FBSMutatorCatalog::CountBounds(const FString& Mode, int32& OutMin, int32& OutMax) const
{
	OutMin = 0;
	OutMax = 0;
	for (const FModeCount& C : Counts)
	{
		if (C.Mode == Mode)
		{
			OutMin = C.Min;
			OutMax = C.Max;
		}
	}
}

bool FBSMutatorCatalog::AreIncompatible(const FString& A, const FString& B) const
{
	const FBSMutatorDef* Ma = Find(A);
	const FBSMutatorDef* Mb = Find(B);
	if (!Ma || !Mb) { return false; }
	for (const FString& Load : Ma->Loads) { if (Mb->Loads.Contains(Load)) { return true; } }
	return Ma->Incompatible.Contains(B) || Mb->Incompatible.Contains(A);
}

int32 FBSMutatorCatalog::TotalThreat(const TArray<FString>& Ids) const
{
	int32 Total = 0;
	for (const FString& Id : Ids)
	{
		if (const FBSMutatorDef* M = Find(Id)) { Total += M->Threat; }
	}
	return Total;
}

bool FBSMutatorCatalog::CanAdd(const TArray<FString>& Chosen, const FString& Candidate) const
{
	const FBSMutatorDef* M = Find(Candidate);
	if (!M || Chosen.Contains(Candidate))
	{
		return false;
	}
	for (const FString& Other : Chosen)
	{
		if (AreIncompatible(Candidate, Other)) { return false; }
	}
	const int32 Total = TotalThreat(Chosen) + M->Threat;
	return Total >= ThreatMin && Total <= ThreatMax;
}

TArray<FString> FBSMutatorCatalog::Draw(const FString& Mode, FBSGameRng& Rng, const TArray<FString>& Locked) const
{
	TArray<FString> Out;
	int32 Min = 0;
	int32 Max = 0;
	CountBounds(Mode, Min, Max);
	if (Max <= 0)
	{
		return Out;
	}
	const int32 Count = Rng.IntRange(Min, Max);
	TArray<FBSWeighted> Pool;
	for (const FBSMutatorDef& M : Mutators)
	{
		if (M.Weight > 0.0 && !Locked.Contains(M.Id))
		{
			FBSWeighted E;
			E.Id = M.Id;
			E.Weight = static_cast<int32>(M.Weight);
			Pool.Add(E);
		}
	}
	for (int32 n = 0; n < Count; ++n)
	{
		int32 Picked = -1;
		for (int32 Attempt = 0; Attempt < MaxAttempts && Picked < 0; ++Attempt)
		{
			const int32 i = Rng.PickWeighted(Pool);
			if (i < 0) { break; }
			if (CanAdd(Out, Pool[i].Id)) { Picked = i; }
		}
		if (Picked < 0)
		{
			break;
		}
		Out.Add(Pool[Picked].Id);
		Pool.RemoveAt(Picked);
	}
	return Out;
}

TArray<FString> FBSMutatorCatalog::Trials(const FString& Ids, bool bOneLife) const
{
	TArray<FString> Out;
	int32 From = 0;
	for (int32 At = 0; At <= Ids.Len(); ++At)
	{
		if (At < Ids.Len() && Ids.Mid(At, 1) != TEXT(",")) { continue; }
		const FBSMutatorDef* M = Find(Ids.Mid(From, At - From));
		bool bNoEffect = false;
		if (M && bOneLife)
		{
			for (const FBSItemStat& Hook : M->Hooks) { bNoEffect |= Hook.Key == TEXT("no_lives"); }
		}
		if (M && M->Epreuve > 0 && !bNoEffect && !Out.Contains(M->Id)) { Out.Add(M->Id); }
		From = At + 1;
	}
	return Out;
}

FBSMutatorSet::FBSMutatorSet(const FBSMutatorCatalog& Catalog, const TArray<FString>& Ids)
{
	for (const FString& Id : Ids)
	{
		const FBSMutatorDef* M = Catalog.Find(Id);
		if (M && !IsActive(Id)) { Defs.Add(*M); }
	}
}

bool FBSMutatorSet::IsActive(const FString& Id) const
{
	for (const FBSMutatorDef& M : Defs)
	{
		if (M.Id == Id) { return true; }
	}
	return false;
}

bool FBSMutatorSet::HasHook(const FString& Name) const
{
	for (const FBSMutatorDef& M : Defs)
	{
		for (const FBSItemStat& H : M.Hooks)
		{
			if (H.Key == Name) { return true; }
		}
	}
	return false;
}

double FBSMutatorSet::Hook(const FString& Name, double Default) const
{
	for (const FBSMutatorDef& M : Defs)
	{
		for (const FBSItemStat& H : M.Hooks)
		{
			if (H.Key == Name) { return H.Value; }
		}
	}
	return Default;
}

double FBSMutatorSet::HookProduct(const FString& Name) const
{
	double Out = 1.0;
	for (const FBSMutatorDef& M : Defs)
	{
		for (const FBSItemStat& H : M.Hooks) { Out *= H.Key == Name ? H.Value : 1.0; }
	}
	return Out;
}

double FBSMutatorSet::HookSum(const FString& Name) const
{
	double Out = 0.0;
	for (const FBSMutatorDef& M : Defs)
	{
		for (const FBSItemStat& H : M.Hooks) { Out += H.Key == Name ? H.Value : 0.0; }
	}
	return Out;
}

int32 FBSMutatorSet::Stamps() const
{
	int32 Out = 0;
	for (const FBSMutatorDef& M : Defs) { Out += M.Epreuve; }
	return Out;
}

int32 FBSMutatorSet::ApplyTo(FBSHeroStats& Stats, EBSMutatorSide Side) const
{
	const FString Wanted = Side == EBSMutatorSide::Players ? TEXT("players") : TEXT("enemies");
	int32 Count = 0;
	for (const FBSMutatorDef& M : Defs)
	{
		const FString Source = BSMutatorsDetail::SourceOf(M);
		Stats.RemoveSource(Source);
		for (const FBSMutatorModifier& Mod : M.Modifiers)
		{
			if ((Mod.Scope == TEXT("both") || Mod.Scope == Wanted)
				&& Stats.AddModifier(Mod.Stat, Mod.Layer, static_cast<float>(Mod.Value), Source))
			{
				++Count;
			}
		}
	}
	return Count;
}

void FBSMutatorSet::RemoveFrom(FBSHeroStats& Stats) const
{
	for (const FBSMutatorDef& M : Defs) { Stats.RemoveSource(BSMutatorsDetail::SourceOf(M)); }
}

FBSEnemyMutation FBSMutatorSet::EnemyEffect(FBSHeroStats Base) const
{
	FBSEnemyMutation Out;
	const float HealthBefore = Base.Get(TEXT("max_health"));
	if (ApplyTo(Base, EBSMutatorSide::Enemies) == 0)
	{
		return Out;
	}
	if (HealthBefore > 0.f) { Out.HealthMult = Base.Get(TEXT("max_health")) / HealthBefore; }
	Out.AttackCooldownMult = Base.GetOr(TEXT("attack_cooldown_mult"), 1.f);
	return Out;
}

float FBSMutatorSet::KillHeal(float Current, float MaxHealth, float Pct)
{
	return Current <= 0.f || Pct <= 0.f ? Current : FMath::Min(Current + MaxHealth * Pct, MaxHealth);
}
