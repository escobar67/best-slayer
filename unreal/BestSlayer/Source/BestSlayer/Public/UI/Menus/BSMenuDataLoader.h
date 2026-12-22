#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuHome.h"
#include "UI/Menus/BSMenuOptions.h"

/** Lecture moteur des fichiers des menus et des réglages du joueur. */
namespace BSMenuDataLoader
{
	/** assets/i18n/fr.po, les JSON d'assets/data, assets/ui/maps/map_art.json, assets/ui/credits.json. Faux si un fichier manque. */
	BESTSLAYER_API bool LoadFiles(FBSMenuFiles& Out, TArray<FString>& OutErrors);
	/** Réglages et profil gardés dans GameUserSettings.ini (sections BestSlayer.Menus et BestSlayer.Profil). */
	BESTSLAYER_API FBSMenuSettings LoadSettings();
	BESTSLAYER_API void SaveSettings(const FBSMenuSettings& Settings);
	BESTSLAYER_API FBSMenuProfile LoadProfile();
	BESTSLAYER_API void SaveProfile(const FBSMenuProfile& Profile);
}
