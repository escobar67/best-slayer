#pragma once

#include "CoreMinimal.h"
#include "Arena/BSDecorCells.h"

class UStaticMesh;

/**
 * Morceaux de décor fabriqués une fois dans l'éditeur, en maillages Nanite (build_cour.py), et relus au lancement. Nanite réduit
 * la pierre lointaine sans saut visible, et Lumen y fait rebondir la lumière. Le nom du maillage est son empreinte
 * (BSDecorCells::Key) : sans maillage à ce nom, le morceau se construit au lancement, comme avant.
 */
namespace BSDecorNanite
{
	/** Faux avec bs.Arena.Nanite 0 : tout se construit au lancement, pour comparer. */
	bool IsEnabled();
	/** Nom de paquet du morceau dans Folder (« /Game/… »). */
	FString PackageOf(const FString& Folder, const FString& Key);
	/** Maillage de cette empreinte, ou nul. */
	UStaticMesh* Find(const FString& Folder, const FString& Key);
	/** Fabrique le maillage, sans Nanite ni enregistrement (le script s'en charge). Éditeur seulement ; nul ailleurs. */
	UStaticMesh* Make(const FString& Folder, const FString& Key, const TArray<FBSDecorMeshPart>& Parts);
}
