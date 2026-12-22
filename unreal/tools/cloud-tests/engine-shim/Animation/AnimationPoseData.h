// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "BonePose.h"
#include "Animation/AnimCurveTypes.h"
#include "Animation/AttributesRuntime.h"
struct FAnimationPoseData { FAnimationPoseData(struct FPoseContext&); FAnimationPoseData(FCompactPose&, FBlendedCurve&, UE::Anim::FStackAttributeContainer&); FCompactPose& GetPose(); FBlendedCurve& GetCurve(); };
