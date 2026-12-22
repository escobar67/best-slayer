// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/LocalLightComponent.h"
class UPointLightComponent : public ULocalLightComponent { public: static UClass* StaticClass(); uint8 bUseInverseSquaredFalloff : 1; float LightFalloffExponent, SourceRadius, SoftSourceRadius, SourceLength; void SetSourceRadius(float); void SetSoftSourceRadius(float); void SetSourceLength(float); void SetLightFalloffExponent(float); void SetUseInverseSquaredFalloff(bool); };
