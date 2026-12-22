#pragma once

#include "CoreMinimal.h"
#include "Data/BSGameDataTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BSGameDataSubsystem.generated.h"

/**
 * Donne au jeu les données d'équilibrage lues au lancement dans les JSON du jeu Godot.
 * Le dossier vient de `DefaultEngine.ini > [/Script/BestSlayer.BSGameDataSettings] DataDirectory`
 * (relatif au dossier du projet Unreal).
 */
UCLASS()
class BESTSLAYER_API UBSGameDataSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Dossier absolu des JSON d'équilibrage. */
	static FString ResolveDataDirectory();

	const FBSGameData& GetData() const { return Data; }

	/** Héros par son id (`fantassin`) ; nullptr s'il n'est pas dans la partie courte. */
	const FBSHeroData* FindHero(FName Id) const { return Data.Heroes.Find(Id); }
	const FBSEnemyData* FindEnemy(FName Id) const { return Data.Enemies.Find(Id); }
	const FBSBossData* FindBoss(FName Id) const { return Data.Bosses.Find(Id); }

	/** Faux si un JSON manquait ou était incomplet au lancement (voir le journal LogBestSlayer). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Données")
	bool IsLoaded() const { return bLoaded; }

private:
	UPROPERTY()
	FBSGameData Data;

	bool bLoaded = false;
};
