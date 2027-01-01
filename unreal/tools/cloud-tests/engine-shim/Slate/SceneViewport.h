// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "UnrealClient.h"
class FSceneViewport : public FViewport { public: void SetGammaOverride(const float InGammaOverride); };
