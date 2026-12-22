#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Waves/BSWaveDirector.h"
#include "BSAutoPilot.generated.h"

class ABSPlayableHero;
class ABSPlayerController;

/**
 * Partie de contrôle sans joueur (ligne de commande -BSAutoPlay) : un pilote simple joue le Fantassin (va au plus
 * proche, frappe, esquive au dash quand il est touché), prend des captures depuis la caméra de jeu à chaque moment
 * clé (préparation, vagues, entrée et combat du boss, fin) et mesure les images (moyenne, 1 % les plus lentes, pire
 * image, ennemis en vie), puis écrit Saved/PlayReport/play_report.json et quitte.
 * Aide de capture : si -BSAutoPlayKeepAlive est passé, le héros est remis en vie sous 25 % de PV (noté au rapport),
 * pour aller jusqu'au boss. Rien ici ne sert en partie normale.
 */
UCLASS(NotPlaceable)
class BESTSLAYER_API ABSAutoPilot : public AActor
{
	GENERATED_BODY()

public:
	ABSAutoPilot();

	virtual void Tick(float DeltaSeconds) override;

	/** Vrai si la ligne de commande demande la partie de contrôle. */
	static bool Requested();

	/** Durée maximale (s) avant d'écrire le rapport et de quitter. */
	float TimeoutS = 900.f;

protected:
	virtual void BeginPlay() override;

private:
	struct FPhaseStats
	{
		TArray<float> FrameMs;
		int32 MaxAlive = 0;
	};

	float Clock = 0.f;
	float AttackCooldown = 0.f;
	float LastHealth = -1.f;
	float EndAt = -1.f;
	int32 Revives = 0;
	/** Coups qui ont blessé le boss pendant une charge (il ignore alors le canal Pawn) : 0 = boss intouchable en charge. */
	int32 HitsDuringCharge = 0;
	/** Images passées en charge avec le héros à portée de lame. */
	int32 ChargeFramesInReach = 0;
	float LastBossHealth = -1.f;
	bool bKeepAlive = false;
	bool bReported = false;
	EBSMatchPhase LastPhase = EBSMatchPhase::Prep;
	int32 LastWave = 0;
	float PhaseClock = 0.f;
	TArray<float> CaptureMarks;
	TMap<FString, FPhaseStats> Stats;
	TArray<FString> Shots;

	ABSWaveDirector* Director() const;
	ABSPlayableHero* Hero() const;
	ABSPlayerController* Controller() const;
	void Drive(float Dt);
	void Capture(const FString& Name);
	void WriteReport(const FString& Outcome);
	FString PhaseKey() const;
};
