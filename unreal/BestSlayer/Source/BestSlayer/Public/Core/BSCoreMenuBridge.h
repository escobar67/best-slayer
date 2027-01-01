#pragma once

#include "Core/BSProfileStore.h"
#include "Core/BSSettingsModel.h"
#include "UI/Menus/BSMenuEnd.h"
#include "UI/Menus/BSMenuHome.h"
#include "UI/Menus/BSMenuOptions.h"
#include <functional>

class UBSSettingsSubsystem;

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
	/**
	 * Base, avec les seules lignes que le joueur a bougées depuis Seen : ce qui a changé entre-temps ailleurs (Alt+Entrée,
	 * console) n'est pas défait par la copie que l'écran gardait.
	 */
	BESTSLAYER_API FBSGameSettings Merge(const FBSMenuSettings& Menu, const FBSMenuSettings& Seen, const FBSGameSettings& Base);

	/** Une ligne de la page des commandes. */
	struct FCommandLine
	{
		FString Action;
		FString Keys;
		FString Pad;
		/** Action des réglages que la ligne règle ; vide : ligne fixe, ou à plusieurs actions. */
		std::string Id{};
	};
	/** Commandes du joueur, dans l'ordre de la page ; déplacement et caméra tiennent en une ligne chacun. */
	BESTSLAYER_API TArray<FCommandLine> Commands(const FBSBindings& Keys, const FBSKeyLayout& Layout);
	/** HeroName : nom affiché d'un héros d'après son identifiant. */
	BESTSLAYER_API FBSMenuProfile ToMenu(const FBSProfileStore& Store, const std::function<FString(const std::string&)>& HeroName);
	/** Bilan de maîtrise de la partie finie, pour l'écran de fin ; bKnown faux si rien n'a été compté (Entraînement). */
	BESTSLAYER_API FBSMenuMasteryReport ToMenu(const FBSMetaReport& Report);
	/** Le même, avec les braises et les paliers du Foyer. */
	BESTSLAYER_API FBSMenuMasteryReport ToMenu(const FBSMetaReport& Report, const FBSSaveValue& HearthData);
	/** Foyer du profil ; bOn faux si le jeu n'a pas de foyer.json. */
	BESTSLAYER_API FBSMenuHearth Hearth(const FBSSaveValue& Profile, const FBSSaveValue& HearthData, const std::function<FString(const std::string&)>& HeroName = nullptr);
	BESTSLAYER_API FBSSaveValue LaunchToSave(const FBSMenuLaunch& Launch);
	BESTSLAYER_API FBSMenuLaunch LaunchFromSave(const FBSSaveValue& Saved);

	// --- Moteur (BSCoreMenuBridgeEngine.cpp) ----------------------------------------------------------------------------
	BESTSLAYER_API FBSMenuSettings LoadSettings();
	/** Caméra voulue par l'écran des options, avant même que ses choix soient écrits. */
	BESTSLAYER_API FBSLookScale LookOf(const FBSMenuSettings& Menu);
	/** Ce PC, vu par la page vidéo : fenêtres possibles, rayons, mesure et profils. */
	BESTSLAYER_API FBSMenuMachine MachineFor(const UBSSettingsSubsystem& Owner);
	/** Celles du moment. */
	BESTSLAYER_API TArray<FCommandLine> LoadCommands();
	/** Seen : la copie que l'écran avait avant ce changement (Merge). */
	BESTSLAYER_API void SaveSettings(const FBSMenuSettings& Settings, const FBSMenuSettings& Seen);
	BESTSLAYER_API FBSMenuProfile LoadProfile();
	/** Ne garde que la dernière partie choisie : les statistiques viennent des parties comptées. */
	BESTSLAYER_API void SaveProfile(const FBSMenuProfile& Profile);
	/** Réglages gardés par l'ancien écran des options (GameUserSettings.ini) ; faux s'il n'y en a pas. */
	BESTSLAYER_API bool ReadOldSettings(FBSGameSettings& InOut);
}
