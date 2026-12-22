// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/InstancedStaticMeshComponent.h"
class UHierarchicalInstancedStaticMeshComponent : public UInstancedStaticMeshComponent { public: static UClass* StaticClass(); };
