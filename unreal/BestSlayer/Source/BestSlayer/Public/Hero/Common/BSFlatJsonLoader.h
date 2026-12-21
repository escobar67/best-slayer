#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"

class FJsonObject;

/**
 * Lecture moteur des JSON du jeu en FBSFlatJson (règle d'aplatissement décrite dans BSFlatJson.h). Côté cloud, le même
 * aplatissement est fait par `unreal/tools/cloud-tests/modules/heros_commun.fixture.sh` : les deux doivent rester
 * identiques (clés à points, listes indexées depuis 0, booléens 1/0, clés « _ » ignorées).
 */
namespace BSFlatJsonLoader
{
	/** Aplatit un objet JSON déjà lu. */
	BESTSLAYER_API void Flatten(const TSharedPtr<FJsonObject>& Root, FBSFlatJson& Out);
	/** Lit et aplatit un fichier ; faux (et une erreur nommée) s'il manque ou ne se lit pas. */
	BESTSLAYER_API bool LoadFile(const FString& Path, FBSFlatJson& Out, TArray<FString>& OutErrors);
	/** `<dossier des données>/<Relative>` (UBSGameDataSubsystem::ResolveDataDirectory), ex. « heroes/severe.json ». */
	BESTSLAYER_API bool LoadDataFile(const FString& Relative, FBSFlatJson& Out, TArray<FString>& OutErrors);
}
