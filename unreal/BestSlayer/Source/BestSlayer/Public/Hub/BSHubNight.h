#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Hub/BSHubNightLook.h"
#include "BSHubNight.generated.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;
class UProceduralMeshComponent;
class USkyLightComponent;

/**
 * Nuit propre au hub : lune, ciel étoilé, brume et exposition. Le hub se pose loin de l'arène, mais dans la même carte :
 * soleil, ciel, brouillard et exposition de l'arène n'ont pas de limite de zone et s'y verraient. Raise les éteint, puis
 * pose les siens : le hub garde la même image au retour de n'importe quelle arène.
 */
UCLASS()
class BESTSLAYER_API ABSHubNight : public AActor
{
	GENERATED_BODY()

public:
	ABSHubNight();
	/** Éteint la lumière de la carte et allume celle du hub, centrée sur Center. */
	static ABSHubNight* Raise(UWorld& World, const FVector& Center);

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UDirectionalLightComponent> Moon;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkyLightComponent> Sky;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPostProcessComponent> Eye;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Dome;
	FBSHubNightLook Look;

	/** Coupe les lumières sans limite de zone des autres acteurs ; les lentilles des héros restent. */
	void SilenceMap();
	void BuildDome();
	void Light();
};
