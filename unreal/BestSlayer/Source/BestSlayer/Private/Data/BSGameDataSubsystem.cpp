#include "Data/BSGameDataSubsystem.h"

#include "BestSlayer.h"
#include "Data/BSDataTuning.h"
#include "Data/BSGameDataLoader.h"
#include "Data/BSGamePaths.h"
#include "Misc/Paths.h"

FString UBSGameDataSubsystem::ResolveDataDirectory()
{
	return BSGamePaths::Asset(TEXT("data"));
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
	const FString Tuning = BSDataTuning::FileFor(Dir / TEXT("bosses.json"));
	if (Tuning.IsEmpty()) { UE_LOG(LogBestSlayer, Log, TEXT("Réglages d'Unreal coupés : valeurs du jeu Godot")); }
	else if (FPaths::FileExists(Tuning)) { UE_LOG(LogBestSlayer, Log, TEXT("Réglages d'Unreal posés depuis %s"), *BSDataTuning::Directory()); }
	else { UE_LOG(LogBestSlayer, Error, TEXT("Réglages d'Unreal introuvables : %s"), *Tuning); }
}
