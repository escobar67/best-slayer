#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SpringArmComponent.h"
#include "Presentation/BSArmEase.h"
#include "BSHeroArmComponent.generated.h"

/** Bras de caméra du héros : celui d'Unreal, sans ses sauts devant un pilier (FBSArmEase, presentation.json > camera_arm). */
UCLASS(ClassGroup = (BestSlayer), meta = (BlueprintSpawnableComponent))
class BESTSLAYER_API UBSHeroArmComponent : public USpringArmComponent
{
	GENERATED_BODY()

public:
	/** Décor autour du bras, de Origin à Tip : l'axe, puis les moustaches (m). */
	FBSArmEase::FFan Feel(const FVector& Origin, const FVector& Tip) const;

protected:
	virtual FVector BlendLocations(const FVector& DesiredArmLocation, const FVector& TraceHitLocation, bool bHitSomething, float DeltaTime) override;

private:
	FBSArmEase Ease;
	FVector LastOrigin = FVector::ZeroVector;
};
