#include "Core/BSSaveDiskEngine.h"

#include "BestSlayer.h"
#include "Core/BSSaveJson.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace BSSaveDiskEngineDetail
{
	/** Un fichier du joueur pèse quelques Ko : au-delà, ce n'en est pas un. */
	constexpr int64 MaxFileBytes = 32 * 1024 * 1024;
	constexpr int32 Tries = 4;
	constexpr float WaitS = 0.05f;

	IPlatformFile& PlatformDisk() { return FPlatformFileManager::Get().GetPlatformFile(); }

	/** Un antivirus ou une synchronisation tient parfois un fichier une fraction de seconde : réessayer avant d'y renoncer. */
	template <typename TStep>
	bool Insist(bool bPatient, TStep&& Step)
	{
		for (int32 Try = 1; !Step(); ++Try)
		{
			if (!bPatient || Try >= Tries)
			{
				return false;
			}
			FPlatformProcess::Sleep(WaitS);
		}
		return true;
	}
}

FString FBSEngineDisk::PlayerFolder()
{
	FString Name;
	FString Safe;
	if (FParse::Value(FCommandLine::Get(), TEXT("BSProfil="), Name))
	{
		for (int32 i = 0; i < Name.Len() && Safe.Len() < 32; ++i)
		{
			if (FChar::IsAlnum(Name[i]) || Name[i] == TEXT('_'))
			{
				Safe += FString::Chr(Name[i]);
			}
		}
	}
	return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),
		Safe.IsEmpty() ? FString(TEXT("Profil")) : FString(TEXT("Profil-")) + Safe));
}

FBSEngineDisk::FBSEngineDisk(const FString& InFolder) : Folder(InFolder)
{
	if (!BSSaveDiskEngineDetail::PlatformDisk().CreateDirectoryTree(*Folder))
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Dossier des sauvegardes impossible à créer : %s"), *Folder);
	}
}

FString FBSEngineDisk::PathOf(const std::string& Name) const { return FPaths::Combine(Folder, BSSaveJson::FromUtf8(Name)); }

bool FBSEngineDisk::ReadWhole(const FString& Path, std::string& Out)
{
	Out.clear();
	const TUniquePtr<IFileHandle> File(BSSaveDiskEngineDetail::PlatformDisk().OpenRead(*Path));
	if (!File.IsValid())
	{
		return false;
	}
	const int64 Size = File->Size();
	if (Size < 0 || Size > BSSaveDiskEngineDetail::MaxFileBytes)
	{
		return false;
	}
	Out.resize(static_cast<size_t>(Size));
	if (Size > 0 && !File->Read(reinterpret_cast<uint8*>(Out.data()), Size))
	{
		Out.clear();
		return false;
	}
	return true;
}

bool FBSEngineDisk::Exists(const std::string& Name) const { return BSSaveDiskEngineDetail::PlatformDisk().FileExists(*PathOf(Name)); }

bool FBSEngineDisk::Read(const std::string& Name, std::string& Out) const
{
	return Exists(Name) && BSSaveDiskEngineDetail::Insist(bPatient, [&]() { return ReadWhole(PathOf(Name), Out); });
}

bool FBSEngineDisk::Put(const std::string& Name, const std::string& Bytes, bool bPush)
{
	TUniquePtr<IFileHandle> File;
	BSSaveDiskEngineDetail::Insist(bPatient, [&]()
	{
		File.Reset(BSSaveDiskEngineDetail::PlatformDisk().OpenWrite(*PathOf(Name)));
		return File.IsValid();
	});
	return File.IsValid() && File->Write(reinterpret_cast<const uint8*>(Bytes.data()), static_cast<int64>(Bytes.size()))
		&& (!bPush || File->Flush(true));
}

bool FBSEngineDisk::Remove(const std::string& Name)
{
	return BSSaveDiskEngineDetail::Insist(bPatient, [&]() { return BSSaveDiskEngineDetail::PlatformDisk().DeleteFile(*PathOf(Name)); });
}

// IPlatformFile : la destination d'abord
bool FBSEngineDisk::Rename(const std::string& From, const std::string& To)
{
	return BSSaveDiskEngineDetail::Insist(bPatient, [&]() { return BSSaveDiskEngineDetail::PlatformDisk().MoveFile(*PathOf(To), *PathOf(From)); });
}

bool FBSEngineDisk::Copy(const std::string& From, const std::string& To)
{
	return BSSaveDiskEngineDetail::PlatformDisk().CopyFile(*PathOf(To), *PathOf(From));
}

int64 FBSEngineDisk::NowUnix() const { return FDateTime::UtcNow().ToUnixTimestamp(); }

int32 FBSEngineDisk::ProcessId() const { return static_cast<int32>(FPlatformProcess::GetCurrentProcessId()); }

bool FBSEngineDisk::IsProcessAlive(int32 Pid) const { return Pid > 0 && FPlatformProcess::IsApplicationRunning(static_cast<uint32>(Pid)); }

void FBSEngineDisk::RandomBytes(uint8* Out, int32 Count)
{
	FGuid Guid;
	for (int32 i = 0; i < Count; ++i)
	{
		if (i % 16 == 0)
		{
			Guid = FGuid::NewGuid();
		}
		const uint32 Words[4] = {Guid.A, Guid.B, Guid.C, Guid.D};
		Out[i] = static_cast<uint8>(Words[(i % 16) / 4] >> (8 * (i % 4)));
	}
}
