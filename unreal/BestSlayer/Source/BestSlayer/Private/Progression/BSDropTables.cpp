#include "Progression/BSDropTables.h"

#include "Hero/Common/BSFlatJson.h"
#include "Progression/BSGameRng.h"
#include "Progression/BSProgressionNum.h"

namespace BSDropTablesDetail
{
	/** Coupe Text au premier point après From : « normal.gold_base » → « normal », « gold_base ». */
	void Cut(const FString& Text, int32 From, FString& Head, FString& Tail)
	{
		const TCHAR* Chars = *Text;
		int32 Dot = From;
		while (Dot < Text.Len() && Chars[Dot] != TEXT('.')) { ++Dot; }
		Head = Text.Mid(From, Dot - From);
		Tail = Dot < Text.Len() ? Text.Mid(Dot + 1, Text.Len() - Dot - 1) : FString();
	}

	void SortAmounts(TArray<FBSResourceAmount>& List)
	{
		List.Sort([](const FBSResourceAmount& A, const FBSResourceAmount& B) { return BSProgressionNum::Less(A.Id, B.Id); });
	}

	void AddAll(TArray<FBSResourceAmount>& Gains, const TArray<FBSResourceAmount>& Extra, double Divisor, FBSGameRng* Rng)
	{
		for (const FBSResourceAmount& E : Extra)
		{
			const int32 Q = FBSDropTables::Divided(E.Amount, Divisor, Rng);
			if (Q > 0) { BSResources::Add(Gains, E.Id, Q); }
		}
	}
}

bool FBSDropTables::Load(const FBSFlatJson& Currencies, TArray<FString>& OutErrors)
{
	using namespace BSDropTablesDetail;
	Sources.Reset();
	ShortWaves.Reset();
	const FString Prefix = TEXT("sources.");
	for (const FBSFlatJson::FEntry& E : Currencies.Entries)
	{
		if (!E.bIsNumber || !E.Key.StartsWith(Prefix))
		{
			continue;
		}
		FString Id;
		FString Rest;
		Cut(E.Key, Prefix.Len(), Id, Rest);
		FSource* S = nullptr;
		for (FSource& Known : Sources)
		{
			if (Known.Id == Id) { S = &Known; }
		}
		if (!S)
		{
			S = &Sources.AddDefaulted_GetRef();
			S->Id = Id;
		}
		FString Section;
		FString Field;
		Cut(Rest, 0, Section, Field);
		const int32 Whole = BSProgressionNum::Round(E.Number);
		if (Section == TEXT("gold_base")) { S->GoldBase = BSProgressionNum::Exact(E.Number); }
		else if (Section == TEXT("gold_flat")) { S->GoldFlat = Whole; }
		else if (Section == TEXT("guaranteed")) { BSResources::Add(S->Guaranteed, Field, Whole); }
		else if (Section == TEXT("chances"))
		{
			FBSItemStat C;
			C.Key = Field;
			C.Value = BSProgressionNum::Exact(E.Number);
			S->Chances.Add(C);
		}
		else if (Section == TEXT("by_affix") || Section == TEXT("by_wave"))
		{
			FString GroupKey;
			FString Resource;
			Cut(Field, 0, GroupKey, Resource);
			TArray<FGroup>& Groups = Section == TEXT("by_affix") ? S->ByAffix : S->ByWave;
			if (Groups.Num() == 0 || !(Groups.Last().Key == GroupKey)) { Groups.AddDefaulted_GetRef().Key = GroupKey; }
			BSResources::Add(Groups.Last().Amounts, Resource, Whole);
		}
	}
	for (FSource& S : Sources)
	{
		SortAmounts(S.Guaranteed);
		for (FGroup& G : S.ByAffix) { SortAmounts(G.Amounts); }
		for (FGroup& G : S.ByWave) { SortAmounts(G.Amounts); }
		S.Chances.Sort([](const FBSItemStat& A, const FBSItemStat& B) { return BSProgressionNum::Less(A.Key, B.Key); });
	}
	for (const float W : Currencies.Numbers(TEXT("sources.short_wave.waves"))) { ShortWaves.Add(BSProgressionNum::Round(W)); }
	DividedSources = Currencies.Texts(TEXT("coop_divided_sources"));
	GoldWaveGrowth = BSProgressionNum::Exact(Currencies.NumberOr(TEXT("gold_wave_growth"), 0.f));
	LuckFactor = BSProgressionNum::Exact(Currencies.NumberOr(TEXT("luck_factor"), 0.f));
	bDivideByScale = Currencies.BoolOr(TEXT("coop_divide_by_scale"), false);
	if (Sources.Num() == 0)
	{
		OutErrors.Add(TEXT("currencies.json > sources : aucune table de butin"));
		return false;
	}
	return true;
}

