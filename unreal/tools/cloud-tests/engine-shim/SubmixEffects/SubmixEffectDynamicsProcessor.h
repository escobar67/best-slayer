// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
#include "Sound/SoundEffectSubmix.h"
enum class ESubmixEffectDynamicsProcessorType : uint8 { Compressor = 0, Limiter, Expander, Gate, UpwardsCompressor, Count };
enum class ESubmixEffectDynamicsPeakMode : uint8 { MeanSquared = 0, RootMeanSquared, Peak, Count };
struct FSubmixEffectDynamicsProcessorSettings { ESubmixEffectDynamicsPeakMode PeakMode; ESubmixEffectDynamicsProcessorType DynamicsProcessorType; float LookAheadMsec; float AttackTimeMsec; float ReleaseTimeMsec; float ThresholdDb; float Ratio; float KneeBandwidthDb; float InputGainDb; float OutputGainDb; uint8 bChannelLinked : 1; uint8 bAnalogMode : 1; uint8 bBypass : 1; };
class USubmixEffectDynamicsProcessorPreset : public USoundEffectSubmixPreset { public: static UClass* StaticClass(); void SetSettings(const FSubmixEffectDynamicsProcessorSettings& InSettings); };
