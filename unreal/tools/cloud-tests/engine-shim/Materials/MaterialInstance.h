// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Materials/MaterialInterface.h"
class UMaterialInstance : public UMaterialInterface { public: static UClass* StaticClass(); TObjectPtr<UMaterialInterface> Parent; };
