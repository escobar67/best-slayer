// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FPlatformProcess { static void Sleep(float); static const TCHAR* UserSettingsDir(); };
