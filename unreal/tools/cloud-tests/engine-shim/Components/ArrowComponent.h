// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/PrimitiveComponent.h"
class UArrowComponent : public UPrimitiveComponent { public: static UClass* StaticClass(); FColor ArrowColor; float ArrowSize; void SetArrowColor(FLinearColor); void SetArrowFColor(FColor); };
