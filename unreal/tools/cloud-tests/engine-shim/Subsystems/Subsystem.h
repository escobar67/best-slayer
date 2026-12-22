// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class FSubsystemCollectionBase { public: template <typename T> T* InitializeDependency(); class USubsystem* InitializeDependency(TSubclassOf<USubsystem>); }; class USubsystem : public UObject { public: static UClass* StaticClass(); virtual bool ShouldCreateSubsystem(UObject* Outer) const; virtual void Initialize(FSubsystemCollectionBase& Collection); virtual void Deinitialize(); };
