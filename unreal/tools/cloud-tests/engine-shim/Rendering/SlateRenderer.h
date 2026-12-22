// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "SlateCore.h"
class FSlateFontMeasure; class FSlateRenderer { public: TSharedRef<FSlateFontMeasure> GetFontMeasureService() const; virtual FSlateResourceHandle GetResourceHandle(const FSlateBrush&); FSlateResourceHandle GetResourceHandle(const FSlateBrush&, FVector2f, float); };
