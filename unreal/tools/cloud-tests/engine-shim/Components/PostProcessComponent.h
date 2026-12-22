// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/SceneComponent.h"
#include "Engine/Scene.h"
class UPostProcessComponent : public USceneComponent { public: static UClass* StaticClass(); FPostProcessSettings Settings; float Priority, BlendRadius, BlendWeight; uint8 bEnabled : 1; uint8 bUnbound : 1; };
