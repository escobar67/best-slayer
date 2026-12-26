#include "Loading/BSPreloadPlan.h"

bool FBSPreloadRules::Load(const FBSFlatJson& Json, const TArray<FString>& ArenaIds, TArray<FString>& OutErrors)
{
	Always = Json.Texts(TEXT("toujours"));
	NotInRun = Json.Texts(TEXT("hors_partie"));
	MaxWaitS = Json.NumberOr(TEXT("attente_max_s"), MaxWaitS);
	InFlight = FMath::Max(Json.IntOr(TEXT("en_vol"), InFlight), 1);
	InFlightHome = FMath::Max(Json.IntOr(TEXT("en_vol_accueil"), InFlightHome), 1);
	Arenas.Reset();
	for (const FString& Id : ArenaIds)
	{
		FArena One;
		One.Id = Id;
		One.Paths = Json.Texts(FBSFlatJson::Key(TEXT("arenes"), Id));
		if (One.Paths.Num() > 0) { Arenas.Add(One); }
		else { OutErrors.Add(FString(TEXT("prechargement.json > arenes > ")) + Id + TEXT(" manque : cette arène se chargera sous les yeux du joueur")); }
	}
	if (Always.Num() == 0) { OutErrors.Add(FString(TEXT("prechargement.json > toujours manque"))); }
	return Always.Num() > 0;
}

TArray<FString> FBSPreloadRules::Prefixes(const FBSPreloadRun& Run, const TArray<FBSPreloadHero>& Heroes) const
{
	TArray<FString> Out;
	for (const FBSPreloadHero& Hero : Heroes)
	{
		if (Run.Heroes.Num() > 0 && !Run.Heroes.Contains(Hero.Id)) { continue; }
		for (const FString& Folder : Hero.Folders) { Out.Add(Folder); }
	}
	for (const FArena& One : Arenas)
	{
		if (One.Id == Run.Arena) { for (const FString& Path : One.Paths) { Out.Add(Path); } }
	}
	for (const FString& Path : Always) { Out.Add(Path); }
	return Out;
}

TArray<FString> FBSPreloadRules::Choose(const TArray<FString>& Everything, const FBSPreloadRun& Run, const TArray<FBSPreloadHero>& Heroes) const
{
	TArray<FString> Out;
	TArray<uint8> Taken;
	for (int32 I = 0; I < Everything.Num(); ++I) { Taken.Add(0); }
	for (const FString& Prefix : Prefixes(Run, Heroes))
	{
		const FString Whole = FString(Root()) + Prefix;
		for (int32 I = 0; I < Everything.Num(); ++I)
		{
			if (Taken[I] != 0 || !Everything[I].StartsWith(Whole) || IsOutsideRun(Everything[I])) { continue; }
			Taken[I] = 1;
			Out.Add(Everything[I]);
		}
	}
	return Out;
}

bool FBSPreloadRules::IsOutsideRun(const FString& Package) const
{
	for (const FString& Prefix : NotInRun)
	{
		if (Package.StartsWith(FString(Root()) + Prefix)) { return true; }
	}
	return false;
}
