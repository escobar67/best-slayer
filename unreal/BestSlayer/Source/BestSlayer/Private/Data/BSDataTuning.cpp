#include "Data/BSDataTuning.h"

#include "Data/BSGameDataSubsystem.h"
#include "Data/BSGamePaths.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace BSDataTuningDetail
{
	int32 ForcedOn = 0;
}

BSDataTuning::FScopedOn::FScopedOn() { ++BSDataTuningDetail::ForcedOn; }

BSDataTuning::FScopedOn::~FScopedOn() { --BSDataTuningDetail::ForcedOn; }

FString BSDataTuning::Directory()
{
	return BSGamePaths::Project(TEXT("Data/reglages"));
}

FString BSDataTuning::FileFor(const FString& DataPath)
{
	if (BSDataTuningDetail::ForcedOn == 0 && FParse::Param(FCommandLine::Get(), TEXT("BSSansReglages")))
	{
		return FString();
	}
	const FString Root = UBSGameDataSubsystem::ResolveDataDirectory() + TEXT("/");
	FString Full = FPaths::ConvertRelativePathToFull(DataPath);
	FPaths::NormalizeFilename(Full);
	if (Full.StartsWith(Root)) { return Directory() / Full.RightChop(Root.Len()); }
	// Listes d'images d'assets/ui : mêmes règles, dans reglages/ui
	const FString Ui = BSGamePaths::Asset(TEXT("ui")) + TEXT("/");
	return Full.StartsWith(Ui) ? Directory() / TEXT("ui") / Full.RightChop(Ui.Len()) : FString();
}

namespace BSDataTuningDetail
{
	/** Retouche une liste d'objets par leur « id » ; un id inconnu s'ajoute à la fin, `null` retire. */
	TArray<TSharedPtr<FJsonValue>> MergeById(const TArray<TSharedPtr<FJsonValue>>& List, const FJsonObject& Changes)
	{
		TArray<TSharedPtr<FJsonValue>> Out = List;
		for (const auto& Entry : Changes.Values)
		{
			const FString Id(Entry.Key);
			if (Id.StartsWith(TEXT("_"))) { continue; }
			const int32 At = Out.IndexOfByPredicate([&Id](const TSharedPtr<FJsonValue>& One)
			{
				const TSharedPtr<FJsonObject>* Row = nullptr;
				FString Name;
				return One.IsValid() && One->TryGetObject(Row) && Row && Row->IsValid() && (*Row)->TryGetStringField(TEXT("id"), Name) && Name == Id;
			});
			const TSharedPtr<FJsonValue>& Change = Entry.Value;
			if (!Change.IsValid() || Change->IsNull())
			{
				if (At != INDEX_NONE) { Out.RemoveAt(At); }
				continue;
			}
			if (Change->Type != EJson::Object) { continue; }
			const TSharedPtr<FJsonObject> Row = At != INDEX_NONE ? Out[At]->AsObject() : MakeShared<FJsonObject>();
			if (At == INDEX_NONE)
			{
				Row->SetStringField(TEXT("id"), Id);
				Out.Add(MakeShared<FJsonValueObject>(Row));
			}
			BSDataTuning::Merge(*Row, *Change->AsObject());
		}
		return Out;
	}
}

void BSDataTuning::Merge(FJsonObject& Base, const FJsonObject& Tuning)
{
	for (const auto& Entry : Tuning.Values)
	{
		const FString Key(Entry.Key);
		const TSharedPtr<FJsonValue>& Value = Entry.Value;
		if (!Value.IsValid() || Value->IsNull())
		{
			Base.RemoveField(Key);
			continue;
		}
		const TSharedPtr<FJsonObject>* Into = nullptr;
		if (Value->Type == EJson::Object && Base.TryGetObjectField(Key, Into) && Into && Into->IsValid())
		{
			Merge(**Into, *Value->AsObject());
			continue;
		}
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (Value->Type == EJson::Object && Base.TryGetArrayField(Key, List) && List)
		{
			Base.SetArrayField(Key, BSDataTuningDetail::MergeById(*List, *Value->AsObject()));
			continue;
		}
		Base.SetField(Key, Value);
	}
}
