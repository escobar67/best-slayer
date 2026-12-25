// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FPlatformUserId { int32 InternalId = -1; };
namespace EAppMsgType { enum Type { Ok, YesNo, OkCancel }; }
namespace EAppReturnType { enum Type { No, Yes, YesAll, NoAll, Cancel, Ok, Retry, Continue }; }
struct FPlatformMisc { static void RequestExit(bool Force, const TCHAR* CallSite = nullptr); static void RequestExitWithStatus(bool, uint8, const TCHAR* = nullptr); static FString GetEnvironmentVariable(const TCHAR*); static FString GetDefaultLocale(); static FString GetDefaultLanguage(); static FPlatformUserId GetPlatformUserForUserIndex(int32 LocalUserIndex); static FString GetPrimaryGPUBrand(); static EAppReturnType::Type MessageBoxExt(EAppMsgType::Type, const TCHAR*, const TCHAR*); };
