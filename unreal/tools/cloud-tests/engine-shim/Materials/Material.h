// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Materials/MaterialInterface.h"
enum EMaterialDomain : int { MD_Surface, MD_DeferredDecal, MD_LightFunction, MD_Volume, MD_PostProcess, MD_UI }; class UMaterial : public UMaterialInterface { public: static UClass* StaticClass(); static UMaterial* GetDefaultMaterial(EMaterialDomain); };
