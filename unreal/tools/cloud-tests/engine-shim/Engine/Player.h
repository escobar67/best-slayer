// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class APlayerController; class UPlayer : public UObject { public: static UClass* StaticClass(); TObjectPtr<APlayerController> PlayerController; };
