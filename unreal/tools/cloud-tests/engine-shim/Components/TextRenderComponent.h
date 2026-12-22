// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/PrimitiveComponent.h"
class UFont;
enum EHorizTextAligment : int { EHTA_Left, EHTA_Center, EHTA_Right }; enum EVerticalTextAligment : int { EVRTA_TextTop, EVRTA_TextCenter, EVRTA_TextBottom, EVRTA_QuadTop };
class UTextRenderComponent : public UPrimitiveComponent { public: static UClass* StaticClass(); FText Text; TObjectPtr<UMaterialInterface> TextMaterial; TObjectPtr<UFont> Font; TEnumAsByte<EHorizTextAligment> HorizontalAlignment; TEnumAsByte<EVerticalTextAligment> VerticalAlignment; FColor TextRenderColor; float XScale, YScale, WorldSize; void SetText(const FText&); void SetTextMaterial(UMaterialInterface*); void SetFont(UFont*); void SetHorizontalAlignment(EHorizTextAligment); void SetVerticalAlignment(EVerticalTextAligment); void SetTextRenderColor(FColor); void SetXScale(float); void SetYScale(float); void SetWorldSize(float); FVector GetTextLocalSize() const; FVector GetTextWorldSize() const; };
