// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Fonts/SlateFontInfo.h"
class FSlateFontMeasure { public: FVector2f Measure(const FString&, const FSlateFontInfo&, float = 1.f) const; FVector2f Measure(const TCHAR*, const FSlateFontInfo&, float = 1.f) const; FVector2f Measure(const FText&, const FSlateFontInfo&, float = 1.f) const; FVector2f Measure(FStringView, const FSlateFontInfo&, float = 1.f) const = delete; uint16 GetMaxCharacterHeight(const FSlateFontInfo&, float = 1.f) const; int16 GetBaseline(const FSlateFontInfo&, float = 1.f) const; };
