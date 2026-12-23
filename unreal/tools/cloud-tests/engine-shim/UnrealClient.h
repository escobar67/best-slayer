// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class FViewport { public: static TMulticastDelegate<void(FViewport*, uint32)> ViewportResizedEvent; FIntPoint GetSizeXY() const; bool IsForegroundWindow() const; bool HasFocus() const; }; class FViewportClient { public: virtual ~FViewportClient(); }; class FCommonViewportClient : public FViewportClient {}; struct FScreenshotRequest { static void RequestScreenshot(bool); static void RequestScreenshot(const FString&, bool, bool, bool = false); static bool IsScreenshotRequested(); static TMulticastDelegate<void()>& OnScreenshotRequestProcessed(); static void Reset(); }; bool GetViewportScreenShot(FViewport*, TArray<FColor>&);
