// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/SceneComponent.h"
class ULightComponentBase : public USceneComponent { public: static UClass* StaticClass(); float Intensity; FColor LightColor; uint8 CastShadows : 1; uint8 CastStaticShadows : 1; uint8 CastDynamicShadows : 1; uint8 bAffectsWorld : 1; float IndirectLightingIntensity; float VolumetricScatteringIntensity; int32 SamplesPerPixel; void SetCastShadows(bool); FLinearColor GetLightColor() const; void SetCastVolumetricShadow(bool); };
