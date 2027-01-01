#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "BSExecutionSignWidget.generated.h"

/** Pose FBSExecutionSign sur le boss à exécuter. Créé et tenu par UBSBossExecutionStage, sous le HUD. */
UCLASS()
class BESTSLAYER_API UBSExecutionSignWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};
