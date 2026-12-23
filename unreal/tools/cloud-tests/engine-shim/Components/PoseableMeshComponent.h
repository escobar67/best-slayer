// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/SkinnedMeshComponent.h"
class USkeletalMeshComponent;
class UPoseableMeshComponent : public USkinnedMeshComponent { public: static UClass* StaticClass(); TArray<FTransform> BoneSpaceTransforms; void CopyPoseFromSkeletalComponent(USkeletalMeshComponent*); virtual void RefreshBoneTransforms(FActorComponentTickFunction* = nullptr); };
