// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Engine/EngineTypes.h"
#define SCENE_QUERY_STAT(N) (FName(L## #N))
#define SCENE_QUERY_STAT_ONLY(N) (FName(L## #N))
struct FCollisionQueryParams { bool bTraceComplex, bFindInitialOverlaps, bReturnPhysicalMaterial, bIgnoreBlocks, bIgnoreTouches; FCollisionQueryParams(); explicit FCollisionQueryParams(FName, bool = false, const AActor* = nullptr); void AddIgnoredActor(const AActor*); void AddIgnoredActors(const TArray<AActor*>&); void AddIgnoredActors(const TArray<const AActor*>&); void AddIgnoredComponent(const UPrimitiveComponent*); static FCollisionQueryParams DefaultQueryParam; };
struct FCollisionResponseParams { FCollisionResponseContainer CollisionResponse; FCollisionResponseParams(ECollisionResponse = ECR_Block); FCollisionResponseParams(const FCollisionResponseContainer&); static FCollisionResponseParams DefaultResponseParam; };
struct FCollisionObjectQueryParams { enum InitType { AllObjects, AllStaticObjects, AllDynamicObjects }; int32 ObjectTypesToQuery; FCollisionObjectQueryParams(); FCollisionObjectQueryParams(ECollisionChannel); FCollisionObjectQueryParams(InitType); explicit FCollisionObjectQueryParams(int32); void AddObjectTypesToQuery(ECollisionChannel); void RemoveObjectTypesToQuery(ECollisionChannel); bool IsValid() const; static FCollisionObjectQueryParams DefaultObjectQueryParam; };
