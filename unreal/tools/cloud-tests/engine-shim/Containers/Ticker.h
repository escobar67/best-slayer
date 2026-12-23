// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
typedef TDelegate<bool(float)> FTickerDelegate; class FTSTicker { public: struct FDelegateHandle { bool IsValid() const; void Reset(); }; static FTSTicker& GetCoreTicker(); FDelegateHandle AddTicker(const FTickerDelegate& InDelegate, float InDelay = 0.0f); static void RemoveTicker(FDelegateHandle Handle); };
