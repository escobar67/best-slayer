// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Engine/SkinnedAsset.h"
class USkeleton : public UObject { public: static UClass* StaticClass(); const FReferenceSkeleton& GetReferenceSkeleton() const; };
