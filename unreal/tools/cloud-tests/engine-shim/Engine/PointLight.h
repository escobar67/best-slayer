// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Engine/Light.h"
class APointLight : public ALight { public: static UClass* StaticClass(); };
