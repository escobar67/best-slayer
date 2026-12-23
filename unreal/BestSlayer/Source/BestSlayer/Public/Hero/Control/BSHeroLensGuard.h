#pragma once

#include "Camera/CameraModifier.h"
#include "CoreMinimal.h"
#include "BSHeroLensGuard.generated.h"

class UBSHeroLensComponent;

/**
 * Garde des murs, au tout dernier moment avant l'image : toutes les secousses sont alors posées, celle du héros comme
 * celle des boss (UBSBossStage, écart C14). Posée toute seule par UBSHeroLensComponent sur la caméra du joueur local.
 */
UCLASS(Transient, NotBlueprintable)
class BESTSLAYER_API UBSHeroLensGuard : public UCameraModifier
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<UBSHeroLensComponent> Lens;

	virtual bool ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV) override;
};
