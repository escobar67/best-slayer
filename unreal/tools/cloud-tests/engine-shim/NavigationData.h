// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "GameFramework/Actor.h"
class ANavigationData : public AActor { public: static UClass* StaticClass(); }; using FNavPathSharedPtr = TSharedPtr<struct FNavigationPath>; struct FNavLocation { FVector Location; operator FVector() const; }; struct FNavigationPath { bool IsValid() const; bool IsPartial() const; const TArray<struct FNavPathPoint>& GetPathPoints() const; double GetLength() const; }; struct FNavPathPoint : FNavLocation {}; class UNavigationQueryFilter;
