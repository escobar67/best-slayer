#pragma once

#include "CoreMinimal.h"

class FJsonObject;

/**
 * Réglages propres à Unreal, posés par-dessus les JSON du jeu Godot (`assets/data/`), qui ne changent pas.
 * `Data/reglages/<même chemin>.json` ne contient que les clés changées ou ajoutées :
 *  - un objet se fond dans l'objet du même nom, clé par clé ;
 *  - toute autre valeur (nombre, texte, booléen, liste entière) remplace celle du jeu ;
 *  - `null` retire la clé ;
 *  - un objet posé sur une liste d'objets à « id » retouche chacun par son id : `"items": {"aimant_rouille": {"name": …}}`.
 *    Un id inconnu s'ajoute à la fin, `null` le retire.
 * Un comportement nouveau reste éteint tant que sa clé manque : sans réglages, le jeu est celui de Godot (tests comparés).
 * `-BSSansReglages` les coupe pour comparer en jeu ; FScopedOn les rend à un test qui les vérifie.
 */
namespace BSDataTuning
{
	/** Dossier absolu des réglages. */
	BESTSLAYER_API FString Directory();
	/** Fichier de réglages d'un JSON du jeu ; vide si le chemin n'est ni dans `assets/data` ni dans `assets/ui` (`reglages/ui/…`), ou si les réglages sont coupés. */
	BESTSLAYER_API FString FileFor(const FString& DataPath);
	/** Pose Tuning sur Base (règles ci-dessus). */
	BESTSLAYER_API void Merge(FJsonObject& Base, const FJsonObject& Tuning);

	/** Tant qu'il vit, les réglages s'appliquent même sous `-BSSansReglages` (fil du jeu, tests seulement). */
	struct BESTSLAYER_API FScopedOn
	{
		FScopedOn();
		~FScopedOn();
		FScopedOn(const FScopedOn&) = delete;
		FScopedOn& operator=(const FScopedOn&) = delete;
	};
}
