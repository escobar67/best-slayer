#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Vfx/BSCombatScars.h"
#include "BSScarDecals.generated.h"

class UDecalComponent;
class UMaterialInstanceDynamic;
class ABSVfxWorld;

/**
 * Entailles laissées par les coups lourds (FBSCombatScars), en décalques sur le sol. Un seul composant par monde, posé sur le monde des
 * effets à son départ : les alliés partagent le même plafond. Toujours sous les annonces de danger. Présentation seule.
 *   UBSScarDecals::Cut(this, TEXT("fantassin_finisher"), Feet, Dir, 380.f);
 */
UCLASS()
class BESTSLAYER_API UBSScarDecals : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSScarDecals();

	/** Kind : vfx.json > ground_scars ; LengthCm 0 : celle des réglages. Sans monde d'effets, rien. */
	static void Cut(const UObject* Context, const FString& Kind, const FVector& Start, const FVector& Dir, float LengthCm = 0.f);

	/** Crée d'avance les décalques du monde des effets ; rend le même composant ensuite. */
	static UBSScarDecals* Ready(ABSVfxWorld& Host);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Un décalque montre une trace, du premier jour au dernier. */
	struct FSlot { int32 Id = 0; };

	void Open();
	bool Floor(const FVector& At, FVector& OutPoint, FVector& OutNormal) const;
	void Show(int32 Slot, const FBSScar& Scar);

	FBSCombatScars Scars;
	TArray<FSlot> Slots;
	/** Le matériau propre aux entailles manque encore (scripts du PC pas relancés) : tache de choc étirée, sans lueur. */
	bool bFallback = false;

	UPROPERTY() TArray<TObjectPtr<UDecalComponent>> Decals;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;
};
