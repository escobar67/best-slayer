// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Engine/SkinnedAsset.h"
class USkeleton; class UMaterialInterface; struct FSkeletalMaterial { TObjectPtr<UMaterialInterface> MaterialInterface; FName MaterialSlotName; }; class USkeletalMesh : public USkinnedAsset { public: static UClass* StaticClass(); FBoxSphereBounds GetBounds() const; FBoxSphereBounds GetImportedBounds() const; const TArray<FSkeletalMaterial>& GetMaterials() const; USkeleton* GetSkeleton(); const USkeleton* GetSkeleton() const; const FReferenceSkeleton& GetRefSkeleton() const; };
