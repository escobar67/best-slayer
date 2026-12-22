// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/SceneComponent.h"
class USpringArmComponent : public USceneComponent { public: static UClass* StaticClass(); static const FName SocketName; float TargetArmLength, ProbeSize, CameraLagSpeed, CameraRotationLagSpeed, CameraLagMaxDistance; FVector SocketOffset, TargetOffset; TEnumAsByte<ECollisionChannel> ProbeChannel; uint8 bDoCollisionTest : 1; uint8 bUsePawnControlRotation : 1; uint8 bInheritPitch : 1; uint8 bInheritYaw : 1; uint8 bInheritRoll : 1; uint8 bEnableCameraLag : 1; uint8 bEnableCameraRotationLag : 1; FRotator GetTargetRotation() const; FVector GetUnfixedCameraPosition() const; bool IsCollisionFixApplied() const; };
