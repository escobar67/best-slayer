// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/LightComponent.h"
class UDirectionalLightComponent : public ULightComponent { public: static UClass* StaticClass(); int32 ForwardShadingPriority, DynamicShadowCascades; float LightSourceAngle, DynamicShadowDistanceMovableLight; uint8 bAtmosphereSunLight : 1; void SetAtmosphereSunLight(bool); void SetAtmosphereSunLightIndex(int32); void SetForwardShadingPriority(int32); void SetDynamicShadowDistanceMovableLight(float); void SetLightSourceAngle(float); };
