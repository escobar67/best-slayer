// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"

struct FCoreUObjectDelegates { static TMulticastDelegate<void(class UWorld*)> PostLoadMapWithWorld; static TMulticastDelegate<void(const FString&)> PreLoadMap; };
