#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BSNetTomb.generated.h"

class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

/**
 * Stèle d'un joueur à terre en coop : une lame de pierre plantée là où il est tombé, un cristal qui monte et s'allume à
 * mesure qu'un allié le relève. Vue par l'hôte comme par les invités ; elle ne décide de rien et n'arrête personne.
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetTomb : public AActor
{
	GENERATED_BODY()

public:
	ABSNetTomb();

	/** Plante une stèle aux pieds donnés (cm), à la couleur du joueur à relever. */
	static ABSNetTomb* Plant(UWorld& World, const FVector& Feet, const FLinearColor& Tint);
	/** Part de relève 0..1 ; un allié est-il en train de relever ? */
	void SetProgress(float Share, bool bHelped);

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Réseau") TObjectPtr<USceneComponent> Base;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Réseau") TObjectPtr<UPointLightComponent> Lamp;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Crystal;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Vein;
	FLinearColor Hue = FLinearColor::White;
	float Wanted = 0.f;
	float Shown = 0.f;
	float Clock = 0.f;
	bool bHelping = false;
};
