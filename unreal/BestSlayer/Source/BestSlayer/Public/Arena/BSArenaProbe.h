#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "BSArenaProbe.generated.h"

class ABSArenaActor;
class ACharacter;
class ACameraActor;
class AStaticMeshActor;
class FJsonObject;

/**
 * Mode de jeu de validation d'une arène (outil de développement, pas le jeu) : lance ABSArenaProbeRunner.
 * Lancer : UnrealEditor.exe BestSlayer.uproject /Game/BestSlayer/Maps/L_Fonderie?game=/Script/BestSlayer.BSArenaProbeGameMode
 *          -game -windowed -ResX=1920 -ResY=1080
 * Résultats : Saved/ArenaProbe/<carte>-probe.json + captures PNG depuis la caméra de jeu, puis le jeu se ferme.
 */
UCLASS()
class BESTSLAYER_API ABSArenaProbeGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABSArenaProbeGameMode();
	virtual void StartPlay() override;
};

/**
 * Déroule la validation d'une arène dans le vrai moteur (collisions, physique du personnage, navigation) :
 *  1. déplacement du héros (capsule et vitesse du Fantassin) : arrêt net contre le muret, socle bloquant sans saut,
 *     franchi en sautant (saut de `hero_controller.json`), glissement le long d'un îlot sans le traverser ;
 *  2. contournement : un ennemi (capsule et vitesse du Faucheur) part de chaque point d'apparition et rejoint le
 *     héros au centre en contournant socles et îlots, puis des traversées d'un bord à l'autre ;
 *  3. captures depuis la caméra de jeu (`hero_controller.json > camera`) et une vue large.
 */
UCLASS()
class BESTSLAYER_API ABSArenaProbeRunner : public AActor
{
	GENERATED_BODY()

public:
	ABSArenaProbeRunner();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Ne pas fermer le jeu à la fin (pour regarder). */
	UPROPERTY(EditAnywhere, Category = "Best Slayer|Validation")
	bool bQuitWhenDone = true;

private:
	enum class EPhase : uint8 { WaitNav, PlayerRuns, Agents, Crossings, Shots, Done };

	struct FRun
	{
		FString Name;
		FVector2D StartG = FVector2D(0.0, 0.0);
		FVector2D DirG = FVector2D(0.0, 0.0);
		float Duration = 0.f;
		float JumpAt = -1.f;
		float Settle = 0.6f;
	};

	struct FAgent
	{
		TWeakObjectPtr<ACharacter> Body;
		FString Name;
		FVector Goal = FVector(0.0, 0.0, 0.0);
		FVector Last = FVector(0.0, 0.0, 0.0);
		float Travelled = 0.f;
		float NavPathLength = 0.f;
		float GridPathLength = 0.f;
		float ReachedAt = -1.f;
		float StuckFor = 0.f;
		float MaxStuck = 0.f;
		bool bRequestOk = false;
	};

	struct FShot
	{
		FString Name;
		FVector2D HeroG = FVector2D(0.0, 0.0);
		float YawDeg = 0.f;
		bool bWide = false;
	};

	UPROPERTY()
	TObjectPtr<ABSArenaActor> Arena;
	UPROPERTY()
	TObjectPtr<ACharacter> Hero;
	UPROPERTY()
	TObjectPtr<ACameraActor> Camera;

	EPhase Phase = EPhase::WaitNav;
	float PhaseTime = 0.f;
	/** Attente de la navigation : dernier contrôle des trajets (s), contrôles complets de suite, trajets prêts / total. */
	float LastNavCheck = -1.f;
	int32 NavReadyStreak = 0;
	int32 LastNavReady = 0;
	int32 LastNavTotal = 0;
	float Clock = 0.f;
	int32 Index = 0;
	bool bStepStarted = false;
	bool bJumped = false;

	TArray<FRun> Runs;
	TArray<FAgent> Agents;
	TArray<FShot> Shots;
	TSharedPtr<FJsonObject> Report;
	TArray<TSharedPtr<class FJsonValue>> RunResults;
	TArray<TSharedPtr<class FJsonValue>> AgentResults;
	TArray<FString> ShotFiles;
	bool bAllOk = true;

	float HeroRadius = 38.f, HeroHalfHeight = 90.f, HeroSpeed = 700.f;
	float EnemyRadius = 45.f, EnemyHalfHeight = 80.f, EnemySpeed = 400.f;
	float JumpVelocity = 800.f, GravityScale = 2.2f;
	float CamDistance = 390.f, CamPivot = 160.f, CamPitch = -10.f, CamShoulder = 110.f;

	FString OutDir() const;
	ACharacter* SpawnBody(const FVector& Ground, float Radius, float HalfHeight, float Speed, const FLinearColor& Tint);
	void StartPhase(EPhase Next);
	void TickWaitNav(float Dt);
	void TickRuns(float Dt);
	void TickAgents(float Dt, bool bCrossings);
	void TickShots(float Dt);
	void StartAgents(bool bCrossings);
	void PlaceCamera(const FShot& Shot);
	void Finish();
};
