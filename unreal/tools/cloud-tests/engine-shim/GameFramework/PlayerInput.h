// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
struct FKeyBind { FKey Key; FString Command; uint8 Control : 1; uint8 Shift : 1; uint8 Alt : 1; uint8 Cmd : 1; uint8 bDisabled : 1; }; class UPlayerInput : public UObject { public: static UClass* StaticClass(); TArray<FKeyBind> DebugExecBindings; };
