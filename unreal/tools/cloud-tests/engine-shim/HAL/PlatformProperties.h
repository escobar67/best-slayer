// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FPlatformProperties { static bool RequiresCookedData(); static const char* PlatformName(); };
