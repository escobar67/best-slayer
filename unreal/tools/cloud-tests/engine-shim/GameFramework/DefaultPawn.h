// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "GameFramework/Pawn.h"
class ADefaultPawn : public APawn { public: static UClass* StaticClass(); uint8 bAddDefaultMovementBindings : 1; };
