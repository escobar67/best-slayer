// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class AActor; class UPrimitiveComponent; class UPhysicalMaterial;
// Types dérivés de FVector, comme dans le moteur : un ternaire avec un FVector est ambigu
struct FVector_NetQuantize : FVector { FVector_NetQuantize() {} FVector_NetQuantize(const FVector& V) : FVector(V) {} };
struct FVector_NetQuantizeNormal : FVector { FVector_NetQuantizeNormal() {} FVector_NetQuantizeNormal(const FVector& V) : FVector(V) {} };
struct FHitResult { float Time, Distance; FVector_NetQuantize Location, ImpactPoint; FVector_NetQuantizeNormal Normal, ImpactNormal; FVector_NetQuantize TraceStart, TraceEnd; float PenetrationDepth; int32 Item, ElementIndex, FaceIndex; uint8 bBlockingHit : 1; uint8 bStartPenetrating : 1; FName BoneName; TWeakObjectPtr<UPhysicalMaterial> PhysMaterial; FHitResult(); explicit FHitResult(float); FHitResult(const FVector&, const FVector&); void Reset(float = 1.f, bool = true); AActor* GetActor() const; UPrimitiveComponent* GetComponent() const; bool IsValidBlockingHit() const; };
