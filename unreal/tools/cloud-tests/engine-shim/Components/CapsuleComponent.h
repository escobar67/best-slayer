// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/ShapeComponent.h"
class UCapsuleComponent : public UShapeComponent { public: static UClass* StaticClass(); void InitCapsuleSize(float, float); void SetCapsuleSize(float, float, bool = true); void SetCapsuleHalfHeight(float, bool = true); void SetCapsuleRadius(float, bool = true); float GetScaledCapsuleHalfHeight() const; float GetScaledCapsuleRadius() const; float GetUnscaledCapsuleHalfHeight() const; float GetUnscaledCapsuleRadius() const; void GetScaledCapsuleSize(float&, float&) const; };
