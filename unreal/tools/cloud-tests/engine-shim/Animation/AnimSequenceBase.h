// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Animation/AnimationAsset.h"
#include "Animation/AnimTypes.h"
struct FAnimationPoseData; class UAnimSequenceBase : public UAnimationAsset { public: static UClass* StaticClass(); float RateScale; virtual void GetAnimationPose(FAnimationPoseData&, const struct FAnimExtractContext&) const = 0; virtual int32 GetNumberOfSampledKeys() const; };
