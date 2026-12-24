// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FPlatformProcess { static void Sleep(float); static uint32 GetCurrentProcessId(); static void LaunchURL(const TCHAR*, const TCHAR*, FString*); static bool IsApplicationRunning(uint32); static bool IsApplicationRunning(const TCHAR*); static const TCHAR* UserSettingsDir(); };
