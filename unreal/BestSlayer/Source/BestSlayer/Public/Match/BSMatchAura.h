#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Match/BSMatchShow.h"
#include "BSMatchAura.generated.h"

class ACharacter;
class UPointLightComponent;

/** Aura permanente des transformations du héros : braises, lueur et taille du corps. Présentation seulement. */
UCLASS(ClassGroup = (BestSlayer))
class BESTSLAYER_API UBSMatchAuraComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSMatchAuraComponent();

	/** Transformation gagnée par Hero : gerbe de lumière, puis braises et lueur à sa couleur. Scale agrandit le corps. */
	static void Gain(ACharacter& Hero, const FLinearColor& Color, float Scale);

	/** Lueur choisie au Foyer, chez le joueur local seulement ; Tints vide : aucune. */
	static void Wear(ACharacter& Hero, const TArray<FLinearColor>& Tints);

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	FVector Feet() const;
	static UBSMatchAuraComponent& Ensure(ACharacter& Hero);
	/** Une clé par héros : la lueur d'un allié n'efface pas la tienne. */
	FName DrawKey() const;

	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Lamp;
	FBSMatchAura Aura;
	float CandelaPerEnergy = 12.f;
};
