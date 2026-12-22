#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "BSMatchGameMode.generated.h"

class ABSArenaActor;
class ABSMatchDirector;

/**
 * Mode de jeu d'une partie complète : héros et boss au choix, vagues, événements, Faille, progression. Il vit à côté de
 * ABSGameMode (mini-version), qui ne change pas. Pour le lancer sur une carte :
 *   L_Fonderie?game=/Script/BestSlayer.BSMatchGameMode -BSHero=severe -BSBoss=crapaud -BSMode=complete -BSSeed=12
 * Héros : fantassin, severe, demain_9, breche. Boss final : contremaitre, crapaud, recycleur (sinon celui du mode).
 * Mode : tranche ou complete. Options acceptées aussi dans l'adresse de la carte (?BSHero=severe).
 */
UCLASS()
class BESTSLAYER_API ABSMatchGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABSMatchGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
	virtual void StartPlay() override;

	UFUNCTION(BlueprintPure, Category = "Best Slayer|Partie") ABSMatchDirector* GetDirector() const { return Director; }
	/** Rejoue avec les mêmes choix. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Partie") void BSMatchRestart();

private:
	/** Choix lu dans l'adresse de la carte, sinon dans la ligne de commande. */
	static FString ReadChoice(const FString& Options, const TCHAR* Key);
	ABSArenaActor* FindOrSpawnArena();
	AActor* FindOrSpawnBossDoor(const ABSArenaActor* Arena);
	/** Contre-lumière des personnages, comme la mini-version (presentation.json > character_fill). */
	void SpawnFill(const ABSArenaActor* Arena);

	UPROPERTY(Transient) TObjectPtr<ABSMatchDirector> Director;
	FString HeroId = TEXT("fantassin");
	FString BossId;
	FString MatchMode;
	int32 MatchSeed = 0;
};
