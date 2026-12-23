// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Engine/DataAsset.h"
#include "EnhancedActionKeyMapping.h"
class UInputMappingContext : public UDataAsset { public: static UClass* StaticClass(); FEnhancedActionKeyMapping& MapKey(const UInputAction*, FKey); void UnmapKey(const UInputAction*, FKey); void UnmapAllKeysFromAction(const UInputAction*); void UnmapAll(); const TArray<FEnhancedActionKeyMapping>& GetMappings() const; };
