// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "GameFramework/Actor.h"
class APlayerStart : public AActor { public: static UClass* StaticClass(); FName PlayerStartTag; };
