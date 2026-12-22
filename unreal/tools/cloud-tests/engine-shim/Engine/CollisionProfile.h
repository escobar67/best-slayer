// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class UCollisionProfile : public UObject { public: static UCollisionProfile* Get(); static const FName NoCollision_ProfileName, BlockAll_ProfileName, PhysicsActor_ProfileName, BlockAllDynamic_ProfileName, Pawn_ProfileName, Vehicle_ProfileName, DefaultProjectile_ProfileName; };
