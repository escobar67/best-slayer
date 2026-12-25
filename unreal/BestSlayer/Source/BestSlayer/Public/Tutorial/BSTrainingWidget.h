#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "UI/Menus/BSTextFit.h"
#include "BSTrainingWidget.generated.h"

class IBSTrainingOverlay;
class UBSMenuTextures;

/** Affichage permanent du tutoriel et de l'Entraînement (IBSTrainingOverlay), dessiné en C++, sans focus ni clic. */
UCLASS()
class BESTSLAYER_API UBSTrainingWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UBSMenuTextures* InTextures) { Textures = InTextures; }
	void SetView(const TSharedPtr<IBSTrainingOverlay>& InView) { View = InView; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	UPROPERTY(Transient) TObjectPtr<UBSMenuTextures> Textures;
	TSharedPtr<IBSTrainingOverlay> View;
	/** Mise en page des textes agrandis, d'une image à l'autre. */
	mutable FBSTextFit::FMemory TextRoom;
};
