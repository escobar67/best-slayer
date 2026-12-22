// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/SceneComponent.h"
class USkyAtmosphereComponent : public USceneComponent { public: static UClass* StaticClass(); float MieScatteringScale, RayleighScatteringScale; void SetMieScatteringScale(float); void SetRayleighScatteringScale(float); void SetSkyLuminanceFactor(FLinearColor); };
