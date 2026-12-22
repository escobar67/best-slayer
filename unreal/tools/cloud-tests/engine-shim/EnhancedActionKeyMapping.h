// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "InputCoreTypes.h"
#include "InputTriggers.h"
#include "InputModifiers.h"
class UInputAction; struct FEnhancedActionKeyMapping { TArray<TObjectPtr<UInputTrigger>> Triggers; TArray<TObjectPtr<UInputModifier>> Modifiers; TObjectPtr<const UInputAction> Action; FKey Key; };
