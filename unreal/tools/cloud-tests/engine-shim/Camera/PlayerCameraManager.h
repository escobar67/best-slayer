// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "GameFramework/Actor.h"
#include "Camera/CameraTypes.h"
class APlayerCameraManager : public AActor { public: static UClass* StaticClass(); float ViewPitchMin, ViewPitchMax; FVector GetCameraLocation() const; FRotator GetCameraRotation() const; float GetFOVAngle() const; void SetFOV(float); void StartCameraFade(float, float, float, FLinearColor, bool = false, bool = false); void StopCameraFade(); void SetManualCameraFade(float, FLinearColor, bool); void SetGameCameraCutThisFrame(); AActor* GetViewTarget() const; class UCameraModifier* AddNewCameraModifier(TSubclassOf<class UCameraModifier>); bool RemoveCameraModifier(class UCameraModifier*); };
