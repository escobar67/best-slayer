// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Engine/Attenuation.h"
enum class EReverbSendMethod : uint8 { Linear, CustomCurve, Manual };
struct FSoundAttenuationSettings : FBaseAttenuationSettings { uint8 bEnableReverbSend : 1; EReverbSendMethod ReverbSendMethod; float ManualReverbSendLevel, ReverbWetLevelMin, ReverbWetLevelMax, ReverbDistanceMin, ReverbDistanceMax; uint8 bAttenuate : 1; uint8 bSpatialize : 1; uint8 bAttenuateWithLPF : 1; uint8 bEnableListenerFocus : 1; uint8 bEnableOcclusion : 1; float LPFRadiusMin, LPFRadiusMax, LPFFrequencyAtMin, LPFFrequencyAtMax; float StereoSpread, NonSpatializedRadiusStart, NonSpatializedRadiusEnd, OmniRadius_Shim; }; class USoundAttenuation : public UObject { public: static UClass* StaticClass(); FSoundAttenuationSettings Attenuation; };
