#include "Core/BSLangueLoader.h"

#include "BestSlayer.h"
#include "Core/BSLangue.h"
#include "Data/BSGamePaths.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/FileHelper.h"

namespace BSLangueLoaderDetail
{
	/** Fichier commun puis ajouts de cette version, bout à bout : la dernière phrase lue l'emporte. */
	FString ReadAll(const FString& Common, const FString& Folder)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Common))
		{
			UE_LOG(LogBestSlayer, Error, TEXT("Textes : %s illisible"), *Common);
			return FString();
		}
		TArray<FString> Names;
		IFileManager::Get().FindFiles(Names, *(Folder / TEXT("*.po")), true, false);
		Names.Sort();
		for (const FString& Name : Names)
		{
			FString More;
			if (FFileHelper::LoadFileToString(More, *(Folder / Name))) { Text += TEXT("\n\n") + More; }
			else { UE_LOG(LogBestSlayer, Error, TEXT("Textes : %s illisible"), *(Folder / Name)); }
		}
		return Text;
	}
}

FString BSLangueLoader::French()
{
	return BSLangueLoaderDetail::ReadAll(BSGamePaths::Asset(TEXT("i18n/fr.po")), BSGamePaths::Project(TEXT("Data/reglages/i18n/fr")));
}

FString BSLangueLoader::OfThisPc()
{
	const FString Menus = FPlatformMisc::GetDefaultLanguage();
	return Menus.IsEmpty() ? FPlatformMisc::GetDefaultLocale() : Menus;
}

void BSLangueLoader::Apply(const FString& Language)
{
	BSLangue::FState& State = BSLangue::State();
	if (!State.bPacks)
	{
		// Les deux langues restent en mémoire : le changement se fait en une image, partie en cours comprise
		State.bPacks = true;
		const int32 Count = BSLangue::LoadEnglish(BSLangueLoaderDetail::ReadAll(BSGamePaths::Asset(TEXT("i18n/en.po")), BSGamePaths::Project(TEXT("Data/reglages/i18n/en"))));
		UE_LOG(LogBestSlayer, Log, TEXT("Textes : %d phrases anglaises"), Count);
	}
	BSLangue::Set(Language == TEXT("en") ? EBSLangue::En : EBSLangue::Fr);
}
