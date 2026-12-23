// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class UConsole : public UObject { public: static UClass* StaticClass(); virtual bool ConsoleActive() const; };
