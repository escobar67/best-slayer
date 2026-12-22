// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "GameFramework/Actor.h"
class UCameraComponent; class ACameraActor : public AActor { public: static UClass* StaticClass(); UCameraComponent* GetCameraComponent() const; };
