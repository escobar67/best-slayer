// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Components/SceneComponent.h"
#include "Camera/CameraTypes.h"
class UCameraComponent : public USceneComponent { public: static UClass* StaticClass(); float FieldOfView, AspectRatio, PostProcessBlendWeight; uint8 bConstrainAspectRatio : 1; uint8 bUsePawnControlRotation : 1; FPostProcessSettings PostProcessSettings; void SetFieldOfView(float); void SetConstraintAspectRatio(bool); void SetAspectRatio(float); void SetPostProcessBlendWeight(float); virtual void GetCameraView(float, FMinimalViewInfo&); };
