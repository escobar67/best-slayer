#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "PvP/BSDebordementRules.h"
#include "BSPvpTeamOutline.generated.h"

class AActor;
class UMaterialInstanceDynamic;
class UMeshComponent;
class UPostProcessComponent;

/**
 * Contour d'équipe des autres héros du Débordement (GDD multijoueur-pvp D6, CA-P21), porté par ABSPvpDirector : trait fin
 * d'acier pour l'allié, trait épais d'ambre pour l'adversaire. Il passe par la profondeur propre (étiquettes de
 * `vfx_aaa.json > team_outline`), sans toucher aux matériaux des héros, et s'arrête où un mur cache le corps.
 * Le héros du joueur garde son propre contour (UBSAaaHeroLook). Présentation seule ; sans matériau, rien ne s'affiche.
 */
UCLASS()
class BESTSLAYER_API UBSPvpTeamOutline : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSPvpTeamOutline();

	/** Prépare le contour ; à appeler une fois les couleurs lues. */
	void Prepare(const FLinearColor& Ally, const FLinearColor& Enemy);
	/** Suit un héros jusqu'à la fin de la partie. bAlly : de l'équipe du joueur de cette machine. */
	void Follow(AActor& Hero, bool bAlly);
	/** Rend tous les corps (écran de fin). */
	void Clear();
	/** Une image : marque les maillages arrivés depuis (armes, apparences). */
	void Step(float Dt);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FWorn
	{
		TWeakObjectPtr<AActor> Hero;
		int32 Stencil = 0;
		int32 Known = 0;
		TArray<TWeakObjectPtr<UMeshComponent>> Meshes;
	};

	UPROPERTY() TObjectPtr<UPostProcessComponent> Lens;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> LensMaterial;
	TArray<FWorn> Heroes;
	int32 AllyStencil = 202;
	int32 EnemyStencil = 203;
	float RescanS = 0.5f;
	float RescanIn = 0.f;
};
