// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Engine/DataAsset.h"
#include "InputActionValue.h"
#include "InputTriggers.h"
#include "InputModifiers.h"
class UInputAction : public UDataAsset { public: static UClass* StaticClass(); EInputActionValueType ValueType; bool bTriggerWhenPaused, bConsumeInput; TArray<TObjectPtr<UInputTrigger>> Triggers; TArray<TObjectPtr<UInputModifier>> Modifiers; }; struct FInputActionInstance { FInputActionValue GetValue() const; float GetElapsedTime() const; };
