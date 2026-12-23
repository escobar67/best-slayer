#pragma once
#include "CoreMinimal.h"
// Module ApplicationCore : presse-papiers du système.
struct FPlatformApplicationMisc { static void ClipboardCopy(const TCHAR* Str); static void ClipboardPaste(FString& Dest); };
