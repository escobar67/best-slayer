// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "GameFramework/Volume.h"
#include "Engine/Scene.h"
class APostProcessVolume : public AVolume { public: static UClass* StaticClass(); FPostProcessSettings Settings; uint8 bUnbound : 1; float Priority; };
