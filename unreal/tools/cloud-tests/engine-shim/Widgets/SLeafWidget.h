// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Widgets/DeclarativeSyntaxSupport.h"
class SLeafWidget : public SWidget { public: virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override = 0; };
