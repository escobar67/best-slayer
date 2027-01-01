// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
#include "UnrealClient.h"
class SWidget; class FSceneViewport; class UGameViewportClient : public UObject, public FCommonViewportClient { public: static UClass* StaticClass(); FViewport* Viewport; TObjectPtr<class UConsole> ViewportConsole; void GetViewportSize(FVector2D&) const; void AddViewportWidgetContent(TSharedRef<SWidget>, const int32 = 0); void RemoveViewportWidgetContent(TSharedRef<SWidget>); FSceneViewport* GetGameViewport() const; bool GetMousePosition(FVector2D&) const; float GetDPIScale() const; TMulticastDelegate<void(bool)>& OnToggleFullscreen(); UWorld* GetWorld() const override; };
