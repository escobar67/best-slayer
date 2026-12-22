// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/LightComponentBase.h"
class UTextureCube; enum ESkyLightSourceType : int { SLS_CapturedScene, SLS_SpecifiedCubemap }; class USkyLightComponent : public ULightComponentBase { public: static UClass* StaticClass(); uint8 bRealTimeCapture : 1; TEnumAsByte<ESkyLightSourceType> SourceType; uint8 bLowerHemisphereIsBlack : 1; FLinearColor LowerHemisphereColor; void SetIntensity(float); void SetLightColor(FLinearColor); void SetLowerHemisphereColor(const FLinearColor&); void SetCubemap(UTextureCube*); void RecaptureSky(); void SetIndirectLightingIntensity(float); void SetVolumetricScatteringIntensity(float); };
