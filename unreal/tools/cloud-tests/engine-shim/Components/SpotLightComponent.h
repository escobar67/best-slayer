// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/PointLightComponent.h"
class USpotLightComponent : public UPointLightComponent { public: static UClass* StaticClass(); float InnerConeAngle, OuterConeAngle; void SetInnerConeAngle(float); void SetOuterConeAngle(float); };
