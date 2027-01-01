// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
namespace Scalability { struct FQualityLevels { float ResolutionQuality; int32 ViewDistanceQuality, AntiAliasingQuality, ShadowQuality, GlobalIlluminationQuality, ReflectionQuality, PostProcessQuality, TextureQuality, EffectsQuality, FoliageQuality, ShadingQuality, LandscapeQuality; void SetFromSingleQualityLevel(int32); }; void SetQualityLevels(const FQualityLevels&, bool bForce = false); FQualityLevels GetQualityLevels(); }
