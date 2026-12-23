#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BSDangerZoneDecals.generated.h"

class UDecalComponent;
class UMaterialInstanceDynamic;

/**
 * Télégraphes au sol d'un boss : un décalque par zone de danger (ABSBossBase::Zones), suivi à chaque image
 * (position, remplissage). Matériau M_DangerZone (unreal/tools/setup_play_materials.py) : bord organique cassé par
 * plaques, jamais un cercle ou un anneau net (règle « sol sans cercles », 2026-12-10). Mesures et paramètres posés par
 * BSAaaZoneDecal::Apply ; ABSAaaWorld dresse au-dessus le rideau qui bat avant le coup, puis l'éclat.
 */
UCLASS(ClassGroup = (BestSlayer), meta = (BlueprintSpawnableComponent))
class BESTSLAYER_API UBSDangerZoneDecals : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSDangerZoneDecals();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Nombre de décalques affichés (tests, captures). */
	int32 GetShownCount() const { return Shown.Num(); }

private:
	struct FShown
	{
		TWeakObjectPtr<UDecalComponent> Decal;
		TWeakObjectPtr<UMaterialInstanceDynamic> Material;
	};
	TMap<int32, FShown> Shown;

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInterface> ZoneMaterial;

	void Release(FShown& Item);
};
