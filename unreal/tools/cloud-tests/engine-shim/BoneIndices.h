// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FMeshPoseBoneIndex { int32 Index; explicit FMeshPoseBoneIndex(int32); int32 GetInt() const; bool IsValid() const; bool operator==(const FMeshPoseBoneIndex&) const; }; struct FCompactPoseBoneIndex { FCompactPoseBoneIndex(); explicit FCompactPoseBoneIndex(int32); int32 GetInt() const; bool IsValid() const; bool IsRootBone() const; bool operator==(const FCompactPoseBoneIndex&) const; bool operator!=(const FCompactPoseBoneIndex&) const; FCompactPoseBoneIndex& operator++(); }; struct FSkeletonPoseBoneIndex { explicit FSkeletonPoseBoneIndex(int32); int32 GetInt() const; }; uint32 GetTypeHash(const FCompactPoseBoneIndex&); 
