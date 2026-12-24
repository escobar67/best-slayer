// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/SceneComponent.h"
struct FExponentialHeightFogData { float FogDensity, FogHeightFalloff, FogHeightOffset; };
class UExponentialHeightFogComponent : public USceneComponent { public: static UClass* StaticClass(); FExponentialHeightFogData SecondFogData; float FogDensity, FogHeightFalloff, FogMaxOpacity, StartDistance; FLinearColor FogInscatteringLuminance; FColor VolumetricFogAlbedo; void SetFogDensity(float); void SetFogHeightFalloff(float); void SetFogMaxOpacity(float); void SetFogInscatteringColor(FLinearColor); void SetStartDistance(float); void SetFogCutoffDistance(float); void SetVolumetricFog(bool); void SetVolumetricFogScatteringDistribution(float); void SetVolumetricFogExtinctionScale(float); void SetVolumetricFogAlbedo(FColor); void SetVolumetricFogEmissive(FLinearColor); void SetVolumetricFogDistance(float); };
