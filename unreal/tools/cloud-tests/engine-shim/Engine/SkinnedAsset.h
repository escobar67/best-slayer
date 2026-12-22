// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Engine/StreamableRenderAsset.h"
struct FReferenceSkeleton { int32 GetNum() const; int32 GetRawBoneNum() const; int32 FindBoneIndex(const FName&) const; FName GetBoneName(int32) const; int32 GetParentIndex(int32) const; const TArray<FTransform>& GetRefBonePose() const; }; class USkinnedAsset : public UStreamableRenderAsset { public: static UClass* StaticClass(); };
