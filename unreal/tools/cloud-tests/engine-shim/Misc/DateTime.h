// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FTimespan { double GetTotalSeconds() const; double GetTotalMilliseconds() const; static FTimespan FromSeconds(double); }; struct FDateTime { FDateTime(); FDateTime(int32, int32, int32, int32 = 0, int32 = 0, int32 = 0, int32 = 0); static FDateTime Now(); static FDateTime UtcNow(); int64 GetTicks() const; int32 GetYear() const; int64 ToUnixTimestamp() const; FString ToString() const; FString ToString(const TCHAR*) const; FString ToIso8601() const; FTimespan operator-(const FDateTime&) const; };
