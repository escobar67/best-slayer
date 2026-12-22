#include "Data/BSAssetPaths.h"

#include "Misc/Paths.h"

FString BSAssetPaths::GodotToUnreal(const FString& GodotPath)
{
	static const FString Prefix = TEXT("res://assets/");
	if (!GodotPath.StartsWith(Prefix, ESearchCase::CaseSensitive))
	{
		return FString();
	}

	FString Rest = GodotPath.RightChop(Prefix.Len());
	Rest = FPaths::GetPath(Rest) / FPaths::GetBaseFilename(Rest);
	if (Rest.IsEmpty() || Rest.StartsWith(TEXT("/")))
	{
		return FString();
	}

	// Premier dossier en majuscule : models → Models, audio → Audio.
	Rest[0] = FChar::ToUpper(Rest[0]);
	const FString AssetName = FPaths::GetCleanFilename(Rest);
	return FString::Printf(TEXT("/Game/BestSlayer/%s.%s"), *Rest, *AssetName);
}

FString BSAssetPaths::PropMesh(const FString& GodotPath)
{
	const FString Whole = GodotToUnreal(GodotPath);
	int32 Dot = INDEX_NONE;
	if (!Whole.FindLastChar(TEXT('.'), Dot))
	{
		return FString();
	}
	const FString Name = Whole.RightChop(Dot + 1);
	return FString::Printf(TEXT("%s/SM_%s.SM_%s"), *Whole.Left(Dot), *Name, *Name);
}
