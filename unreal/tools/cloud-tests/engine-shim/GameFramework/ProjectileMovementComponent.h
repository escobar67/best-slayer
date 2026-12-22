// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "GameFramework/MovementComponent.h"
class UProjectileMovementComponent : public UMovementComponent { public: static UClass* StaticClass(); float InitialSpeed, MaxSpeed, ProjectileGravityScale; uint8 bRotationFollowsVelocity : 1; uint8 bShouldBounce : 1; };
