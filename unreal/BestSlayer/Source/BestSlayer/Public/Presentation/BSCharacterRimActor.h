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

	/**
	 * Remplace celle du monde par celle de l'arène MapId ; aucune si l'arène n'a pas de réglage, ni sur un serveur sans image.
	 * Vrai si elle éclaire : l'ancien appoint fixe n'a alors plus rien à faire.
	 */
	static bool Raise(UWorld& World, const FString& MapId);
	/** Ce type d'ennemi reçoit-il le supplément des corps sombres ? */
	static bool IsDark(const FString& TypeId);

private:
	void Follow(float CameraYawDeg);

	FBSCharacterRim Look;

	UPROPERTY()
	TArray<TObjectPtr<UDirectionalLightComponent>> Lamps;
};
