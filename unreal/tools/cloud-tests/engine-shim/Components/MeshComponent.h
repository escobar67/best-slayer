// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/PrimitiveComponent.h"
class UMeshComponent : public UPrimitiveComponent { public: static UClass* StaticClass(); TArray<TObjectPtr<UMaterialInterface>> OverrideMaterials; void SetOverlayMaterial(UMaterialInterface*); UMaterialInterface* GetOverlayMaterial() const; void SetOverlayMaterialMaxDrawDistance(float); TArray<UMaterialInterface*> GetMaterials() const; TArray<FName> GetMaterialSlotNames() const; int32 GetMaterialIndex(FName) const; void SetScalarParameterValueOnMaterials(const FName, const float); void SetVectorParameterValueOnMaterials(const FName, const FVector); virtual void EmptyOverrideMaterials(); };
