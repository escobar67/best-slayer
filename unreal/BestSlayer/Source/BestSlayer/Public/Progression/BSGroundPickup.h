#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Progression/BSPickupMath.h"
#include "BSGroundPickup.generated.h"

class UMaterialInterface;
class UProceduralMeshComponent;

/** Silhouette d'un objet au sol : chaque genre se reconnaît à sa forme avant sa couleur. */
enum class EBSPickupShape : uint8
{
	/** Octaèdre étiré : expérience. */
	Gem,
	/** Jeton à huit pans qui tourne sur la tranche : or. */
	Coin,
	/** Cube posé sur un coin : matériau. */
	Shard
};

/**
 * Objet au sol attiré par le héros : gemme d'XP ou lot de ressource (`xp_gem.gd`, `loot_pickup.gd`). Simple vue sans
 * tick ni collision : UBSProgressionSubsystem décide de la cible, avance l'objet et crédite le ramassage.
 * Facettes claires et sombres en alternance : la rotation scintille avec un matériau non éclairé.
 */
UCLASS(NotPlaceable, NotBlueprintable)
class BESTSLAYER_API ABSGroundPickup : public AActor
{
	GENERATED_BODY()

public:
	ABSGroundPickup();

	/** Emplacement du propriétaire ; 0 = au plus proche (XP). */
	int32 OwnerSlot = 0;
	/** Ressource portée ; vide pour l'XP. */
	FString Resource;
	int32 Value = 1;
	FBSMagnet Magnet;
	/** Emplacement du héros qui l'attire (XP). */
	int32 PulledBy = 0;

	/** Construit la forme. SizeCm : rayon de la gemme ou du jeton, arête du cube. */
	void Build(EBSPickupShape Shape, float SizeCm, UMaterialInterface* Bright, UMaterialInterface* Dark);
	/** Regroupement : nouvelle quantité et nouvelle taille, avec un sursaut. */
	void Grow(int32 Amount, float SizeCm);
	/** Présentation d'une image : apparition, rotation, flottement. */
	void Animate(float Dt);

private:
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Butin")
	TObjectPtr<UProceduralMeshComponent> Mesh;

	float Size = 16.f;
	float Clock = 0.f;
	float Age = 0.f;
	/** Temps depuis le dernier regroupement. */
	float SinceGrow = 1.0e6f;
	float BobCm = 12.f;
};
