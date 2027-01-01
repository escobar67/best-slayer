// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FApp { static double GetDeltaTime(); static double GetCurrentTime(); static void SetUseFixedTimeStep(bool); static void SetFixedDeltaTime(double); static const TCHAR* GetProjectName(); static bool CanEverRender(); static bool IsUnattended(); static float GetUnfocusedVolumeMultiplier(); static void SetUnfocusedVolumeMultiplier(float); };
