// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class FPackageName { public: static bool DoesPackageExist(const FString&, FString* = nullptr, bool = true); static FString ObjectPathToPackageName(const FString&); static FString ObjectPathToObjectName(const FString&); static bool IsValidLongPackageName(const FString&, bool = false); static FString GetShortName(const FString&); };
