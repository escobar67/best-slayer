// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Engine/Attenuation.h"
struct FSoundAttenuationSettings : FBaseAttenuationSettings { uint8 bAttenuate : 1; uint8 bSpatialize : 1; uint8 bAttenuateWithLPF : 1; uint8 bEnableListenerFocus : 1; uint8 bEnableOcclusion : 1; float LPFRadiusMin, LPFRadiusMax, LPFFrequencyAtMin, LPFFrequencyAtMax; float StereoSpread, NonSpatializedRadiusStart, NonSpatializedRadiusEnd, OmniRadius_Shim; }; class USoundAttenuation : public UObject { public: static UClass* StaticClass(); FSoundAttenuationSettings Attenuation; };
