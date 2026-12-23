// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Materials/MaterialInstance.h"
class UTexture; class UMaterialInstanceDynamic : public UMaterialInstance { public: static UClass* StaticClass(); static UMaterialInstanceDynamic* Create(UMaterialInterface*, UObject*); static UMaterialInstanceDynamic* Create(UMaterialInterface*, UObject*, FName); void SetScalarParameterValue(FName, float); void SetVectorParameterValue(FName, FLinearColor); void SetTextureParameterValue(FName, UTexture*); FLinearColor K2_GetVectorParameterValue(FName); void K2_CopyMaterialInstanceParameters(UMaterialInterface*, bool = false); };
