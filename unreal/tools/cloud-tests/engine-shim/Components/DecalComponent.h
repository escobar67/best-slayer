// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/SceneComponent.h"
class UMaterialInterface; class UMaterialInstanceDynamic; class UDecalComponent : public USceneComponent { public: static UClass* StaticClass(); int32 SortOrder; float FadeScreenSize; FVector DecalSize; FLinearColor DecalColor; void SetDecalMaterial(UMaterialInterface*); UMaterialInterface* GetDecalMaterial() const; UMaterialInstanceDynamic* CreateDynamicMaterialInstance(); void SetFadeScreenSize(float); void SetSortOrder(int32); void SetDecalColor(const FLinearColor&); void SetFadeOut(float, float, bool = true); };
