// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FCompositeFont; struct FFontOutlineSettings { int32 OutlineSize; FLinearColor OutlineColor; FFontOutlineSettings(); FFontOutlineSettings(int32, FLinearColor = FLinearColor::Black); };
struct FSlateFontInfo { TObjectPtr<const UObject> FontObject; TSharedPtr<const FCompositeFont> CompositeFont; FName TypefaceFontName; float Size; int32 LetterSpacing; float SkewAmount; FFontOutlineSettings OutlineSettings; FSlateFontInfo(); FSlateFontInfo(TSharedPtr<const FCompositeFont>, const float, const FName& = NAME_None, const FFontOutlineSettings& = FFontOutlineSettings()); FSlateFontInfo(const UObject*, const float, const FName& = NAME_None, const FFontOutlineSettings& = FFontOutlineSettings()); [[deprecated("FSlateFontInfo(nom de fichier) est obsolète (C4996 vu sur le PC)")]] FSlateFontInfo(const FString&, float); bool HasValidFont() const; };
