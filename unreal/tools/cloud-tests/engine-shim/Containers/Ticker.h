// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
DECLARE_DELEGATE_RetVal_OneParam(bool, FTickerDelegate, float);
class FTSTicker { public: struct FElementShim; using FDelegateHandle = TWeakPtr<FElementShim>; static FTSTicker& GetCoreTicker(); FDelegateHandle AddTicker(const FTickerDelegate&, float InDelay = 0.0f); static void RemoveTicker(FDelegateHandle Handle); };
