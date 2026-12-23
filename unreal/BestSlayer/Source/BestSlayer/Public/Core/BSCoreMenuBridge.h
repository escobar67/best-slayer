#pragma once

#include "Core/BSProfileStore.h"
#include "Core/BSSettingsModel.h"
#include "UI/Menus/BSMenuHome.h"
#include "UI/Menus/BSMenuOptions.h"
#include <functional>

/**
 * Passage entre les écrans des menus (FBSMenuSettings, FBSMenuProfile) et la sauvegarde. Les quatre fonctions du même nom de
 * BSMenuDataLoader n'ont plus qu'à appeler celles-ci (Core/README.md).
 */
namespace BSCoreMenuBridge
{
	// --- Logique pure ---------------------------------------------------------------------------------------------------
	BESTSLAYER_API FBSMenuSettings ToMenu(const FBSGameSettings& S);
	/** Base, avec ce que l'écran a changé ; ce qu'il ne montre pas (champ de vision, vibrations…) ne bouge pas. */
	BESTSLAYER_API FBSGameSettings FromMenu(const FBSMenuSettings& Menu, const FBSGameSettings& Base);
	/** HeroName : nom affiché d'un héros d'après son identifiant. */
	BESTSLAYER_API FBSMenuProfile ToMenu(const FBSProfileStore& Store, const std::function<FString(const std::string&)>& HeroName);
	BESTSLAYER_API FBSSaveValue LaunchToSave(const FBSMenuLaunch& Launch);
	BESTSLAYER_API FBSMenuLaunch LaunchFromSave(const FBSSaveValue& Saved);

	// --- Moteur (BSCoreMenuBridgeEngine.cpp) ----------------------------------------------------------------------------
	BESTSLAYER_API FBSMenuSettings LoadSettings();
	BESTSLAYER_API void SaveSettings(const FBSMenuSettings& Settings);
	BESTSLAYER_API FBSMenuProfile LoadProfile();
	/** Ne garde que la dernière partie choisie : les statistiques viennent des parties comptées. */
	BESTSLAYER_API void SaveProfile(const FBSMenuProfile& Profile);
	/** Réglages gardés par l'ancien écran des options (GameUserSettings.ini) ; faux s'il n'y en a pas. */
	BESTSLAYER_API bool ReadOldSettings(FBSGameSettings& InOut);
}
