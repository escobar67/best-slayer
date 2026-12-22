// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "BoneIndices.h"
#include "Engine/SkinnedAsset.h"
struct FBoneContainer { bool IsValid() const; int32 GetPoseBoneIndexForBoneName(const FName&) const; FCompactPoseBoneIndex MakeCompactPoseIndex(const FMeshPoseBoneIndex&) const; FMeshPoseBoneIndex MakeMeshPoseIndex(const FCompactPoseBoneIndex&) const; FCompactPoseBoneIndex GetParentBoneIndex(const FCompactPoseBoneIndex&) const; int32 GetCompactPoseNumBones() const; const FReferenceSkeleton& GetReferenceSkeleton() const; const FTransform& GetRefPoseTransform(const FCompactPoseBoneIndex&) const; };
