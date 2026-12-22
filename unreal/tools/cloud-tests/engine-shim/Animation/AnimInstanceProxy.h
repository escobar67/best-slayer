// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Animation/AnimInstance.h"
#include "BoneContainer.h"
struct FPoseContext; struct FAnimInstanceProxy { FAnimInstanceProxy(); FAnimInstanceProxy(UAnimInstance*); virtual ~FAnimInstanceProxy(); const FBoneContainer& GetRequiredBones() const; USkeletalMeshComponent* GetSkelMeshComponent() const; float GetDeltaSeconds() const; UObject* GetAnimInstanceObject(); protected: virtual void Initialize(UAnimInstance* InAnimInstance); virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds); virtual void Update(float DeltaSeconds); virtual bool Evaluate(FPoseContext& Output); virtual void PostUpdate(UAnimInstance*) const; virtual void CacheBones(); };
