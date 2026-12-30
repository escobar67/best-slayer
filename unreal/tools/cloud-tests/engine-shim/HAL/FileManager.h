// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class IFileManager { public: static IFileManager& Get(); bool FileExists(const TCHAR*); bool DirectoryExists(const TCHAR*); bool MakeDirectory(const TCHAR*, bool Tree = false); bool Delete(const TCHAR*, bool = false, bool = false, bool = false); bool Move(const TCHAR*, const TCHAR*, bool = true, bool = false, bool = false, bool = false); uint32 Copy(const TCHAR*, const TCHAR*, bool = true, bool = false); void FindFiles(TArray<FString>&, const TCHAR*, bool, bool); void FindFilesRecursive(TArray<FString>&, const TCHAR*, const TCHAR*, bool, bool, bool = true); int64 FileSize(const TCHAR*); };
