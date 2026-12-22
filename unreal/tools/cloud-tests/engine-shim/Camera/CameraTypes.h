// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Engine/Scene.h"
struct FMinimalViewInfo { FVector Location; FRotator Rotation; float FOV, DesiredFOV, AspectRatio; FPostProcessSettings PostProcessSettings; float PostProcessBlendWeight; };
