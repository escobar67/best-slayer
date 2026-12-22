#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "BSGameMode.generated.h"

class ABSArenaActor;
class ABSWaveDirector;

/**
 * Mode de jeu de la mini-version : le Fantassin jouable (ABSPlayableHero, ABSPlayerController), le HUD de combat
 * (ABSCombatHud), et la boucle de partie posée sur La Fonderie — directeur de vagues au centre de l'arène, au sol,
 * ennemis et boss habillés de leurs modèles (BSPlayActors.h), boss par la porte de forge (TargetPoint « PorteBoss »
 * de L_Fonderie, sinon ABSArenaActor::GetBossDoor). Sans arène dans la carte, il en pose une à l'origine.
 * Graine : -BSSeed=<n> en ligne de commande (parties rejouables), sinon tirée au lancement.
 */
UCLASS()
class BESTSLAYER_API ABSGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABSGameMode();

	virtual void StartPlay() override;

	UFUNCTION(BlueprintPure, Category = "Best Slayer|Partie")
	ABSWaveDirector* GetDirector() const { return Director; }

	/** Relance la partie (fin de partie : touche Entrée / Start, ou BSRestart en console). */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Partie")
	void BSRestart();

private:
	UPROPERTY(Transient)
	TObjectPtr<ABSWaveDirector> Director;

	ABSArenaActor* FindOrSpawnArena();
	AActor* FindOrSpawnBossDoor(ABSArenaActor* Arena);
	/** Contre-lumière des personnages, opposée à la lune (presentation.json > character_fill). */
	void SpawnCharacterFill(const ABSArenaActor* Arena);
	int32 PickSeed() const;
};
