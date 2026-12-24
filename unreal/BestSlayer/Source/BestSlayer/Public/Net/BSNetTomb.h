#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BSNetTomb.generated.h"

class ABSVfxWorld;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;
struct FBSVfxMesh;

/**
 * Stèle d'un joueur à terre en coop : une lame de pierre plantée là où il est tombé, un cristal qui monte et s'allume à
 * mesure qu'un allié le relève, et un faisceau à la couleur du joueur pour la retrouver de loin (revive_marker.gd). Vue par
 * l'hôte comme par les invités ; elle ne décide de rien et n'arrête personne.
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

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Le faisceau, dans la couche de lumière du monde d'effets. */
	void DrawBeam(const FVector& Camera, FBSVfxMesh& Glow) const;
	FName BeamKey() const;

	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Réseau") TObjectPtr<USceneComponent> Base;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Réseau") TObjectPtr<UPointLightComponent> Lamp;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Crystal;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Vein;
	FLinearColor Hue = FLinearColor::White;
	float Wanted = 0.f;
	float Shown = 0.f;
	float Clock = 0.f;
	bool bHelping = false;
	/** Mouvements réduits : le faisceau ne bat pas. */
	bool bStill = false;
	TWeakObjectPtr<ABSVfxWorld> BeamHost;
};
