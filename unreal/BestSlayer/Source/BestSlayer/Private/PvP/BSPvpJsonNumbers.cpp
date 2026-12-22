#include "PvP/BSPvpJsonNumbers.h"

#include "Data/BSGameDataLoader.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/Paths.h"

namespace BSPvpJsonNumbersImpl
{
	/** Valeur au chemin à points Key (objets et listes), ou nullptr. */
	TSharedPtr<FJsonValue> Resolve(const TSharedPtr<FJsonObject>& Root, const FString& Key)
	{
		if (!Root.IsValid())
		{
			return nullptr;
		}
		TSharedPtr<FJsonValue> Current = MakeShared<FJsonValueObject>(Root);
		if (Key.IsEmpty())
		{
			return Current;
		}
		TArray<FString> Parts;
		Key.ParseIntoArray(Parts, TEXT("."), true);
		for (const FString& Part : Parts)
		{
			if (!Current.IsValid())
			{
				return nullptr;
			}
			if (Current->Type == EJson::Object)
			{
				Current = Current->AsObject()->TryGetField(Part);
			}
			else if (Current->Type == EJson::Array && Part.IsNumeric())
			{
				const TArray<TSharedPtr<FJsonValue>>& List = Current->AsArray();
				const int32 Index = FCString::Atoi(*Part);
				Current = List.IsValidIndex(Index) ? List[Index] : nullptr;
			}
			else
			{
				return nullptr;
			}
		}
		return Current;
	}
}

FBSPvpJsonNumbers FBSPvpJsonNumbers::FromFile(const FString& Path, TArray<FString>& OutErrors)
{
	return FBSPvpJsonNumbers(FBSGameDataLoader::ReadJsonFile(Path, OutErrors));
}

bool FBSPvpJsonNumbers::Number(const FString& Key, double& Out) const
{
	const TSharedPtr<FJsonValue> Value = BSPvpJsonNumbersImpl::Resolve(Root, Key);
	if (!Value.IsValid())
	{
		return false;
	}
	if (Value->Type == EJson::Number)
	{
		Out = Value->AsNumber();
		return true;
	}
	if (Value->Type == EJson::Boolean)
	{
		Out = Value->AsBool() ? 1.0 : 0.0;
		return true;
	}
	return false;
}

bool FBSPvpJsonNumbers::Text(const FString& Key, FString& Out) const
{
	const TSharedPtr<FJsonValue> Value = BSPvpJsonNumbersImpl::Resolve(Root, Key);
	if (!Value.IsValid() || Value->Type != EJson::String)
	{
		return false;
	}
	Out = Value->AsString();
	return true;
}

TArray<FString> FBSPvpJsonNumbers::Children(const FString& Prefix) const
{
	TArray<FString> Out;
	const TSharedPtr<FJsonValue> Value = BSPvpJsonNumbersImpl::Resolve(Root, Prefix);
	if (!Value.IsValid())
	{
		return Out;
	}
	if (Value->Type == EJson::Object)
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Value->AsObject()->Values)
		{
			if (!Pair.Key.StartsWith(TEXT("_")))
			{
				Out.Add(Pair.Key);
			}
		}
	}
	else if (Value->Type == EJson::Array)
	{
		const int32 Count = Value->AsArray().Num();
		for (int32 I = 0; I < Count; ++I)
		{
			Out.Add(FString::FromInt(I));
		}
	}
	return Out;
}

bool BSPvpData::Load(const FString& DataDir, FBSPvpData& Out, TArray<FString>& OutErrors)
{
	const FBSPvpJsonNumbers Pvp = FBSPvpJsonNumbers::FromFile(DataDir / TEXT("pvp.json"), OutErrors);
	const FBSPvpJsonNumbers Arena = FBSPvpJsonNumbers::FromFile(DataDir / TEXT("arena_debordement.json"), OutErrors);
	const FBSPvpJsonNumbers Waves = FBSPvpJsonNumbers::FromFile(DataDir / TEXT("arena_waves.json"), OutErrors);
	if (!Pvp.IsValid() || !Arena.IsValid() || !Waves.IsValid())
	{
		return false;
	}
	Out.Debordement = BSPvpConfig::LoadDebordement(Pvp, Arena);
	Out.Economy = BSPvpConfig::LoadEconomy(Pvp, Waves);
	Out.Combat = BSPvpConfig::LoadCombat(Pvp);
	double Half = Out.Half;
	Arena.Number(TEXT("half"), Half);
	Out.Half = static_cast<float>(Half);
	return true;
}
