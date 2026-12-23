// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class UInputMappingContext; struct FModifyContextOptions { uint8 bIgnoreAllPressedKeysUntilRelease : 1; uint8 bForceImmediately : 1; }; class IEnhancedInputSubsystemInterface { public: virtual ~IEnhancedInputSubsystemInterface(); virtual void AddMappingContext(const UInputMappingContext*, int32, const FModifyContextOptions& = FModifyContextOptions()); virtual void RemoveMappingContext(const UInputMappingContext*, const FModifyContextOptions& = FModifyContextOptions()); virtual void ClearAllMappings(); void RequestRebuildControlMappings(const FModifyContextOptions& = FModifyContextOptions()); bool HasMappingContext(const UInputMappingContext*) const; };
