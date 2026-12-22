#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "BSMatchGameMode.generated.h"

class ABSMatchDirector;

/**
 * Mode de jeu d'une partie complète : héros et boss au choix, vagues, événements, Faille, progression. Il vit à côté de
 * ABSGameMode (mini-version), qui ne change pas. Il joue dans l'arène de la carte ouverte (Fonderie ou Radôme) ; sur une
 * carte vide, il pose la Fonderie. Pour le lancer :
 *   L_Fonderie?game=/Script/BestSlayer.BSMatchGameMode -BSHero=severe -BSBoss=crapaud -BSMode=complete -BSSeed=12
 * Héros : fantassin, severe, demain_9, breche. Boss final : contremaitre, crapaud, recycleur, astrarique (sinon celui du mode).
 * Sans -BSHero, le menu de départ propose les héros et les boss.
 * Mode : tranche ou complete. Options acceptées aussi dans l'adresse de la carte (?BSHero=severe).
 * Avec -BSAutoPlay, ABSMatchPilot joue la partie, prend les captures et écrit le rapport.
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
	void Choose(const FString& Hero, const FString& Boss, const FString& Arena);
	/** Arène de la carte ouverte, et arènes proposées (celles dont la carte existe). */
	FString GetArenaId() const;
	TArray<FString> GetArenas() const;
	/** Recharge la carte avec les choix en cours. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Partie") void BSMatchRestart();

private:
	/** Choix lu dans l'adresse de la carte, sinon dans la ligne de commande. */
	static FString ReadChoice(const FString& Options, const TCHAR* Key);
	/** Arène de la carte, quelle que soit sa classe, avec le départ du héros et la porte du boss. */
	struct FArena
	{
		AActor* Actor = nullptr;
		FTransform HeroStart;
		FTransform BossDoor;
	};
	FArena FindOrSpawnArena();
	AActor* FindOrSpawnBossDoor(const FArena& Arena);
	/** Contre-lumière des personnages, comme la mini-version (presentation.json > character_fill). */
	void SpawnFill(const AActor* Arena);

	UPROPERTY(Transient) TObjectPtr<ABSMatchDirector> Director;
	void Reload(bool bToMenu);
	bool bMenu = true;
	FString HeroId = TEXT("severe");
	FString BossId;
	FString MatchMode;
	/** Vide : l'arène en cours. */
	FString NextArena;
	int32 MatchSeed = 0;
	/** Graine demandée (et non tirée au sort) : une relance rejoue la même partie. */
	bool bSeedAsked = false;
};
