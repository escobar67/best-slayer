#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Hub/BSHubTourStops.h"
#include "BSHubTour.generated.h"

class ABSMenuHubActor;
class ACameraActor;

/**
 * Tour de contrôle du hub (ligne de commande -BSHubTour, matin.ps1 -Retour) : passe devant chaque poste, attend que
 * l'image se pose, mesure les images sans limite de cadence, capture, puis écrit Saved/HubTour/hub_report.json et quitte.
 * Rien ici ne sert en partie normale.
 */
UCLASS(NotPlaceable)
class BESTSLAYER_API ABSHubTour : public AActor
{
	GENERATED_BODY()

public:
	ABSHubTour();
	virtual void Tick(float DeltaSeconds) override;
	static bool Requested();
	void Setup(ABSMenuHubActor* InHub) { Hub = InHub; }

private:
	UPROPERTY(Transient) TObjectPtr<ABSMenuHubActor> Hub;
	UPROPERTY(Transient) TObjectPtr<ACameraActor> Camera;
	struct FTaken
	{
		FString Name;
		BSHubTour::FFrames Frames;
	};
	TArray<FTaken> Taken;
	TArray<float> FrameMs;
	int32 Index = 0;
	float StopTime = 0.f;
	/** Horloge vraie : le temps du jeu est borné, un gros à-coup s'y perdrait. */
	double LastSeconds = 0.0;
	/** Attente des shaders déjà passée (s), et si elle a atteint son plafond : les images sont alors à revoir. */
	float ShaderWaitS = 0.f;
	bool bShadersLate = false;
	bool bPlaced = false;
	bool bStruck = false;
	bool bShot = false;
	bool bDone = false;

	void Place(const BSHubTour::FStop& Stop);
	void Strike();
	void Finish();
	static bool ShadersPending();
};
