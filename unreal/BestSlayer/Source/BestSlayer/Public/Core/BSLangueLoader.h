#pragma once

#include "CoreMinimal.h"

/**
 * Lit les textes du jeu sur le disque, une fois, et change la langue affichée.
 *
 * - `assets/i18n/fr.po` et `en.po` : communs avec le jeu Godot, jamais retouchés ici.
 * - `Data/reglages/i18n/fr/` et `en/` (tous les .po) : ce que la version Unreal ajoute ou corrige, lu par-dessus, dans l'ordre des noms.
 *
 * Mode d'emploi pour ajouter un texte : Data/reglages/i18n/README.md.
 */
namespace BSLangueLoader
{
	/** fr.po suivi de ses ajouts : ce que FBSMenuTexts::ParsePo attend. Vide si fr.po manque. */
	BESTSLAYER_API FString French();
	/**
	 * Langue du PC (« fr-FR ») : celle des menus de Windows. Le format régional (dates, nombres) ne sert que si elle manque :
	 * un Windows anglais réglé sur la France démarre donc en anglais.
	 */
	BESTSLAYER_API FString OfThisPc();
	/** Affiche le jeu en « fr » ou « en » ; lit les tables au premier appel. */
	BESTSLAYER_API void Apply(const FString& Language);
}
