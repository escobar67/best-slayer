// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
namespace ERawImageFormat { enum Type : uint8 { G8, BGRA8, BGRE8, RGBA16, RGBA16F, RGBA32F }; }
enum class EGammaSpace : uint8 { Linear, Pow22, sRGB, Invalid };
struct FImageInfo { int32 SizeX = 0; int32 SizeY = 0; int32 NumSlices = 0; ERawImageFormat::Type Format = ERawImageFormat::BGRA8; EGammaSpace GammaSpace = EGammaSpace::sRGB; };
struct FImage;
struct FImageView : FImageInfo { FImageView(); FImageView(const FImage&); };
struct FImage : FImageInfo { FImage(); void ResizeTo(FImage& Dest, int32 DestSizeX, int32 DestSizeY, ERawImageFormat::Type DestFormat, EGammaSpace DestGammaSpace) const; };
