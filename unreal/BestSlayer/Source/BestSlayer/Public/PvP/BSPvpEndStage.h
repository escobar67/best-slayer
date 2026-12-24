#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PvP/BSPvpEndShow.h"
#include "BSPvpEndStage.generated.h"

class ABSPvpDirector;
class ABSPvpEffects;
class ACameraActor;
class ACharacter;
class UPointLightComponent;
class USpotLightComponent;

/**
 * Scène de l'écran de fin du Débordement : mon vrai Fanal, tel que la partie l'a laissé, les gagnants debout devant lui,
 * lumière chaude ou froide. Présentation seule : la mise en scène est dans FBSPvpEndShow. ABSPvpHud le pose au centre de
 * l'arène quand le tableau de fin s'ouvre ; il part avec la carte.
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSPvpEndStage : public AActor
{
	GENERATED_BODY()

public:
	ABSPvpEndStage();
	virtual ~ABSPvpEndStage() override;

	/** À appeler une fois, partie finie. Faux : rien n'est changé, la caméra du joueur reste. bMotion faux : caméra fixe. */
	bool Build(ABSPvpDirector& Director, EBSPvpEndResult Result, bool bMotion);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FWinner
	{
		TWeakObjectPtr<ACharacter> Body;
		FString HeroId;
	};
	void PlaceCamera();
	void Grade(ACameraActor& Lens) const;
	void PlayGesture();

	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|PvP") TObjectPtr<USceneComponent> Center;
	UPROPERTY(Transient) TArray<TObjectPtr<USpotLightComponent>> KeyLamps;
	UPROPERTY(Transient) TArray<TObjectPtr<USpotLightComponent>> RimLamps;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> WashLamp;

	TUniquePtr<FBSPvpEndShow> Show;
	TArray<FWinner> Winners;
	TWeakObjectPtr<ACameraActor> Camera;
	TWeakObjectPtr<ABSPvpEffects> Effects;
	float CdPerEnergy = 14.f;
	/** Fin du geste de victoire (s de scène) ; négatif : aucun en cours. */
	float GestureLeft = -1.f;
};
