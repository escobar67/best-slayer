// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/Widget.h"
class UBackgroundBlur : public UWidget { public: static UClass* StaticClass(); void SetBlurStrength(float); void SetBlurRadius(int32); };
