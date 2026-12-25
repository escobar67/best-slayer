#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "BSLockMarkWidget.generated.h"

class UBSHeroLockComponent;

/** Dessine la pince de la cible verrouillée (FBSLockMark). Posé et retiré par UBSHeroLockComponent, sous le HUD. */
UCLASS()
class BESTSLAYER_API UBSLockMarkWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<const UBSHeroLockComponent> Source;

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};
