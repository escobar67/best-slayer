// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Rendering/SlateRenderer.h"
#include "Layout/Geometry.h"
struct FDisplayMetrics { int32 PrimaryDisplayWidth, PrimaryDisplayHeight; FVector4 TitleSafePaddingSize, ActionSafePaddingSize; static void RebuildDisplayMetrics(FDisplayMetrics&); }; class FSlateApplication { public: static FSlateApplication& Get(); static bool IsInitialized(); bool IsGamepadAttached() const; FSlateRenderer* GetRenderer() const; void GetCachedDisplayMetrics(FDisplayMetrics&) const; double GetCurrentTime() const; FVector2D GetCursorPos() const; void SetUserFocusToGameViewport(uint32); void SetAllUserFocusToGameViewport(int = 0); bool SetKeyboardFocus(const TSharedPtr<SWidget>&, int = 0); bool IsActive() const; bool RegisterInputPreProcessor(TSharedPtr<class IInputProcessor>, int32 = -1); void UnregisterInputPreProcessor(TSharedPtr<class IInputProcessor>); };
