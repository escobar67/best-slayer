#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Progression/BSItemCatalog.h"
#include "Progression/BSProgressionNum.h"

/**
 * Lecture ordonnée des sections de `loot_items.json`, `forge.json` et `stats.json` aplatis (FBSFlatJson) : l'ordre des
 * données compte (tirages des Uniques et des enchantements). Privé à Items/.
 */
namespace BSItemsJson
{
	/** Découpe la clé après « Section. » au point suivant : « a.b.c » dans « a » → Child « b », Rest « c ». */
	inline bool Child(const FString& Key, const FString& Section, FString& OutChild, FString& OutRest)
	{
		const int32 From = Section.Len() + 1;
		if (Key.Len() <= From || !Key.StartsWith(Section) || (*Key)[Section.Len()] != TEXT('.'))
		{
			return false;
		}
		const TCHAR* Chars = *Key;
		int32 Dot = From;
		while (Dot < Key.Len() && Chars[Dot] != TEXT('.')) { ++Dot; }
		OutChild = Key.Mid(From, Dot - From);
		OutRest = Dot < Key.Len() ? Key.Mid(Dot + 1, Key.Len() - Dot - 1) : FString();
		return true;
	}

	/** Noms des objets directement sous Section, dans l'ordre du fichier, sans doublon. */
	inline TArray<FString> Children(const FBSFlatJson& Json, const FString& Section)
	{
		TArray<FString> Out;
		FString Name;
		FString Rest;
		for (const FBSFlatJson::FEntry& E : Json.Entries)
		{
			if (Child(E.Key, Section, Name, Rest) && !Out.Contains(Name)) { Out.Add(Name); }
		}
		return Out;
	}

	/** Paires clé → nombre directement sous Section, dans l'ordre du fichier, en double exact. */
	inline TArray<FBSItemStat> Numbers(const FBSFlatJson& Json, const FString& Section)
	{
		TArray<FBSItemStat> Out;
		FString Name;
		FString Rest;
		for (const FBSFlatJson::FEntry& E : Json.Entries)
		{
			if (E.bIsNumber && Child(E.Key, Section, Name, Rest) && Rest.IsEmpty())
			{
				FBSItemStat S;
				S.Key = Name;
				S.Value = BSProgressionNum::Exact(E.Number);
				Out.Add(S);
			}
		}
		return Out;
	}

	/** Nombre obligatoire, en double exact ; 0 et une erreur nommée s'il manque. */
	inline double Num(const FBSFlatJson& Json, const FString& File, const FString& Key, TArray<FString>& Errors)
	{
		float V = 0.f;
		if (!Json.Number(Key, V))
		{
			Errors.Add(File + TEXT(" > ") + Key + TEXT(" : nombre manquant"));
		}
		return BSProgressionNum::Exact(V);
	}

	inline int32 Int(const FBSFlatJson& Json, const FString& File, const FString& Key, TArray<FString>& Errors)
	{
		return BSProgressionNum::Round(Num(Json, File, Key, Errors));
	}

	/** Liste de textes obligatoire. */
	inline TArray<FString> Texts(const FBSFlatJson& Json, const FString& File, const FString& Key, TArray<FString>& Errors)
	{
		TArray<FString> Out = Json.Texts(Key);
		if (Out.IsEmpty())
		{
			Errors.Add(File + TEXT(" > ") + Key + TEXT(" : liste vide ou absente"));
		}
		return Out;
	}

	inline const FBSItemStat* FindStat(const TArray<FBSItemStat>& List, const FString& Key)
	{
		for (const FBSItemStat& S : List)
		{
			if (S.Key == Key) { return &S; }
		}
		return nullptr;
	}

	inline double ValueOr(const TArray<FBSItemStat>& List, const FString& Key, double Default)
	{
		const FBSItemStat* S = FindStat(List, Key);
		return S ? S->Value : Default;
	}
}
