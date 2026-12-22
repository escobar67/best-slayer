// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "NavigationData.h"
class UNavigationPath : public UObject { public: static UClass* StaticClass(); TArray<FVector> PathPoints; bool IsPartial() const; bool IsValid() const; double GetPathLength() const; };
