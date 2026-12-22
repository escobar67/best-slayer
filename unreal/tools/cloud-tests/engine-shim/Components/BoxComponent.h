// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/ShapeComponent.h"
class UBoxComponent : public UShapeComponent { public: static UClass* StaticClass(); void InitBoxExtent(const FVector&); void SetBoxExtent(FVector, bool = true); FVector GetScaledBoxExtent() const; FVector GetUnscaledBoxExtent() const; };
