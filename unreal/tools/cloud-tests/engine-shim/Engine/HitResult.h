// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class AActor; class UPrimitiveComponent; class UPhysicalMaterial;
struct FHitResult { float Time, Distance; FVector Location, ImpactPoint, Normal, ImpactNormal, TraceStart, TraceEnd; float PenetrationDepth; int32 Item, ElementIndex, FaceIndex; uint8 bBlockingHit : 1; uint8 bStartPenetrating : 1; FName BoneName; TWeakObjectPtr<UPhysicalMaterial> PhysMaterial; FHitResult(); explicit FHitResult(float); FHitResult(const FVector&, const FVector&); void Reset(float = 1.f, bool = true); AActor* GetActor() const; UPrimitiveComponent* GetComponent() const; bool IsValidBlockingHit() const; };
