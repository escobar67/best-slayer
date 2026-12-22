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
 * Sans -BSHero, le menu de départ propose les héros et les boss.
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
	const FString& GetHeroId() const { return HeroId; }
	const FString& GetBossId() const { return BossId; }
	/** Aucun héros demandé en ligne de commande ni dans l'adresse : le menu de départ s'ouvre. */
	bool WantsMenu() const { return bMenu; }
	/** Recharge la carte sur le menu de départ, avec le héros et le boss en cours présélectionnés. */
	void BackToMenu();
	/** Choix du menu, pour la prochaine relance. */
	void Choose(const FString& Hero, const FString& Boss);
	/** Recharge la carte avec les choix en cours. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Partie") void BSMatchRestart();

private:
	/** Choix lu dans l'adresse de la carte, sinon dans la ligne de commande. */
	static FString ReadChoice(const FString& Options, const TCHAR* Key);
	ABSArenaActor* FindOrSpawnArena();
	AActor* FindOrSpawnBossDoor(const ABSArenaActor* Arena);
	/** Contre-lumière des personnages, comme la mini-version (presentation.json > character_fill). */
	void SpawnFill(const ABSArenaActor* Arena);

	UPROPERTY(Transient) TObjectPtr<ABSMatchDirector> Director;
	void Reload(bool bToMenu);
	bool bMenu = true;
	/** Sévère par défaut : le Fantassin ne porte pas encore les stats des cartes. */
	FString HeroId = TEXT("severe");
	FString BossId;
	FString MatchMode;
	int32 MatchSeed = 0;
};
