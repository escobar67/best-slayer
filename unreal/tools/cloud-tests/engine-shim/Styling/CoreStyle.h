// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "SlateCore.h"
#include "Fonts/SlateFontInfo.h"
class ISlateStyle { public: const FSlateBrush* GetBrush(const FName, const ANSICHAR* = nullptr) const; FSlateFontInfo GetFontStyle(const FName, const ANSICHAR* = nullptr) const; template <typename T> const T& GetWidgetStyle(const FName) const; }; class FCoreStyle { public: static const ISlateStyle& Get(); static FSlateFontInfo GetDefaultFontStyle(const FName, const float, const FFontOutlineSettings& = FFontOutlineSettings()); };
