#pragma once

#include "CoreMinimal.h"

/**
 * Correspondance entre les chemins Godot des JSON (`res://assets/...`) et les assets importés dans Unreal.
 * Règle : `res://assets/<dossier>/<nom>.<ext>` → `/Game/BestSlayer/<Dossier>/<nom>.<nom>`
 * (le dossier de premier niveau prend une majuscule, le reste du chemin est gardé tel quel).
 * Exemple : `res://assets/models/bosses/bos_contremaitre_robot.glb`
 *        → `/Game/BestSlayer/Models/bosses/bos_contremaitre_robot.bos_contremaitre_robot`.
 */
namespace BSAssetPaths
{
	/** Chemin d'objet Unreal pour un chemin `res://` ; chaîne vide si le chemin n'est pas sous `res://assets/`. */
	BESTSLAYER_API FString GodotToUnreal(const FString& GodotPath);
	/** Accessoire en StaticMesh (models.json, kind « static ») : import_models.py le range dans un dossier à son nom, SM_<nom>. */
	BESTSLAYER_API FString PropMesh(const FString& GodotPath);
}
