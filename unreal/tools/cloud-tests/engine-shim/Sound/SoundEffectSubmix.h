// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class USoundEffectPreset : public UObject { public: static UClass* StaticClass(); };
class USoundEffectSubmixPreset : public USoundEffectPreset { public: static UClass* StaticClass(); };
