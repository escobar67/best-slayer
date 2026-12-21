#pragma once

#include "CoreMinimal.h"
#include "Data/BSGameDataTypes.h"
#include "GameFramework/Actor.h"
#include "BSWaveDirector.generated.h"

class ABSBossBase;
class ABSEnemyBase;

/** Temps d'une partie de la mini-version : préparation, vague, pause, boss, puis fin. */
UENUM(BlueprintType)
enum class EBSMatchPhase : uint8
{
	Prep,
	Wave,
	Break,
	Boss,
	Victory,
	Defeat
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBSMatchPhaseChanged, EBSMatchPhase, Phase, int32, Wave);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBSBossSpawned, ABSBossBase*, Boss);

/**
 * Boucle de la mini-version (GDD design/gdd/vagues-et-apparitions.md ; reprise allégée de wave_manager.gd) :
 * préparation, final_wave vagues (mini_version.json), pauses, puis le boss ; victoire à sa mort, défaite si tous
 * les héros tombent. À poser au centre de l'arène : les portes (gate_points) et les bornes sont relatives à lui.
 * Apparitions par groupes aux portes de la vague, annoncées marker_time s avant (BP_OnGroupAnnounced), plafonnées
 * par max_alive. Hasard : flux « waves » (composition) et « spawns » (placement) tirés de Seed.
 * Pas encore repris : Élites, vagues spéciales, Faille, coop, réapparitions (hors mini-version).
 */
UCLASS()
class BESTSLAYER_API ABSWaveDirector : public AActor
{
	GENERATED_BODY()

public:
	ABSWaveDirector();

	/** Classe Blueprint de chaque type de enemies.json (faucheur → BP_Faucheur…). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Vagues")
	TMap<FName, TSubclassOf<ABSEnemyBase>> EnemyClasses;

	/** Classe Blueprint du boss de la mini-version (mini_version.json > boss). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Vagues")
	TSubclassOf<ABSBossBase> BossClass;

	/** Où le boss arrive (porte de forge de la Fonderie) ; sinon la porte la plus loin du héros. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Vagues")
	TObjectPtr<AActor> BossSpawnPoint;

	/** Graine de la partie : même graine, mêmes vagues. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Vagues")
	int32 Seed = 1;

	/** Lance la partie au BeginPlay (sinon StartMatch depuis le Blueprint, après l'écran titre). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Vagues")
	bool bAutoStart = true;

	UPROPERTY(BlueprintAssignable) FBSMatchPhaseChanged OnMatchPhaseChanged;
	UPROPERTY(BlueprintAssignable) FBSBossSpawned OnBossSpawned;

	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Vagues") void StartMatch();
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Vagues") EBSMatchPhase GetMatchPhase() const { return Phase; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Vagues") int32 GetCurrentWave() const { return CurrentWave; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Vagues") int32 GetFinalWave() const { return Slice.FinalWave; }
	/** Temps restant avant la vague ou le boss (pause, préparation), −1 sinon. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Vagues") float GetCountdown() const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Vagues") int32 GetAliveCount() const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Vagues") int32 GetQueuedCount() const { return Queue.Num(); }

	/** Un pas de la boucle (public pour les tests). */
	void StepMatch(float Dt);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	/** Portes de la vague qui s'ouvrent (positions au sol, cm) : le Blueprint ouvre les déchirures. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnGatesOpened(const TArray<FVector>& Gates);
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnGatesClosed();
	/** Groupe annoncé : l'ennemi sortira à chaque point après MarkerS s (marque au sol, son spawn_group). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnGroupAnnounced(const TArray<FVector>& Points, float MarkerS);

private:
	struct FPendingGroup
	{
		TArray<FName> Types;
		TArray<FVector> Points;
		float TimeLeft = 0.f;
		int32 Wave = 1;
		bool bBossAdd = false;
	};

	/** Renforts demandés par le boss : placés au sol comme les vagues, annoncés, comptés. */
	UFUNCTION() void HandleBossAdds(ABSBossBase* InBoss, FName Type, const TArray<FVector>& Points);
	/** Ennemis tombés ou sortis de l'arène depuis escape_delay s : ramenés à une porte (sinon la vague ne finit jamais). */
	void RecoverEscaped(float Dt);
	void Enter(EBSMatchPhase NewPhase);
	void StartNextWave();
	void EndWave();
	void StartBoss();
	void ProcessSpawning(float Dt);
	void AdvanceAnnounced(float Dt);
	void SpawnEnemy(FName Type, const FVector& Feet, int32 Wave, bool bBossAdd = false);
	void OpenGates();
	bool PickSpawnPoint(FVector& OutFeet);
	bool IsValidSpawn(const FVector& FeetCm) const;
	bool GroundAt(const FVector& XY, FVector& OutFeet) const;
	FVector GatePointWorld(int32 Index) const;
	TArray<FVector> HeroLocations() const;
	bool AnyHeroAlive() const;
	float Num(FName Key, float Default) const { return Waves.GetNumber(Key, Default); }

	FBSWaveData Waves;
	FBSSliceRules Slice;
	TMap<FName, float> Costs;
	FRandomStream WaveRng;
	FRandomStream SpawnRng;

	EBSMatchPhase Phase = EBSMatchPhase::Prep;
	bool bStarted = false;
	int32 CurrentWave = 0;
	float PhaseTime = 0.f;
	float MatchTime = 0.f;
	float GroupTimer = 0.f;
	TArray<FName> Queue;
	TArray<FPendingGroup> Announced;
	TArray<int32> GateIds;
	TArray<int32> PreviousGates;
	int32 GateCursor = 0;
	struct FTracked
	{
		TWeakObjectPtr<ABSEnemyBase> Enemy;
		/** Vague d'apparition (0 = renfort du boss). */
		int32 Wave = 0;
		float OutTime = 0.f;
	};
	TArray<FTracked> Alive;
	/** Héros du pas en cours. */
	mutable TArray<FVector> StepHeroes;
	mutable bool bStepHeroesValid = false;
	TWeakObjectPtr<ABSBossBase> Boss;
};
