// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
#include "Camera/CameraTypes.h"
#include "UObject/Object.h"
class APlayerCameraManager; class AActor;
class UCameraModifier : public UObject { public: static UClass* StaticClass(); UCameraModifier(const FObjectInitializer& = FObjectInitializer::Get()); virtual bool ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV); virtual AActor* GetViewTarget() const; virtual void DisableModifier(bool = false); uint8 Priority; protected: APlayerCameraManager* CameraOwner; };
