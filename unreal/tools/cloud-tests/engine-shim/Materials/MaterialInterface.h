// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
class UMaterial; class UMaterialInterface : public UObject { public: static UClass* StaticClass(); UMaterial* GetMaterial(); const UMaterial* GetMaterial() const; bool GetScalarParameterValue(const struct FHashedMaterialParameterInfo&, float&, bool = false) const; EBlendMode GetBlendMode() const; };
