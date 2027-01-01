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
	virtual void OnSettings() override;
	virtual void FillPause(FBSMenuRun& Run) const override;

	/** Appelle un boss (bosses.json) ; celui qui est là disparaît d'abord. */
	void Summon(const FString& BossId);
	/** Fait venir un ennemi à règle (BSPractice::FoeOrder) ; il s'ajoute au boss présent. */
	void SummonFoe(const FString& TypeId);
	/** Retire boss, renforts, tirs et zones, sans butin. */
	void ClearFoes();
	ABSBossBase* GetBoss() const { return Boss.Get(); }
	/** L'exécution d'un boss : tout va à Share de son allure pendant RealS secondes réelles. */
	void SlowFor(float Share, float RealS);

private:
	FBSArenaStage Arena;
	TWeakObjectPtr<AActor> Door;
	FBSWaveTables Tables;
	TUniquePtr<FBSWaveWorldGround> Ground;
	FBSFlatJson BossJson;
	/** Gel de l'image (ms) et secousse d'un moment fort (feedback.json > boss_show). */
	struct FBeat
	{
		float StopMs = 0.f;
		float Shake = 0.f;
	};
	FBeat RevealBeat;
	FBeat PhaseBeat;
	FBeat DeathBeat;
	/** Impacts du corps qui tombe (bosses.json > model.death_impacts), puis carillon (feedback.json > boss_death). */
	struct FFall
	{
		float At = 0.f;
		float Power = 1.f;
	};
	TArray<FFall> Falls;
	int32 FallsDone = 0;
	float FallShake = 0.6f;
	float ChimeDelayS = 0.8f;
	float DeathAge = -1.f;
	float ChimeAt = -1.f;
	FVector FallAt = FVector::ZeroVector;
	double SlowUntil = -1.0;
	float Pace = 1.f;
	/** Renfort annoncé au sol, qui sort un instant après. */
	struct FAdd
	{
		FBSWaveOrder Order;
		float Left = 0.f;
	};
	TArray<FAdd> Adds;
	/** Entrée du boss : âge, instant où il se découvre, et si une mise en scène l'accompagne. */
	float ShowAge = 0.f;
	float RevealAt = -1.f;
	bool bStaged = false;
	float PlayedS = 0.f;
	/** Niveaux demandés à terre : donnés à la relance, la progression refuse un joueur mort. */
	int32 LevelsDue = 0;
	/** assets/ui/cards/card_art.json : emblème de chaque carte prise, pour la pause. */
	FBSFlatJson CardArt;
	FDelegateHandle HurtHandle;

	TWeakObjectPtr<ABSBossBase> Boss;
	FString BossId;
	TWeakObjectPtr<ABSBossBase> Corpse;
	float CorpseAge = 0.f;
	int32 NextSeed = 1;
	/** Demi-côté du sol de combat des boss sur cette carte, et du sol jouable (m) ; lus dans Begin. */
	float BossEdgeM = 30.f;
	float HalfSizeM = 27.f;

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
	void ReadThreats();
	void WatchArrival(float Dt);
	void WatchFall(float Dt);
	void WatchAdds(float Dt);
	/** Moment et héros vers la musique et les sons (UBSMatchFeed). */
	void Publish() const;
	void Hold(const FBeat& Beat, bool bShake = true);
	void EndSlow();
	/** Morceaux du Grand Recycleur, posés pour toute la séance (recycler_scraps.gd) ; sans effet s'ils y sont déjà. bMoveHero : décale un héros pris dans une épave. */
	void PlaceScraps(bool bMoveHero = true);
	/** Le boss présent s'en va dans une gerbe d'éclats, sans butin. */
	void Dismiss();
	/** Sol libre à DistM m du héros, devant lui (ou dos au premier point évité si bAway), à AvoidM m au moins de chaque point évité. BossBodyM > 0 : place pour un boss de ce rayon, dans le sol des boss. */
	FVector FreePoint(float DistM, const TArray<FVector2D>& Avoid = TArray<FVector2D>(), float AvoidM = 0.f, bool bAway = false, float BossBodyM = 0.f) const;
	FVector FloorAt(const FVector2D& Point) const;

	UFUNCTION() void HandleBossDied();
	UFUNCTION() void HandleBossPhase(int32 Phase);
	UFUNCTION() void HandleAdds(ABSBossBase* Caller, FName Type, const TArray<FVector>& Points);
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
	/** Valeur de bs.Menu.Auto à rendre une fois le monde lancé ; négatif : rien à rendre. */
	int32 MenuAuto = -1;
	static FString ReadChoice(const FString& Options, const TCHAR* Key);
};
