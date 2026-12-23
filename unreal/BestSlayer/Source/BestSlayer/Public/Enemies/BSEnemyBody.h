#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BSEnemyBody.generated.h"

/**
 * Dernier mot sur le corps affiché d'un ennemi qui ne tient pas dans l'animateur commun : hauteur (Fissureur qui s'enfonce,
 * Volant abattu qui tombe) et clip (Volant au sol). Passe après UBSModelPresenter, qui repose le maillage à chaque image, et
 * après la mort aussi. Les ennemis le créent eux-mêmes ; il lit ABSEnemyBase::StepBodyLift et WantedBodyClip.
 */
UCLASS()
class BESTSLAYER_API UBSEnemyBody : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSEnemyBody();
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Hauteur du maillage posé par le présentateur (cm). */
	double BaseZ = 0.0;
	/** Les animateurs reposent le maillage et leur geste (accroupi, tremblement) à chaque image. */
	bool bAnimators = false;
};
