#include "Tutorial/BSTrainingWidget.h"

#include "Kismet/GameplayStatics.h"
#include "Tutorial/BSTrainingDraw.h"
#include "UI/BSComfort.h"
#include "UI/Menus/BSKeyGlyph.h"
#include "UI/Menus/BSMenuSlateCanvas.h"
#include "UI/Menus/BSMenuWidget.h"

void UBSTrainingWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UBSTrainingWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// En pause, une action cochée ou la bannière de fin attend le retour du joueur
	if (View.IsValid() && !UGameplayStatics::IsGamePaused(this))
	{
		View->Tick(FMath::Min(InDeltaTime, 0.05f));
	}
}

int32 UBSTrainingWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Base = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (!View.IsValid())
	{
		return Base;
	}
	FBSMenuSlateCanvas Canvas(OutDrawElements, Base, AllottedGeometry, Textures);
	BSKeyGlyph::SetPadShown(View->Env.bPad);
	const FBSComfort Comfort = BSComfort::Get();
	FBSTextFit::Run(Canvas, Comfort.TextScale, Comfort.bContrast, TextRoom, [this](IBSMenuCanvas& C) { View->Paint(C); });
	return Canvas.LastLayer();
}
