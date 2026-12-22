// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/StaticMeshComponent.h"
class UInstancedStaticMeshComponent : public UStaticMeshComponent { public: static UClass* StaticClass(); int32 AddInstance(const FTransform&, bool = false); void ClearInstances(); int32 GetInstanceCount() const; bool UpdateInstanceTransform(int32, const FTransform&, bool = false, bool = false, bool = false); int32 NumCustomDataFloats; void SetNumCustomDataFloats(int32); bool SetCustomDataValue(int32, int32, float, bool = false); bool RemoveInstance(int32); };
