#include "Hero/Common/BSHeroStats.h"

#include "Hero/Common/BSFlatJson.h"

namespace
{
	/** Tri par insertion : déterministe, sans dépendre de l'ordre d'ajout (Godot trie avant de sommer). */
	void SortValues(TArray<float>& V)
	{
		for (int32 i = 1; i < V.Num(); ++i)
		{
			const float X = V[i];
			int32 j = i - 1;
			while (j >= 0 && V[j] > X)
			{
				V[j + 1] = V[j];
				--j;
			}
			V[j + 1] = X;
		}
	}
}

float FBSStatValue::SoftCapped(float SumAdd, float K)
{
	if (K <= 0.f || SumAdd <= 0.f)
	{
		return SumAdd;
	}
	return SumAdd / (1.f + SumAdd / K);
}

float FBSStatValue::MultCompressed(float Prod, float K, float Free)
{
	if (K <= 0.f || Prod <= Free)
	{
		return Prod;
	}
	const float Extra = Prod - Free;
	return Free + Extra / (1.f + Extra / K);
}

float FBSStatValue::HasteFactor(float SumAdd)
{
	return SumAdd < 0.f ? 1.f / (1.f - SumAdd) : 1.f + SumAdd;
}

float FBSStatValue::ChainFactor(float Chain, float Free, float K)
{
	if (Chain <= Free || K <= 0.f || Free <= 0.f)
	{
		return 1.f;
	}
	const float Extra = Chain - Free;
	return (Free + Extra / (1.f + Extra / K)) / Chain;
}

float FBSStatValue::Raw() const
{
	TArray<float> Flats;
	TArray<float> Adds;
	TArray<float> Mults;
	float ExactMult = 1.f;
	for (const FMod& M : Mods)
	{
		switch (M.Layer)
		{
		case EBSStatLayer::Flat: Flats.Add(M.Value); break;
		case EBSStatLayer::Add: Adds.Add(M.Value); break;
		case EBSStatLayer::Mult:
			// Triches de l'Entraînement (source « practice ») : facteurs exacts, hors compression (stat_block.gd)
			if (M.Source == TEXT("practice")) { ExactMult *= M.Value; } else { Mults.Add(M.Value); }
			break;
		}
	}
	SortValues(Flats);
	SortValues(Adds);
	SortValues(Mults);
	float SumFlat = 0.f;
	for (const float V : Flats) { SumFlat += V; }
	float SumAdd = 0.f;
	for (const float V : Adds) { SumAdd += V; }
	float ProdMult = 1.f;
	for (const float V : Mults) { ProdMult *= V; }
	if (Def.Kind == TEXT("cooldown"))
	{
		return Def.Base * FMath::Clamp((1.f + SumAdd) * ProdMult * ExactMult, FBSHeroStats::CooldownMin, FBSHeroStats::CooldownMax);
	}
	if (Def.Kind == TEXT("haste"))
	{
		return Def.Base * FMath::Clamp(ProdMult * ExactMult * HasteFactor(SumAdd), FBSHeroStats::CooldownMin, FBSHeroStats::CooldownMax);
	}
	return (Def.Base + SumFlat) * FMath::Max(0.f, 1.f + SoftCapped(SumAdd, Def.SoftCap))
		* MultCompressed(ProdMult, Def.MultSoftCap, Def.MultFreeUntil) * ExactMult;
}

float FBSStatValue::Get() const
{
	if (Def.Kind == TEXT("cooldown") || Def.Kind == TEXT("haste"))
	{
		return Raw();
	}
	return FMath::Clamp(Raw(), Def.Min, Def.Max);
}

