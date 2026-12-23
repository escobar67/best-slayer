// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
#include "ImageCore.h"
class UTexture2D; class FImageUtils { public: static UTexture2D* ImportFileAsTexture2D(const FString&); static UTexture2D* ImportBufferAsTexture2D(TArrayView<const uint8>); static bool LoadImage(const TCHAR*, FImage&); static UTexture2D* CreateTexture2DFromImage(const FImageView&); };
