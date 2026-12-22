// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class AActor; class UPrimitiveComponent; struct FOverlapResult { bool bBlockingHit; int32 ItemIndex; AActor* GetActor() const; UPrimitiveComponent* GetComponent() const; };
