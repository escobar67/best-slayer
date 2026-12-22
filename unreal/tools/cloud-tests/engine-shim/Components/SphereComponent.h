// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/ShapeComponent.h"
class USphereComponent : public UShapeComponent { public: static UClass* StaticClass(); void InitSphereRadius(float); void SetSphereRadius(float, bool = true); float GetScaledSphereRadius() const; float GetUnscaledSphereRadius() const; };
