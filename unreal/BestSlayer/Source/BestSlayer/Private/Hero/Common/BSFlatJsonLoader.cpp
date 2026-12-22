#include "Hero/Common/BSFlatJsonLoader.h"

#include "Data/BSGameDataLoader.h"
#include "Data/BSGameDataSubsystem.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

namespace
{
	void FlattenValue(const FString& Key, const TSharedPtr<FJsonValue>& Value, FBSFlatJson& Out);

	void FlattenObject(const FString& Prefix, const TSharedPtr<FJsonObject>& Object, FBSFlatJson& Out)
	{
		if (!Object.IsValid())
		{
			return;
		}
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Object->Values)
		{
			if (Pair.Key.StartsWith(TEXT("_")))
			{
				continue;
			}
			FlattenValue(FBSFlatJson::Key(Prefix, Pair.Key), Pair.Value, Out);
		}
	}

	void FlattenValue(const FString& Key, const TSharedPtr<FJsonValue>& Value, FBSFlatJson& Out)
	{
		if (!Value.IsValid())
		{
			return;
		}
		switch (Value->Type)
		{
		case EJson::Number:
			Out.AddNumber(Key, static_cast<float>(Value->AsNumber()));
			break;
		case EJson::Boolean:
			Out.AddNumber(Key, Value->AsBool() ? 1.f : 0.f);
			break;
		case EJson::String:
			Out.AddText(Key, Value->AsString());
			break;
		case EJson::Object:
			FlattenObject(Key, Value->AsObject(), Out);
			break;
		case EJson::Array:
		{
			const TArray<TSharedPtr<FJsonValue>>& Items = Value->AsArray();
			for (int32 i = 0; i < Items.Num(); ++i)
			{
				FlattenValue(FBSFlatJson::Key(Key, i), Items[i], Out);
			}
			break;
		}
		default:
			break;
		}
	}
}

void BSFlatJsonLoader::Flatten(const TSharedPtr<FJsonObject>& Root, FBSFlatJson& Out)
{
	FlattenObject(FString(), Root, Out);
}

bool BSFlatJsonLoader::LoadFile(const FString& Path, FBSFlatJson& Out, TArray<FString>& OutErrors)
{
	const TSharedPtr<FJsonObject> Root = FBSGameDataLoader::ReadJsonFile(Path, OutErrors);
	if (!Root.IsValid())
	{
		return false;
	}
	Flatten(Root, Out);
	return true;
}

bool BSFlatJsonLoader::LoadDataFile(const FString& Relative, FBSFlatJson& Out, TArray<FString>& OutErrors)
{
	return LoadFile(UBSGameDataSubsystem::ResolveDataDirectory() / Relative, Out, OutErrors);
}
