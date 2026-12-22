// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class IPlatformFile { public: bool FileExists(const TCHAR*); bool DirectoryExists(const TCHAR*); bool CreateDirectoryTree(const TCHAR*); bool DeleteFile(const TCHAR*); }; class FPlatformFileManager { public: static FPlatformFileManager& Get(); IPlatformFile& GetPlatformFile(); };
