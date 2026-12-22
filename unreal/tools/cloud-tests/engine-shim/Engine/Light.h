// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "GameFramework/Actor.h"
class ULightComponent; class ALight : public AActor { public: static UClass* StaticClass(); ULightComponent* GetLightComponent() const; };
