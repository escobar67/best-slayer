#include "UI/Menus/BSMenuDataLoader.h"

#include "Core/BSCoreMenuBridge.h"
#include "Data/BSGameDataSubsystem.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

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
	bOk &= BSFlatJsonLoader::LoadFile(FPaths::Combine(Assets, TEXT("ui"), TEXT("maps"), TEXT("map_art.json")), Out.MapArt, OutErrors);
	bOk &= BSFlatJsonLoader::LoadFile(FPaths::Combine(Assets, TEXT("ui"), TEXT("credits.json")), Out.Credits, OutErrors);
	for (const FString& Id : BSMenuCatalog::HeroIds())
	{
		FBSFlatJson Hero;
		bOk &= BSFlatJsonLoader::LoadDataFile(FString::Printf(TEXT("heroes/%s.json"), *Id), Hero, OutErrors);
		Out.Heroes.Add(Hero);
	}
	return bOk;
}

FBSMenuSettings BSMenuDataLoader::LoadSettings() { return BSCoreMenuBridge::LoadSettings(); }

void BSMenuDataLoader::SaveSettings(const FBSMenuSettings& Settings) { BSCoreMenuBridge::SaveSettings(Settings, LoadSettings()); }

FBSMenuProfile BSMenuDataLoader::LoadProfile() { return BSCoreMenuBridge::LoadProfile(); }

void BSMenuDataLoader::SaveProfile(const FBSMenuProfile& Profile) { BSCoreMenuBridge::SaveProfile(Profile); }
