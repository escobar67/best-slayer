// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "BonePose.h"
#include "Animation/AnimCurveTypes.h"
#include "Animation/AttributesRuntime.h"
struct FAnimInstanceProxy; struct FAnimationBaseContext { FAnimInstanceProxy* AnimInstanceProxy; FAnimationBaseContext(FAnimInstanceProxy*, void* = nullptr); }; struct FPoseContext : FAnimationBaseContext { FCompactPose Pose; FBlendedCurve Curve; UE::Anim::FStackAttributeContainer CustomAttributes; FPoseContext(FAnimInstanceProxy*, bool = false); explicit FPoseContext(const FPoseContext&, bool = false); void ResetToRefPose(); };
