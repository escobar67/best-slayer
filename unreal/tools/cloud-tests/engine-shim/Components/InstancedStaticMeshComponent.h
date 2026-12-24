// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/StaticMeshComponent.h"
class UInstancedStaticMeshComponent : public UStaticMeshComponent { public: static UClass* StaticClass(); int32 AddInstance(const FTransform&, bool = false); virtual TArray<int32> AddInstances(const TArray<FTransform>&, bool, bool = false, bool = true); void SetCullDistances(int32, int32); void ClearInstances(); int32 GetInstanceCount() const; bool GetInstanceTransform(int32, FTransform&, bool = false) const; bool UpdateInstanceTransform(int32, const FTransform&, bool = false, bool = false, bool = false); int32 NumCustomDataFloats; void SetNumCustomDataFloats(int32); bool SetCustomDataValue(int32, int32, float, bool = false); bool RemoveInstance(int32); };
