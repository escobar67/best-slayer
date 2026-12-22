// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "EnhancedInputSubsystemInterface.h"
#include "Subsystems/LocalPlayerSubsystem.h"
class UEnhancedInputLocalPlayerSubsystem : public ULocalPlayerSubsystem, public IEnhancedInputSubsystemInterface { public: static UClass* StaticClass(); };
