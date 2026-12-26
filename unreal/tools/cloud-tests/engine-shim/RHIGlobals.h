// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FRHIGlobals { struct FRayTracing { bool Supported = false; } RayTracing; }; extern FRHIGlobals GRHIGlobals;
#define GRHISupportsRayTracing GRHIGlobals.RayTracing.Supported
