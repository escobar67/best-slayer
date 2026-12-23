// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class USoundEffectSubmixPreset;
class UAudioMixerBlueprintLibrary : public UObject { public: static UClass* StaticClass(); static void AddMasterSubmixEffect(const UObject* WorldContextObject, USoundEffectSubmixPreset* SubmixEffectPreset); static void RemoveMasterSubmixEffect(const UObject* WorldContextObject, USoundEffectSubmixPreset* SubmixEffectPreset); static void ClearMasterSubmixEffects(const UObject* WorldContextObject); };
