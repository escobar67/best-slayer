// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Engine/Texture.h"
class UTexture2D : public UTexture { public: static UClass* StaticClass(); TEnumAsByte<TextureAddress> AddressX, AddressY; int32 GetSizeX() const; int32 GetSizeY() const; static UTexture2D* CreateTransient(int32, int32, int = 2, const FName = NAME_None); };
