// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Styling/CoreStyle.h"
class FAppStyle { public: static const ISlateStyle& Get(); static const FSlateBrush* GetBrush(const FName); };
