// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FPlatformTime { static double Seconds(); static uint32 Cycles(); static uint64 Cycles64(); static float ToMilliseconds(uint32); static double ToMilliseconds64(uint64); };
