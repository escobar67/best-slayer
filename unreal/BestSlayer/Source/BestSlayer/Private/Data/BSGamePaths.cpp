#include "Data/BSGamePaths.h"

#include "HAL/PlatformProperties.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace BSGamePathsDetail
{
	/** Racine du dépôt vue du projet : le dossier de `DataDirectory` (DefaultEngine.ini), sans son « data » final. */
	FString EditorAssets()
	{
		FString Relative = TEXT("../../assets/data");
		if (GConfig)
		{
			GConfig->GetString(TEXT("/Script/BestSlayer.BSGameDataSettings"), TEXT("DataDirectory"), Relative, GEngineIni);
		}
		// ProjectDir est souvent relatif au moteur (« ../../../Documents/… ») : absolu d'abord. Sinon le chemin rendu garde ses « ../ »,
		// aucun fichier ne se reconnaît dans le dossier des données et Data/reglages n'est jamais posé (vu sur le PC, 30/12)
		FString Data = FPaths::ConvertRelativePathToFull(FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()), Relative);
		FPaths::NormalizeDirectoryName(Data);
		return FPaths::GetPath(Data);
	}

	FString Join(const FString& Root, const FString& Relative)
	{
		FString Full = Root / Relative;
		FPaths::NormalizeFilename(Full);
		return Full;
	}
}

bool BSGamePaths::IsBundled()
{
	static const bool bBundled = FPlatformProperties::RequiresCookedData() || FParse::Param(FCommandLine::Get(), TEXT("BSEmbarque"));
	return bBundled;
}

FString BSGamePaths::BundleDir()
{
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / Bundle);
}

FString BSGamePaths::Asset(const FString& Relative)
{
	return BSGamePathsDetail::Join(IsBundled() ? BundleDir() / TEXT("assets") : BSGamePathsDetail::EditorAssets(), Relative);
}

FString BSGamePaths::Project(const FString& Relative)
{
	return BSGamePathsDetail::Join(IsBundled() ? BundleDir() / TEXT("projet") : FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()), Relative);
}

FString BSGamePaths::UiImage(const FString& Relative)
{
	const FString Outside = TEXT("../../unreal/BestSlayer/");
	return Relative.StartsWith(Outside) ? Project(Relative.RightChop(Outside.Len())) : Asset(FString(TEXT("ui/")) + Relative);
}
