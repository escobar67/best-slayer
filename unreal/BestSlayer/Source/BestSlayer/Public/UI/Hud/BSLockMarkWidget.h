#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "UI/Hud/BSRunHudFocus.h"
#include "BSLockMarkWidget.generated.h"

class APlayerController;
class UBSHeroLockComponent;

/**
 * Dessine la pince de la cible verrouillée (FBSLockMark). Elle bat aussi le rythme de l'arme : ouverte avant l'impact, serrée
 * quand la fenêtre du coup juste se ferme, blanche s'il est réussi. Posé et retiré par UBSHeroLockComponent, sous le HUD.
 */
UCLASS()
class BESTSLAYER_API UBSLockMarkWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<const UBSHeroLockComponent> Source;
	/** Place de la pince dans une image de Size pixels, en base 1080 ; OutAlpha et OutOpen : sa prise. bOn faux : rien à dessiner. */
	static FBSLockSpot Spot(const UBSHeroLockComponent& Held, const APlayerController& Player, const FVector2f& Size, float* OutAlpha = nullptr, float* OutOpen = nullptr);

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FBSRunHudFocus Pulse;
};
