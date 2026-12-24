#include "UI/Menus/BSMenuDataLoader.h"

#include "Core/BSCoreMenuBridge.h"
#include "Data/BSGameDataSubsystem.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Misc/FileHelper.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"

namespace BSMenuDataLoaderDetail
{
	/** credits.json > license_files : « res://assets/… » mène au dossier assets du jeu. */
	void LoadLicenses(const FString& Assets, FBSMenuFiles& Out, TArray<FString>& OutErrors)
	{
		const int32 N = Out.Credits.ArrayNum(TEXT("license_files"));
		for (int32 I = 0; I < N; ++I)
		{
			const FString Named = Out.Credits.TextOr(FBSFlatJson::Key(FBSFlatJson::Key(TEXT("license_files"), I), FString(TEXT("path"))), FString());
			const FString Path = FPaths::Combine(Assets, Named.Replace(TEXT("res://assets/"), TEXT("")));
			TArray<FString> Lines;
			if (!FFileHelper::LoadFileToStringArray(Lines, *Path))
			{
				OutErrors.Add(FString::Printf(TEXT("%s illisible"), *Path));
				Lines.Reset();
			}
			Out.LicenseTexts.Add(Lines);
		}
	}

	/** Relit chaque fichier d'équilibrage du manifeste : ceux qui ne se lisent pas seront nommés à l'accueil. */
	void CheckData(FBSMenuFiles& Out, TArray<FString>& OutErrors)
	{
		const FString Name = TEXT("data_manifest.json");
		FBSFlatJson Manifest;
		if (!BSFlatJsonLoader::LoadDataFile(Name, Manifest, OutErrors))
		{
			Out.Damaged.Add(Name);
			return;
		}
		Out.DataVersion = Manifest.IntOr(TEXT("data_version"), 0);
		for (const FBSFlatJson::FEntry& Entry : Manifest.Entries)
		{
			if (Entry.bIsNumber || !Entry.Key.StartsWith(TEXT("files.")) || Out.Damaged.Contains(Entry.Text)) { continue; }
			FBSFlatJson Read;
			if (!BSFlatJsonLoader::LoadDataFile(Entry.Text, Read, OutErrors) || !Read.Has(TEXT("schema_version"))) { Out.Damaged.Add(Entry.Text); }
		}
	}
}

bool BSMenuDataLoader::LoadFiles(FBSMenuFiles& Out, TArray<FString>& OutErrors)
{
	const FString Assets = FPaths::Combine(UBSGameDataSubsystem::ResolveDataDirectory(), TEXT(".."));
	const FString PoPath = FPaths::Combine(Assets, TEXT("i18n"), TEXT("fr.po"));
	bool bOk = FFileHelper::LoadFileToString(Out.Po, *PoPath);
	if (!bOk)
	{
		OutErrors.Add(FString::Printf(TEXT("%s illisible"), *PoPath));
	}
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("hud.json"), Out.Hud, OutErrors);
	BSMenuOptions::SetHudBounds(Out.Hud);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("arena_maps.json"), Out.Maps, OutErrors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("arena_waves.json"), Out.Waves, OutErrors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("meta.json"), Out.Meta, OutErrors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("loot_items.json"), Out.Items, OutErrors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("mutators.json"), Out.Mutators, OutErrors);
	const auto Side = [&](const FString& Path, const TCHAR* Name, FBSFlatJson& Into)
	{
		const bool bRead = BSFlatJsonLoader::LoadFile(Path, Into, OutErrors);
		if (!bRead) { Out.Damaged.Add(Name); }
		return bRead;
	};
	bOk &= Side(FPaths::Combine(Assets, TEXT("ui"), TEXT("maps"), TEXT("map_art.json")), TEXT("map_art.json"), Out.MapArt);
	bOk &= Side(FPaths::Combine(Assets, TEXT("ui"), TEXT("credits.json")), TEXT("credits.json"), Out.Credits);
	for (const FString& Id : BSMenuCatalog::HeroIds())
	{
		FBSFlatJson Hero;
		bOk &= BSFlatJsonLoader::LoadDataFile(FString::Printf(TEXT("heroes/%s.json"), *Id), Hero, OutErrors);
		Out.Heroes.Add(Hero);
	}
	BSMenuDataLoaderDetail::LoadLicenses(Assets, Out, OutErrors);
	// Une fois par lancement : la partie, le réseau et l'entraînement chargent aussi ce catalogue
	static FBSMenuFiles Checked;
	static bool bChecked = false;
	if (!bChecked) { BSMenuDataLoaderDetail::CheckData(Checked, OutErrors); bChecked = true; }
	Out.DataVersion = Checked.DataVersion;
	for (const FString& Name : Checked.Damaged)
	{
		if (!Out.Damaged.Contains(Name)) { Out.Damaged.Add(Name); }
	}
	(void)BSFlatJsonLoader::LoadDataFile(TEXT("alpha.json"), Out.Alpha, OutErrors); // absent : ni version ni bouton, rien d'autre
	Out.Year = FMath::Max(Out.Year, FDateTime::UtcNow().GetYear());
	return bOk;
}

FBSMenuSettings BSMenuDataLoader::LoadSettings() { return BSCoreMenuBridge::LoadSettings(); }

void BSMenuDataLoader::SaveSettings(const FBSMenuSettings& Settings) { BSCoreMenuBridge::SaveSettings(Settings, LoadSettings()); }

FBSMenuProfile BSMenuDataLoader::LoadProfile() { return BSCoreMenuBridge::LoadProfile(); }

void BSMenuDataLoader::SaveProfile(const FBSMenuProfile& Profile) { BSCoreMenuBridge::SaveProfile(Profile); }
