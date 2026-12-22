// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Subsystems/Subsystem.h"
class UGameInstance; class UGameInstanceSubsystem : public USubsystem { public: static UClass* StaticClass(); UGameInstance* GetGameInstance() const; };
