// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "GameFramework/MovementComponent.h"
class APawn; class UNavMovementComponent : public UMovementComponent { public: static UClass* StaticClass(); virtual void RequestDirectMove(const FVector&, bool); virtual void StopActiveMovement(); }; class UPawnMovementComponent : public UNavMovementComponent { public: static UClass* StaticClass(); APawn* GetPawnOwner() const; virtual void AddInputVector(FVector, bool = false); FVector GetPendingInputVector() const; FVector ConsumeInputVector(); };
