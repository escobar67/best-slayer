#pragma once

#include "Blueprint/UserWidget.h"
#include "Core/BSFrameGuard.h"
#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "BSSaveNoticeWidget.generated.h"

/**
 * Icône « Sauvegarde », compteur d'images et messages au joueur, en bas à droite (save_indicator.gd), au-dessus des menus comme du combat.
 * Posé par UBSCoreWorldLink dans chaque monde ; lit UBSProfileSubsystem::GetNotice, ne prend ni souris ni clavier.
 */
UCLASS()
class BESTSLAYER_API UBSSaveNoticeWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FSlateFontInfo Font;
	float Spin = 0.f;
	FBSFrameRate Rate;
	double LastFrameAt = 0.0;
};
