#pragma once

#include "CoreMinimal.h"

/**
 * Seul endroit qui sait où sont les fichiers lus tels quels (données, textes, images d'interface, polices, repères de clips).
 *
 * - Éditeur : à leur place dans le dépôt (`assets/` à la racine, `Data/`, `Fonts/` et `SourceArt/` à côté du .uproject).
 * - Jeu empaqueté : `Content/Embarque/assets/…` et `Content/Embarque/projet/…`, remplis par unreal/tools/embarquer.py
 *   d'après unreal/tools/embarque.json. `-BSEmbarque` fait lire ce dossier dans l'éditeur, pour l'essayer sans empaqueter.
 *
 * Aucun autre fichier du jeu n'écrit `ProjectDir()` ni ne remonte (`..`) depuis le dossier des données : le contrôle
 * unreal/tools/check_embarque.py le refuse, comme il refuse un chemin lu que la liste n'embarque pas.
 */
namespace BSGamePaths
{
	/** Dossier embarqué, relatif à Content/. DefaultGame.ini et embarque.json portent le même nom. */
	inline constexpr const TCHAR* Bundle = TEXT("Embarque");
	inline constexpr const TCHAR* Manifest = TEXT("embarque_manifeste.json");

	/** Vrai dans un jeu empaqueté, ou dans l'éditeur avec -BSEmbarque. */
	BESTSLAYER_API bool IsBundled();
	/** Chemin absolu du dossier embarqué. */
	BESTSLAYER_API FString BundleDir();
	/** `assets/<Relative>` du dépôt (« ui/v3/cadre.png », « data/cards.json »), en chemin absolu. */
	BESTSLAYER_API FString Asset(const FString& Relative);
	/** `unreal/BestSlayer/<Relative>` (« Data/coop.json », « Fonts/… », « SourceArt/….clips.json »), en chemin absolu. */
	BESTSLAYER_API FString Project(const FString& Relative);
	/** Image d'écran relative à `assets/ui` ; « ../../unreal/BestSlayer/… » (planches de la forge) mène au projet. */
	BESTSLAYER_API FString UiImage(const FString& Relative);
}
