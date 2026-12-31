#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Match/BSMatchPilotBrain.h"
#include "Waves/BSWaveDirector.h"
#include "BSMatchPilot.generated.h"

class ABSBossBase;
class ABSMatchDirector;
class ABSMatchPlayerController;
class UBSMatchHeroRig;
class UBSOfferScreenWidget;

/**
 * Partie de contrôle d'une partie complète, sans joueur (-BSAutoPlay) : FBSMatchPilotBrain joue n'importe quel héros par
 * les mêmes appuis qu'un joueur. Il suit les moments de la partie sur UBSMatchFeed, capture l'écran aux moments clés
 * (vagues, événement, cartes, étal, ultime, K.O., boss, fin), mesure les images, écrit Saved/PlayReport/play_report.json
 * et quitte. Mêmes options, mêmes noms de captures et mêmes clés de rapport que ABSAutoPilot (partie courte) :
 *   -BSAutoPlay                pilote et rapport
 *   -BSAutoPlayKeepAlive       aide de capture, notée au rapport : dégâts reçus réduits, héros remis sur pied sous 35 % de PV
 *   -BSAutoPlayTimeout=300     durée maximale (s)
 * Rien ici ne sert en partie normale.
 */
UCLASS(NotPlaceable)
class BESTSLAYER_API ABSMatchPilot : public AActor
{
	GENERATED_BODY()

public:
	ABSMatchPilot();
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FMoment
	{
		TArray<float> FrameMs;
		int32 MaxAlive = 0;
	};

	ABSMatchDirector* Director() const;
	ABSMatchPlayerController* Controller() const;
	UBSOfferScreenWidget* Cards() const;

	void Drive(float Dt, ABSMatchDirector& D);
	void See(FBSPilotView& Out, const ABSMatchDirector& D, const UBSMatchHeroRig& R);
	void Obey(const FBSPilotOrder& Order, float Dt, ABSMatchDirector& D, UBSMatchHeroRig& R);
	void KeepAlive(UBSMatchHeroRig& R);
	/** Écran des cartes : une capture, puis un choix au clavier. Vrai tant qu'il est ouvert. */
	bool PickCard();
	/** Demande une capture dans DelayS secondes ; un même nom n'est pris qu'une fois. */
	void ShootLater(const FString& Name, float DelayS);
	void FlushShots();
	void WriteReport(const FString& Outcome);

	void HandlePhase(EBSMatchPhase Phase, int32 Wave);
	void HandleHeroDown();

	FBSMatchPilotBrain Brain;
	/** Temps réels (s) : l'écran des cartes met le jeu en pause. */
	double LastReal = -1.0;
	float Clock = 0.f;
	float MomentClock = 0.f;
	float EndAt = -1.f;
	/** Ouverture de l'écran de fin du joueur ; négatif : aucune. */
	float BilanAt = -1.f;
	float TimeoutS = 900.f;
	bool bKeepAlive = false;
	/** Dégâts du héros multipliés (-BSAutoPlayPower=) : voir la mort d'un boss sans attendre dix vagues. */
	float Power = 1.f;
	/** Temps passé en pause sans écran de cartes : quelqu'un a touché le clavier, la partie repart seule. */
	float IdlePause = 0.f;
	bool bReady = false;
	bool bHelped = false;
	bool bReported = false;
	FString Moment = TEXT("sans_partie");

	float LastHealth = -1.f;
	FVector LookPoint = FVector::ZeroVector;
	bool bLooks = false;
	bool bHolding = false;

	bool bOfferSeen = false;
	float OfferClock = 0.f;
	float OfferPressAt = 0.f;

	TMap<FString, FMoment> Moments;
	TArray<TPair<FString, float>> Waiting;
	TArray<FString> Shots;
	/** Images de plus de 50 ms, hors captures : quand, dans quelle phase. */
	TArray<FString> Hitches;
	int32 ShotFrames = 0;
	/** Place du héros, de l'objectif et regard à chaque capture. */
	TArray<FString> Views;
	TArray<FString> ShotNames;

	int32 Offers = 0;
	int32 Purchases = 0;
	int32 Interactions = 0;
	int32 Ultimates = 0;
	int32 Skills = 0;
	int32 Downs = 0;
	int32 Revives = 0;
	int32 Events = 0;
	bool bEventOn = false;
	bool bStallOn = false;
	float BuyWait = 0.f;
	/** Coups au boss pendant une charge, où il ignore les pions : 0 = intouchable en charge (défaut du 22/12). */
	int32 HitsDuringCharge = 0;
	int32 ChargeFramesInReach = 0;
	float LastBossHealth = -1.f;
	TWeakObjectPtr<ABSBossBase> SeenBoss;
	TArray<FString> Bosses;
};
