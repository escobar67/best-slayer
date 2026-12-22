// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "GameFramework/Info.h"
class AGameModeBase; class AWorldSettings : public AInfo { public: static UClass* StaticClass(); float KillZ, TimeDilation; TSubclassOf<AGameModeBase> DefaultGameMode; void SetTimeDilation(float); };
