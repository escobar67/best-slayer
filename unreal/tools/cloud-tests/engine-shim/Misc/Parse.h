// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FParse { static bool Param(const TCHAR*, const TCHAR*); static bool Value(const TCHAR*, const TCHAR*, FString&, bool = true); static bool Value(const TCHAR*, const TCHAR*, int32&); static bool Value(const TCHAR*, const TCHAR*, uint32&); static bool Value(const TCHAR*, const TCHAR*, float&); static bool Value(const TCHAR*, const TCHAR*, FName&); static bool Bool(const TCHAR*, const TCHAR*, bool&); static uint32 HexDigit(TCHAR); static uint32 HexNumber(const TCHAR*); };
