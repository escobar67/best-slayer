// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FBoneContainer; struct FBlendedCurve { void InitFrom(const FBoneContainer&); void Empty(); void LerpTo(const FBlendedCurve&, float); };
