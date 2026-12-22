// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FCollisionShape { FCollisionShape(); static FCollisionShape MakeBox(const FVector&); static FCollisionShape MakeSphere(const float); static FCollisionShape MakeCapsule(const float, const float); static FCollisionShape MakeCapsule(const FVector&); bool IsNearlyZero() const; };
