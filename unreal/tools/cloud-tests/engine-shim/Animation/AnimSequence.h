// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Animation/AnimSequenceBase.h"
struct FDeltaTimeRecord {}; struct FAnimExtractContext { FAnimExtractContext(); explicit FAnimExtractContext(double, bool = false, FDeltaTimeRecord = {}, bool = false); double CurrentTime; bool bExtractRootMotion, bLooping; }; class UAnimSequence : public UAnimSequenceBase { public: static UClass* StaticClass(); bool bEnableRootMotion, bForceRootLock; virtual void GetAnimationPose(FAnimationPoseData&, const FAnimExtractContext&) const override; void GetBonePose(FAnimationPoseData&, const FAnimExtractContext&, bool = false) const; };
