// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/LightComponent.h"
class ULocalLightComponent : public ULightComponent { public: static UClass* StaticClass(); ELightUnits IntensityUnits; float AttenuationRadius; void SetAttenuationRadius(float); void SetIntensityUnits(ELightUnits); };
