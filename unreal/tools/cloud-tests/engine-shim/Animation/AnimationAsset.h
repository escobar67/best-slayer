// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class USkeleton; class UAnimMetaData; class UAnimationAsset : public UObject { public: static UClass* StaticClass(); USkeleton* GetSkeleton() const; virtual float GetPlayLength() const; };
