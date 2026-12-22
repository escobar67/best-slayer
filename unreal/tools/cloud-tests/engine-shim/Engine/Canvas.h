// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class UFont; class UCanvas : public UObject { public: static UClass* StaticClass(); float ClipX, ClipY; int32 SizeX, SizeY; };
