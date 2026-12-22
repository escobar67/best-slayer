// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class UDataAsset : public UObject { public: static UClass* StaticClass(); }; class UPrimaryDataAsset : public UDataAsset { public: static UClass* StaticClass(); };
