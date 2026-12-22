// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class AActor; struct FAIRequestID { FString ToString() const; }; struct FAIMoveRequest { FAIMoveRequest(); FAIMoveRequest(const AActor*); FAIMoveRequest(const FVector&); };
