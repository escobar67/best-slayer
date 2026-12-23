// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FPlatformMisc { static void RequestExit(bool Force, const TCHAR* CallSite = nullptr); static void RequestExitWithStatus(bool, uint8, const TCHAR* = nullptr); static FString GetEnvironmentVariable(const TCHAR*); static FString GetDefaultLocale(); };
