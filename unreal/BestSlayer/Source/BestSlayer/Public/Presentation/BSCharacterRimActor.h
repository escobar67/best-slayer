#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Presentation/BSCharacterRim.h"
#include "BSCharacterRimActor.generated.h"

class UDirectionalLightComponent;

/** Pose la lumière des personnages (FBSCharacterRim) et la tourne avec la caméra du joueur local. Une par monde, jamais répliquée. */
UCLASS(NotPlaceable, Transient)
class BESTSLAYER_API ABSCharacterRim : public AActor
{
	GENERATED_BODY()

public:
	ABSCharacterRim();
	virtual void Tick(float DeltaSeconds) override;

	/** Remplace celle du monde par celle de l'arène MapId ; aucune si l'arène n'a pas de réglage, ni sur un serveur sans image. */
	static void Raise(UWorld& World, const FString& MapId);

private:
	void Follow(float CameraYawDeg);

	FBSCharacterRim Look;

	UPROPERTY()
	TArray<TObjectPtr<UDirectionalLightComponent>> Lamps;
};
