// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
class UKismetMathLibrary : public UBlueprintFunctionLibrary { public: static FRotator FindLookAtRotation(const FVector&, const FVector&); static double MapRangeClamped(double, double, double, double, double); static double Ease(double, double, double, int, double = 2, int32 = 2); static FRotator MakeRotFromX(const FVector&); static FVector RandomPointInBoundingBox(FVector, FVector); };
