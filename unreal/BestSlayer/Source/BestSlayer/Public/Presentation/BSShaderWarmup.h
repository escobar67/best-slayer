#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BSShaderWarmup.generated.h"

class UMaterialInterface;
class USceneComponent;

/**
 * Matières de combat préparées avant le premier coup (R05) : sans cela, la première attaque du boss posait au sol la grille
 * grise du matériau par défaut, le temps que ses shaders soient prêts.
 *
 * Au lancement de la carte, chaque matière de `presentation.json > warmup` est posée une fois devant la caméra, plus petite
 * qu'un pixel et sous la forme qu'elle aura en jeu (décalque, surface d'effet, corps animé) : le moteur compile ses shaders
 * et ses états de rendu derrière l'écran d'accueil ou l'entrée du héros. Les poses disparaissent ensuite ; les matières
 * restent chargées tant que la carte vit. Posé par ABSCombatFx, présent dans tous les modes ; rien sur un serveur dédié.
 */
UCLASS(NotPlaceable, Transient)
class BESTSLAYER_API ABSShaderWarmup : public AActor
{
	GENERATED_BODY()

public:
	ABSShaderWarmup();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Matières trouvées et gardées chargées (tests, journal). */
	int32 GetKeptCount() const { return Kept.Num(); }

private:
	UPROPERTY()
	TObjectPtr<USceneComponent> Anchor;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> Kept;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> Poses;

	/** Images où la caméra a vraiment vu les poses. */
	int32 SeenFrames = 0;
	float SeenS = 0.f;

	UMaterialInterface* Keep(const FString& Path);
	void Pose(USceneComponent* Item, float Scale);
	void Follow();
};
