// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/HitResult.h"
#include "Engine/TimerHandle.h"
enum ECollisionChannel : int { ECC_WorldStatic, ECC_WorldDynamic, ECC_Pawn, ECC_Visibility, ECC_Camera, ECC_PhysicsBody, ECC_Vehicle, ECC_Destructible, ECC_EngineTraceChannel1, ECC_GameTraceChannel1 = 14, ECC_GameTraceChannel2, ECC_GameTraceChannel3, ECC_GameTraceChannel4, ECC_MAX };
enum ECollisionResponse : int { ECR_Ignore, ECR_Overlap, ECR_Block, ECR_MAX }; namespace ECollisionEnabled { enum Type : int { NoCollision, QueryOnly, PhysicsOnly, QueryAndPhysics, ProbeOnly, QueryAndProbe }; }
namespace EComponentMobility { enum Type : int { Static, Stationary, Movable }; } namespace EEndPlayReason { enum Type : int { Destroyed, LevelTransition, EndPlayInEditor, RemovedFromWorld, Quit }; }
enum class ETeleportType : uint8 { None, TeleportPhysics, ResetPhysics }; enum class EComponentCreationMethod : uint8 { Native, SimpleConstructionScript, UserConstructionScript, Instance }; enum class ESpawnActorCollisionHandlingMethod : uint8 { Undefined, AlwaysSpawn, AdjustIfPossibleButAlwaysSpawn, AdjustIfPossibleButDontSpawnIfColliding, DontSpawnIfColliding }; enum class ESpawnActorScaleMethod : uint8 { OverrideRootScale, MultiplyWithRoot, SelectDefaultAtRuntime };
enum class EAutoPossessAI : uint8 { Disabled, PlacedInWorld, Spawned, PlacedInWorldOrSpawned }; namespace EAutoReceiveInput { enum Type : int { Disabled, Player0, Player1 }; }
enum EMovementMode : int { MOVE_None, MOVE_Walking, MOVE_NavWalking, MOVE_Falling, MOVE_Swimming, MOVE_Flying, MOVE_Custom, MOVE_MAX }; enum EObjectTypeQuery : int { ObjectTypeQuery1, ObjectTypeQuery2, ObjectTypeQuery3 }; enum ETraceTypeQuery : int { TraceTypeQuery1, TraceTypeQuery2 };
enum class ELightUnits : uint8 { Unitless, Candelas, Lumens, EV, Nits }; enum EDetailMode : int { DM_Low, DM_Medium, DM_High, DM_Epic }; enum class EAttachmentRule : uint8 { KeepRelative, KeepWorld, SnapToTarget }; enum class EDetachmentRule : uint8 { KeepRelative, KeepWorld };
struct FAttachmentTransformRules { static FAttachmentTransformRules KeepRelativeTransform, KeepWorldTransform, SnapToTargetNotIncludingScale, SnapToTargetIncludingScale; FAttachmentTransformRules(EAttachmentRule, bool); }; struct FDetachmentTransformRules { static FDetachmentTransformRules KeepRelativeTransform, KeepWorldTransform; };
struct FCollisionResponseContainer { FCollisionResponseContainer(); explicit FCollisionResponseContainer(ECollisionResponse); bool SetResponse(ECollisionChannel, ECollisionResponse); }; struct FLightingChannels { uint8 bChannel0 : 1; uint8 bChannel1 : 1; uint8 bChannel2 : 1; };
struct FDamageEvent; struct FOverlapResult; class UEngineTypes : public UObject { public: static ECollisionChannel ConvertToCollisionChannel(EObjectTypeQuery); static EObjectTypeQuery ConvertToObjectType(ECollisionChannel); static ETraceTypeQuery ConvertToTraceType(ECollisionChannel); };
struct FComponentReference {}; class UDamageType : public UObject { public: static UClass* StaticClass(); };
namespace EVisibilityBasedAnimTickOptionShim { }
enum EBlendMode : int { BLEND_Opaque, BLEND_Masked, BLEND_Translucent, BLEND_Additive, BLEND_Modulate, BLEND_AlphaComposite };
namespace EAttachLocation { enum Type : int { KeepRelativeOffset, KeepWorldPosition, SnapToTarget, SnapToTargetIncludingScale }; }
