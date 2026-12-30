// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "AssetRegistry/AssetData.h"
class IAssetRegistry { public: static IAssetRegistry* Get(); virtual void ScanPathsSynchronous(const TArray<FString>& InPaths, bool bForceRescan = false, bool bIgnoreDenyListScanFilters = false) = 0; virtual bool GetAssetsByPath(FName PackagePath, TArray<FAssetData>& OutAssetData, bool bRecursive = false, bool bIncludeOnlyOnDiskAssets = false) const = 0; };
