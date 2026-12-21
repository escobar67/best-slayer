#pragma once

#include "CoreMinimal.h"
#include "Data/BSGameDataTypes.h"

class FJsonObject;

/**
 * Lit les JSON d'équilibrage de Best Slayer (les fichiers du jeu Godot, `assets/data/`) et remplit FBSGameData.
 * Sans état : le dossier est passé en paramètre, ce qui rend la lecture testable sans le jeu.
 */
class BESTSLAYER_API FBSGameDataLoader
{
public:
	/** Héros, ennemis et boss repris dans la mini-version. */
	static const TArray<FName>& SliceHeroes();
	static const TArray<FName>& SliceEnemies();
	static const TArray<FName>& SliceBosses();

	/**
	 * Lit tout le contenu de la mini-version depuis DataDir.
	 * @return true si tout a été lu ; sinon OutErrors dit quel fichier ou quelle clé manque.
	 */
	static bool LoadAll(const FString& DataDir, FBSGameData& OutData, TArray<FString>& OutErrors);

	/** Ouvre un fichier JSON ; nullptr (et une erreur) s'il manque ou ne se lit pas. */
	static TSharedPtr<FJsonObject> ReadJsonFile(const FString& Path, TArray<FString>& OutErrors);

	/** Lecteurs par fichier, exposés pour les tests. */
	static bool ParseHero(const TSharedPtr<FJsonObject>& Json, FBSHeroData& Out, TArray<FString>& OutErrors);
	static bool ParseEnemy(FName Id, const TSharedPtr<FJsonObject>& Json, FBSEnemyData& Out, TArray<FString>& OutErrors);
	static bool ParseEnemyAI(const TSharedPtr<FJsonObject>& EnemiesJson, FBSEnemyAIData& Out, TArray<FString>& OutErrors);
	static bool ParseBossCommon(const TSharedPtr<FJsonObject>& BossesJson, FBSBossCommonData& Out, TArray<FString>& OutErrors);
	static bool ParseBoss(FName Id, const TSharedPtr<FJsonObject>& Json, FBSBossData& Out, TArray<FString>& OutErrors);
	static bool ParseCamera(const TSharedPtr<FJsonObject>& Json, FBSCameraData& Out, TArray<FString>& OutErrors);
	static bool ParseFeedback(const TSharedPtr<FJsonObject>& Json, FBSFeedbackData& Out, TArray<FString>& OutErrors);
};
