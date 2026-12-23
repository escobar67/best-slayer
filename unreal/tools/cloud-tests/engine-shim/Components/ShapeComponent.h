// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/PrimitiveComponent.h"
class UShapeComponent : public UPrimitiveComponent { public: static UClass* StaticClass(); FColor ShapeColor; uint8 bDynamicObstacle : 1; };
