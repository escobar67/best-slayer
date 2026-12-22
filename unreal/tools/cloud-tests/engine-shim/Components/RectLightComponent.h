// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/LocalLightComponent.h"
class URectLightComponent : public ULocalLightComponent { public: static UClass* StaticClass(); float SourceWidth, SourceHeight; void SetSourceWidth(float); void SetSourceHeight(float); };
