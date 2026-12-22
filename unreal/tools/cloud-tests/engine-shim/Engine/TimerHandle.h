// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FTimerHandle { bool IsValid() const; void Invalidate(); bool operator==(const FTimerHandle&) const; };
