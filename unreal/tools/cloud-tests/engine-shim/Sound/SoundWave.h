// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Sound/SoundBase.h"
class USoundWave : public USoundBase { public: static UClass* StaticClass(); uint8 bLooping : 1; int32 NumChannels; };
