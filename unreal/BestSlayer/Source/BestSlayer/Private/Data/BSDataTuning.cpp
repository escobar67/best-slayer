#include "Data/BSDataTuning.h"

#include "Data/BSGameDataSubsystem.h"
#include "Data/BSGamePaths.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

FString BSDataTuning::Directory()
{
	return BSGamePaths::Project(TEXT("Data/reglages"));
}

FString BSDataTuning::FileFor(const FString& DataPath)
{
	if (FParse::Param(FCommandLine::Get(), TEXT("BSSansReglages")))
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
		Base.SetField(Key, Value);
	}
}