const FBSDropTables::FSource* FBSDropTables::Find(const FString& Id) const
{
	for (const FSource& S : Sources)
	{
		if (S.Id == Id) { return &S; }
	}
	return nullptr;
}

int32 FBSDropTables::GoldFor(double Base, int32 Wave) const
{
	return Base <= 0.0 ? 0 : BSProgressionNum::Ceil(Base * (1.0 + GoldWaveGrowth * static_cast<double>(FMath::Max(Wave, 0))) - 0.0001);
}

double FBSDropTables::MaterialChance(double Base, double Luck) const
{
	return FMath::Clamp(Base * (1.0 + FMath::Max(Luck, 0.0) * LuckFactor), 0.0, 1.0);
}

bool FBSDropTables::IsShortWaveRewarded(int32 Wave) const
{
	return ShortWaves.Contains(Wave);
}

int32 FBSDropTables::Divided(int32 Amount, double Divisor, FBSGameRng* Rng)
{
	constexpr double Eps = 0.000001;
	if (Divisor <= 1.0 + Eps || Amount <= 0)
	{
		return Amount;
	}
	const double X = static_cast<double>(Amount) / Divisor;
	const int32 Whole = BSProgressionNum::Floor(X);
	const double Rest = X - static_cast<double>(Whole);
	return Rest > Eps && Rng && Rng->Chance(Rest) ? Whole + 1 : Whole;
}

double FBSDropTables::Divisor(const FString& Source, int32 Heroes, double ScalePerPlayer) const
{
	return Heroes > 1 && bDivideByScale && DividedSources.Contains(Source)
		? 1.0 + ScalePerPlayer * static_cast<double>(Heroes - 1) : 1.0;
}

TArray<FBSResourceAmount> FBSDropTables::Roll(const FString& Source, const FBSDropContext& Context, FBSGameRng* Rng) const
{
	using namespace BSDropTablesDetail;
	TArray<FBSResourceAmount> Gains;
	const FSource* S = Find(Source);
	if (!S)
	{
		return Gains;
	}
	const double Div = FMath::Max(Context.Divisor, 1.0);
	const int32 Gold = Divided(GoldFor(S->GoldBase, Context.Wave) + S->GoldFlat, Div, Rng);
	if (Gold > 0) { BSResources::Add(Gains, TEXT("gold"), Gold); }
	AddAll(Gains, S->Guaranteed, Div, Rng);
	for (const FGroup& G : S->ByAffix)
	{
		if (G.Key == Context.Affix) { AddAll(Gains, G.Amounts, Div, Rng); }
	}
	const FString WaveKey = FString::FromInt(Context.Wave);
	for (const FGroup& G : S->ByWave)
	{
		if (G.Key == WaveKey) { AddAll(Gains, G.Amounts, Div, Rng); }
	}
	for (const FBSItemStat& C : S->Chances)
	{
		const double P = MaterialChance(C.Value, Context.Luck) / Div;
		if (P >= 1.0 || (P > 0.0 && Rng && Rng->Chance(P))) { BSResources::Add(Gains, C.Key, 1); }
	}
	return Gains;
}
