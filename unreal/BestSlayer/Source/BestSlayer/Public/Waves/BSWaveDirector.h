#pragma once

#include "CoreMinimal.h"
#include "Data/BSGameDataTypes.h"
#include "GameFramework/Actor.h"
#include "BSWaveDirector.generated.h"

class ABSBossBase;
class ABSEnemyBase;

/** Temps d'une partie de la partie courte : préparation, vague, pause, boss, puis fin. */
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
 * Boucle de la partie courte (GDD design/gdd/vagues-et-apparitions.md ; reprise allégée de wave_manager.gd) :
 * préparation, final_wave vagues (partie_courte.json), pauses, puis le boss ; victoire à sa mort, défaite si tous
 * les héros tombent. À poser au centre de l'arène, AU SOL : les portes (gate_points), les bornes et la tolérance de
 * sol des apparitions (spawn_ground_tolerance) sont relatives à lui.
 * Apparitions par groupes aux portes de la vague, annoncées marker_time s avant (BP_OnGroupAnnounced), plafonnées
 * par max_alive. Hasard : flux « waves » (composition) et « spawns » (placement) tirés de Seed.
 * Pas encore repris : Élites, vagues spéciales, Faille, coop, réapparitions (hors partie courte).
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

	/** Classe Blueprint du boss de la partie courte (partie_courte.json > boss). */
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
	/**
	 * Groupe annoncé : l'ennemi Types[i] sortira en Points[i] après MarkerS s (marque au sol, son spawn_group).
	 * bBossAdd = renforts appelés par le boss (marque teintée du boss). GroupId sert à BP_OnGroupSpawned.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnGroupAnnounced(int32 GroupId, const TArray<FVector>& Points, const TArray<FName>& Types, float MarkerS, bool bBossAdd);
	/** Le groupe est sorti : sa marque s'éteint. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnGroupSpawned(int32 GroupId);
	/** Groupes annoncés annulés (fin de vague à l'horloge, fin de partie) : toutes les marques restantes s'éteignent. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnGroupsCancelled();

private:
	struct FPendingGroup
	{
		TArray<FName> Types;
		TArray<FVector> Points;
		float TimeLeft = 0.f;
		int32 Wave = 1;
		int32 Id = 0;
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
	/** Place libre au-dessus du sol (capsule spawn_clearance_radius × spawn_clearance_height contre le décor). */
	bool HasClearance(const FVector& FeetCm) const;
	/** Annonce un groupe (événement + suivi). */
	void Announce(FPendingGroup&& Group);
	/** Annule les groupes annoncés et la file. */
	void CancelPending();
	/** Fin de partie : le combat se fige (ennemis et boss arrêtés, comme l'écran de victoire du jeu Godot). */
	void FreezeCombat();
	int32 NextGroupId = 1;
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
