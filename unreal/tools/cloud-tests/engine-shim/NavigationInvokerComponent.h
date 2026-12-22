// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/ActorComponent.h"
class UNavigationInvokerComponent : public UActorComponent { public: static UClass* StaticClass(); void SetGenerationRadii(const float, const float); };
