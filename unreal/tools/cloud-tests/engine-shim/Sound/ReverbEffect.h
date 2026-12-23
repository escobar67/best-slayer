// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class UReverbEffect : public UObject { public: static UClass* StaticClass(); float Density; float Diffusion; float Gain; float GainHF; float DecayTime; float DecayHFRatio; float ReflectionsGain; float ReflectionsDelay; float LateGain; float LateDelay; float AirAbsorptionGainHF; float RoomRolloffFactor; };
