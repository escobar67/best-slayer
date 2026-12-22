// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "BonePose.h"
#include "Animation/AnimationPoseData.h"
class FAnimationRuntime { public: static void BlendTwoPosesTogether(const FAnimationPoseData&, const FAnimationPoseData&, const float, FAnimationPoseData&); static void ConvertPoseToMeshSpace(FCompactPose&); };
