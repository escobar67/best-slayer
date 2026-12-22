// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Engine/EngineTypes.h"
struct FDamageEvent { TSubclassOf<UDamageType> DamageTypeClass; FDamageEvent(); explicit FDamageEvent(TSubclassOf<UDamageType>); virtual ~FDamageEvent(); static const int32 ClassID = 0; virtual int32 GetTypeID() const; virtual bool IsOfType(int32) const; virtual void GetBestHitInfo(AActor const*, AActor const*, FHitResult&, FVector&) const; }; struct FPointDamageEvent : FDamageEvent { float Damage; FVector ShotDirection; FHitResult HitInfo; static const int32 ClassID = 1; FPointDamageEvent(); FPointDamageEvent(float, const FHitResult&, const FVector&, TSubclassOf<UDamageType>); };
