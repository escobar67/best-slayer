// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "GameFramework/Info.h"
class AGameStateBase : public AInfo { public: static UClass* StaticClass(); double GetServerWorldTimeSeconds() const; };