void FBSHeroStats::LoadCatalog(const FBSFlatJson& StatsJson)
{
	// Une stat = une clé « stats.<nom>.base » ; ses autres champs sont facultatifs
	const FString Prefix = TEXT("stats.");
	const FString BaseSuffix = TEXT(".base");
	for (const FBSFlatJson::FEntry& E : StatsJson.Entries)
	{
		if (!E.bIsNumber || !E.Key.StartsWith(Prefix) || !E.Key.EndsWith(BaseSuffix))
		{
			continue;
		}
		const FString Name = E.Key.Mid(Prefix.Len(), E.Key.Len() - Prefix.Len() - BaseSuffix.Len());
		if (Name.IsEmpty() || Name.Contains(TEXT(".")))
		{
			continue;
		}
		const FString Root = Prefix + Name;
		FBSStatDef D;
		D.Name = Name;
		D.Base = E.Number;
		D.Min = StatsJson.NumberOr(FBSFlatJson::Key(Root, TEXT("min")), D.Min);
		D.Max = StatsJson.NumberOr(FBSFlatJson::Key(Root, TEXT("max")), D.Max);
		D.Kind = StatsJson.TextOr(FBSFlatJson::Key(Root, TEXT("kind")), D.Kind);
		D.SoftCap = StatsJson.NumberOr(FBSFlatJson::Key(Root, TEXT("soft_cap")), 0.f);
		D.MultSoftCap = StatsJson.NumberOr(FBSFlatJson::Key(Root, TEXT("mult_soft_cap")), 0.f);
		D.MultFreeUntil = StatsJson.NumberOr(FBSFlatJson::Key(Root, TEXT("mult_free_until")), 2.f);
		Define(D);
	}
}

void FBSHeroStats::Define(const FBSStatDef& Def)
{
	if (FBSStatValue* Existing = Find(Def.Name))
	{
		Existing->Def = Def;
		return;
	}
	FBSStatValue V;
	V.Def = Def;
	Stats.Add(V);
}

const FBSStatValue* FBSHeroStats::Find(const FString& Name) const
{
	for (const FBSStatValue& S : Stats)
	{
		if (S.Def.Name == Name)
		{
			return &S;
		}
	}
	return nullptr;
}

FBSStatValue* FBSHeroStats::Find(const FString& Name)
{
	for (FBSStatValue& S : Stats)
	{
		if (S.Def.Name == Name)
		{
			return &S;
		}
	}
	return nullptr;
}

float FBSHeroStats::Get(const FString& Name) const
{
	const FBSStatValue* S = Find(Name);
	return S ? S->Get() : 0.f;
}

float FBSHeroStats::GetOr(const FString& Name, float Default) const
{
	const FBSStatValue* S = Find(Name);
	return S ? S->Get() : Default;
}

bool FBSHeroStats::AddModifier(const FString& Name, EBSStatLayer Layer, float Value, const FString& Source)
{
	FBSStatValue* S = Find(Name);
	if (!S || Source.StartsWith(TEXT("meta:")))
	{
		// La méta-progression ne fournit jamais de modificateur (stat_block.gd)
		return false;
	}
	FBSStatValue::FMod M;
	M.Layer = Layer;
	M.Value = Value;
	M.Source = Source;
	S->Mods.Add(M);
	return true;
}

void FBSHeroStats::RemoveSource(const FString& Source)
{
	for (FBSStatValue& S : Stats)
	{
		TArray<FBSStatValue::FMod> Kept;
		for (const FBSStatValue::FMod& M : S.Mods)
		{
			if (!(M.Source == Source))
			{
				Kept.Add(M);
			}
		}
		S.Mods = Kept;
	}
}

bool FBSHeroStats::ParseLayer(const FString& Text, EBSStatLayer& Out)
{
	if (Text == TEXT("flat")) { Out = EBSStatLayer::Flat; return true; }
	if (Text == TEXT("add")) { Out = EBSStatLayer::Add; return true; }
	if (Text == TEXT("mult")) { Out = EBSStatLayer::Mult; return true; }
	return false;
}

int32 FBSHeroStats::ApplyItem(const FBSFlatJson& StatsJson, const TArray<FString>& Keys, const TArray<float>& Values,
	const FString& Source, TArray<FString>* OutUnknown)
{
	int32 Applied = 0;
	for (int32 i = 0; i < Keys.Num() && i < Values.Num(); ++i)
	{
		const FString MapRoot = FBSFlatJson::Key(TEXT("item_stat_map"), Keys[i]);
		FString StatName = Keys[i];
		EBSStatLayer Layer = EBSStatLayer::Add;
		FString MappedStat;
		if (StatsJson.Text(FBSFlatJson::Key(MapRoot, TEXT("stat")), MappedStat))
		{
			StatName = MappedStat;
			FString LayerText;
			if (StatsJson.Text(FBSFlatJson::Key(MapRoot, TEXT("layer")), LayerText) && !ParseLayer(LayerText, Layer))
			{
				if (OutUnknown) { OutUnknown->Add(Keys[i]); }
				continue;
			}
		}
		if (AddModifier(StatName, Layer, Values[i], Source))
		{
			++Applied;
		}
		else if (OutUnknown)
		{
			OutUnknown->Add(Keys[i]);
		}
	}
	return Applied;
}
