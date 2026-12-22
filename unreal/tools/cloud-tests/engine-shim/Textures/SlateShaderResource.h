// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "SlateCore.h"
class FSlateShaderResource; class FSlateShaderResourceProxy { public: FVector2f StartUV, SizeUV; FSlateShaderResource* Resource; FIntPoint ActualSize; };
