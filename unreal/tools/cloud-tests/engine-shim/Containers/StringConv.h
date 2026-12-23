// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FTCHARToUTF8 { explicit FTCHARToUTF8(const TCHAR*); FTCHARToUTF8(const TCHAR*, int32); const ANSICHAR* Get() const; int32 Length() const; }; struct FUTF8ToTCHAR { explicit FUTF8ToTCHAR(const ANSICHAR*); FUTF8ToTCHAR(const ANSICHAR*, int32); const TCHAR* Get() const; int32 Length() const; };
