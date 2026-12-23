// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
using FTickerDelegate = TDelegate<bool(float)>; class FTSTicker { public: struct FDelegateHandle { bool IsValid() const; void Reset(); }; static FTSTicker& GetCoreTicker(); FDelegateHandle AddTicker(const FTickerDelegate&, float = 0.f); static void RemoveTicker(FDelegateHandle); };
