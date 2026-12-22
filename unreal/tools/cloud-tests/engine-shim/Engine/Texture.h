// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Engine/StreamableRenderAsset.h"
enum TextureFilter : int { TF_Nearest, TF_Bilinear, TF_Trilinear, TF_Default }; enum TextureCompressionSettings : int { TC_Default, TC_EditorIcon = 7 }; enum TextureAddress : int { TA_Wrap, TA_Clamp, TA_Mirror }; class UTexture : public UStreamableRenderAsset { public: static UClass* StaticClass(); uint8 SRGB : 1; TEnumAsByte<TextureFilter> Filter; TEnumAsByte<TextureCompressionSettings> CompressionSettings; bool NeverStream; virtual void UpdateResource(); virtual float GetSurfaceWidth() const; virtual float GetSurfaceHeight() const; };
