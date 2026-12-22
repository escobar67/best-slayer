// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "GameFramework/Info.h"
class APlayerState : public AInfo { public: static UClass* StaticClass(); FString GetPlayerName() const; int32 GetPlayerId() const; };
