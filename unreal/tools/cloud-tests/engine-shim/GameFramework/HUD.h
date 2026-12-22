// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "GameFramework/Actor.h"
class UCanvas; class AHUD : public AActor { public: static UClass* StaticClass(); TObjectPtr<UCanvas> Canvas; TObjectPtr<APlayerController> PlayerOwner; APlayerController* GetOwningPlayerController() const; APawn* GetOwningPawn() const; virtual void DrawHUD(); virtual void ShowHUD(); uint8 bShowHUD : 1; float LastHUDRenderTime, RenderDelta; };
