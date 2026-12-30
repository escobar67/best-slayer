#include "Data/BSGameDataSubsystem.h"

#include "BestSlayer.h"
#include "Data/BSGameDataLoader.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"

FString UBSGameDataSubsystem::ResolveDataDirectory()
{
	FString Relative = TEXT("../../assets/data");
	if (GConfig)
	{
		GConfig->GetString(TEXT("/Script/BestSlayer.BSGameDataSettings"), TEXT("DataDirectory"), Relative, GEngineIni);
	}
	FString Absolute = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), Relative);
	FPaths::NormalizeDirectoryName(Absolute);
	return Absolute;
}

void UBSGameDataSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	const FString Dir = ResolveDataDirectory();
	TArray<FString> Errors;
	bLoaded = FBSGameDataLoader::LoadAll(Dir, Data, Errors);
	if (bLoaded)
	{
		UE_LOG(LogBestSlayer, Log, TEXT("Données lues dans %s : %d héros, %d ennemis, %d boss."),
			*Dir, Data.Heroes.Num(), Data.Enemies.Num(), Data.Bosses.Num());
	}
	for (const FString& Error : Errors)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("%s"), *Error);
	}
}
