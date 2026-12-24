// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"

struct FCoreUObjectDelegates { static TMulticastDelegate<void(class UWorld*)> PostLoadMapWithWorld; static TMulticastDelegate<void(const FString&)> PreLoadMap; };
namespace EAsyncLoadingResult { enum Type : int { Failed, FailedMissing, FailedLinker, FailedNotLoaded, Succeeded, Canceled }; }
DECLARE_DELEGATE_ThreeParams(FLoadPackageAsyncDelegate, const FName&, UPackage*, EAsyncLoadingResult::Type);
int32 LoadPackageAsync(const FString& InName, FLoadPackageAsyncDelegate InCompletionDelegate, int32 InPackagePriority = 0);
UPackage* FindPackage(UObject* InOuter, const TCHAR* PackageName);
