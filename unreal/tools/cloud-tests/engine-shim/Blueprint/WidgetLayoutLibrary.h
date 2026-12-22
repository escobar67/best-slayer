// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
class APlayerController; class UWidgetLayoutLibrary : public UBlueprintFunctionLibrary { public: static bool ProjectWorldLocationToWidgetPosition(APlayerController*, FVector, FVector2D&, bool); static float GetViewportScale(const UObject*); static FVector2D GetViewportSize(UObject*); static FVector2D GetMousePositionOnViewport(UObject*); static void RemoveAllWidgets(UObject*); };
