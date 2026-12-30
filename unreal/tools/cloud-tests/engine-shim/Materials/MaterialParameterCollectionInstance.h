// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
class UMaterialParameterCollectionInstance : public UObject { public: static UClass* StaticClass(); bool SetScalarParameterValue(FName, float); bool GetScalarParameterValue(FName, float&) const; };
