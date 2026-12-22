// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/MeshComponent.h"
class UStaticMesh; class UStaticMeshComponent : public UMeshComponent { public: static UClass* StaticClass(); virtual bool SetStaticMesh(UStaticMesh*); UStaticMesh* GetStaticMesh() const; void GetLocalBounds(FVector&, FVector&) const; void SetForcedLodModel(int32); };
