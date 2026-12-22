// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct ConstructorHelpers { template <typename T> struct FObjectFinder : FGCObject { TObjectPtr<T> Object; FObjectFinder(const TCHAR*, uint32 = LOAD_None); bool Succeeded() const; void AddReferencedObjects(FReferenceCollector&) override; FString GetReferencerName() const override; }; template <typename T> struct FObjectFinderOptional { FObjectFinderOptional(const TCHAR*, uint32 = LOAD_None); T* Get(); bool Succeeded(); }; template <typename T> struct FClassFinder { TSubclassOf<T> Class; FClassFinder(const TCHAR*); bool Succeeded() const; }; };
