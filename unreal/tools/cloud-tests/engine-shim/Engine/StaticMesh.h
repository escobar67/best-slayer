// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Engine/StreamableRenderAsset.h"
class UMaterialInterface; struct FStaticMaterial { TObjectPtr<UMaterialInterface> MaterialInterface; FName MaterialSlotName; }; class UStaticMesh : public UStreamableRenderAsset { public: static UClass* StaticClass(); FBox GetBoundingBox() const; FBoxSphereBounds GetBounds() const; UMaterialInterface* GetMaterial(int32) const; const TArray<FStaticMaterial>& GetStaticMaterials() const; void SetMaterial(int32, UMaterialInterface*); int32 GetNumVertices(int32) const; int32 GetNumTriangles(int32) const; };
