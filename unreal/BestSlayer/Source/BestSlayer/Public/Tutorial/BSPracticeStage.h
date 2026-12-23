#pragma once

#include "Arena/BSArenaStage.h"
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Tutorial/BSPracticeRules.h"
#include "Tutorial/BSPracticeScreens.h"
#include "Tutorial/BSTrainingStage.h"
#include "Waves/BSWaveWorld.h"
#include "BSPracticeStage.generated.h"

class ABSBossBase;
class UBSProgressionSubsystem;

/**
 * Terrain d'Entraînement (practice_mode.gd) : l'arène sans vagues, les boss à la demande, le héros renforcé. F1 (bouton
 * Affichage à la manette) ouvre le panneau pendant que le combat continue ; Ctrl 1 à 4 appellent un boss sans l'ouvrir. Un
 * héros à terre se relève seul, ses réglages gardés. Rien n'est enregistré.
 */
UCLASS()
class BESTSLAYER_API ABSPracticeStage : public ABSTrainingStage
{
	GENERATED_BODY()

public:
	ABSPracticeStage();
	/** Arène en place et porte du Contremaître ; à donner avant Begin. */
	void SetArena(const FBSArenaStage& InArena, AActor* InDoor);
	virtual bool Begin(ABSTrainingController& InPlayer) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnPanelKey() override;
	virtual void OnHotkey(int32 Index) override;
	virtual void OnScreenEvent(const FBSMenuEvent& Event) override;
	virtual int32 GetHeroLevel() const override;

	/** Appelle un boss (bosses.json) ; celui qui est là disparaît d'abord. */
	void Summon(const FString& BossId);
	/** Retire boss, renforts, tirs et zones, sans butin. */
	void ClearFoes();
	ABSBossBase* GetBoss() const { return Boss.Get(); }

private:
	FBSArenaStage Arena;
	TWeakObjectPtr<AActor> Door;
	FBSWaveTables Tables;
	TUniquePtr<FBSWaveWorldGround> Ground;
	FBSFlatJson BossJson;
	/** Secousse du dernier coup (feedback.json > boss_show.death). */
	float DeathShake = 0.5f;

	TWeakObjectPtr<ABSBossBase> Boss;
	FString BossId;
	TWeakObjectPtr<ABSBossBase> Corpse;
	float CorpseAge = 0.f;
	int32 NextSeed = 1;

	FBSPracticeCheats Cheats;
	FBSPracticeMeter Meter;
	int64 Dealt = 0;
	TSharedPtr<FBSPracticeOverlay> Overlay;
	TSharedPtr<FBSPracticePanel> Panel;
	TWeakObjectPtr<UBSProgressionSubsystem> Progress;
	FDelegateHandle ItemHandle;
	bool bStarted = false;
	float DownS = 0.f;
	float StatWait = 0.f;

	bool TryStart();
	void ApplyCheats() const;
	void SyncStats() const;
	void LevelUp();
	void WatchDown(float Dt);
	void WatchBoss();
	void SinkCorpse(float Dt);
	void ReadScreen(float Dt);
	/** Point libre de l'arène à DistM du héros, devant sa caméra d'abord ; le centre si tout est pris. */
	FVector FreePoint(float DistM) const;
	FVector FloorAt(const FVector2D& Point) const;

	UFUNCTION() void HandleBossDied();
	UFUNCTION() void HandleBossPhase(int32 Phase);
};

/**
 * Mode de jeu de l'Entraînement. Outil d'essai : absent des versions publiées, où il rouvre l'accueil. Pour le lancer :
 *   L_Fonderie?game=/Script/BestSlayer.BSPracticeGameMode?BSHero=severe?BSBoss=crapaud
 * BSBoss (facultatif) appelle ce boss d'entrée ; BSMap=radome change d'arène.
 */
UCLASS()
class BESTSLAYER_API ABSPracticeGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABSPracticeGameMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
	virtual void StartPlay() override;

private:
	FString HeroId = TEXT("severe");
	FString FirstBoss;
	FString WantedArena;
	FBSArenaStage Arena;
	static FString ReadChoice(const FString& Options, const TCHAR* Key);
};
