// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class UNavigationSystemBase : public UObject { public: static UClass* StaticClass(); }; namespace FNavigationSystem { template <typename T> T* GetCurrent(UWorld*); template <typename T> const T* GetCurrent(const UWorld*); }
