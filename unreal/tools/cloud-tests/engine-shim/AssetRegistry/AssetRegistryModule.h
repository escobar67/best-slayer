// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "AssetRegistry/IAssetRegistry.h"
class FAssetRegistryModule { public: static void AssetCreated(UObject*); };
