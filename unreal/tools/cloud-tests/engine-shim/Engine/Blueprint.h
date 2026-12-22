// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class UBlueprint : public UObject { public: static UClass* StaticClass(); TSubclassOf<UObject> GeneratedClass; };
