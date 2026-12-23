#include "Core/BSSaveDisk.h"

#include "Core/BSSaveJson.h"
#include <algorithm>

namespace BSSaveDiskDetail
{
	template <typename T>
	bool Listed(const std::vector<T>& List, const T& V)
	{
		return std::find(List.begin(), List.end(), V) != List.end();
	}

	std::string Pad(int64 V, size_t Width)
	{
		std::string S = std::to_string(V);
		return S.size() < Width ? std::string(Width - S.size(), '0') + S : S;
	}
}

std::string BSSaveFile::IsoTime(int64 Unix)
{
	using BSSaveDiskDetail::Pad;
	int64 Days = Unix / 86400;
	int64 Left = Unix % 86400;
	if (Left < 0)
	{
		Left += 86400;
		--Days;
	}
	// Jours civils depuis 1970 (calendrier grégorien, années de mars à février)
	const int64 Z = Days + 719468;
	const int64 Era = (Z >= 0 ? Z : Z - 146096) / 146097;
	const int64 DayOfEra = Z - Era * 146097;
	const int64 YearOfEra = (DayOfEra - DayOfEra / 1460 + DayOfEra / 36524 - DayOfEra / 146096) / 365;
	const int64 DayOfYear = DayOfEra - (365 * YearOfEra + YearOfEra / 4 - YearOfEra / 100);
	const int64 March = (5 * DayOfYear + 2) / 153;
	const int64 Day = DayOfYear - (153 * March + 2) / 5 + 1;
	const int64 Month = March < 10 ? March + 3 : March - 9;
	const int64 Year = YearOfEra + Era * 400 + (Month <= 2 ? 1 : 0);
	return Pad(Year, 4) + "-" + Pad(Month, 2) + "-" + Pad(Day, 2) + "T" + Pad(Left / 3600, 2) + ":" + Pad(Left / 60 % 60, 2) + ":" + Pad(Left % 60, 2);
}

bool BSSaveFile::WriteAtomic(IBSSaveDisk& Disk, const std::string& Name, const std::string& Bytes)
{
	const std::string Temp = Name + ".tmp";
	std::string Back;
	// Relu avant de toucher à l'ancien : un disque plein peut accepter l'écriture et la tronquer
	if (!Disk.Write(Temp, Bytes) || !Disk.Read(Temp, Back) || Back != Bytes)
	{
		Disk.Remove(Temp);
		return false;
	}
	if (Disk.Exists(Name) && !Disk.Remove(Name))
	{
		Disk.Remove(Temp);
		return false;
	}
	return Disk.Rename(Temp, Name);
}

bool BSSaveFile::RecoverTemp(IBSSaveDisk& Disk, const std::string& Name, bool bSealed)
{
	const std::string Temp = Name + ".tmp";
	std::string Bytes;
	if (Disk.Exists(Name) || !Disk.Read(Temp, Bytes))
	{
		return false;
	}
	FBSSaveValue V;
	return (bSealed ? BSSaveJson::Unseal(Bytes, V) : BSSaveJson::Parse(Bytes, V) && V.IsObject()) && Disk.Rename(Temp, Name);
}

bool FBSMemoryDisk::Read(const std::string& Name, std::string& Out) const
{
	const auto It = Files.find(Name);
	if (It == Files.end() || BSSaveDiskDetail::Listed(FailRead, Name))
	{
		return false;
	}
	Out = It->second;
	return true;
}

bool FBSMemoryDisk::Crashed()
{
	if (CrashIn > 0)
	{
		--CrashIn;
		return false;
	}
	return CrashIn == 0;
}

bool FBSMemoryDisk::Write(const std::string& Name, const std::string& Bytes)
{
	++Writes;
	if (Crashed())
	{
		return false;
	}
	if (CrashIn == 0)
	{
		Files[Name] = Bytes.substr(0, Bytes.size() / 2);
		return false;
	}
	if (BSSaveDiskDetail::Listed(FailWrite, Name))
	{
		return false;
	}
	Files[Name] = TruncateAt >= 0 ? Bytes.substr(0, static_cast<size_t>(TruncateAt)) : Bytes;
	return true;
}

bool FBSMemoryDisk::Remove(const std::string& Name)
{
	return !Crashed() && !BSSaveDiskDetail::Listed(FailRemove, Name) && Files.erase(Name) > 0;
}

bool FBSMemoryDisk::Rename(const std::string& From, const std::string& To)
{
	const auto It = Files.find(From);
	if (Crashed() || It == Files.end() || Exists(To) || BSSaveDiskDetail::Listed(FailRename, To) || BSSaveDiskDetail::Listed(FailRemove, From))
	{
		return false;
	}
	const std::string Bytes = It->second;
	Files.erase(It);
	Files[To] = Bytes;
	return true;
}

bool FBSMemoryDisk::Copy(const std::string& From, const std::string& To)
{
	std::string Bytes;
	if (Crashed() || !Read(From, Bytes))
	{
		return false;
	}
	Files[To] = Bytes;
	return true;
}

bool FBSMemoryDisk::IsProcessAlive(int32 InPid) const
{
	return InPid == Pid || BSSaveDiskDetail::Listed(AlivePids, InPid);
}

void FBSMemoryDisk::RandomBytes(uint8* Out, int32 Count)
{
	for (int32 I = 0; I < Count; ++I)
	{
		Seed = Seed * 1664525u + 1013904223u;
		Out[I] = static_cast<uint8>(Seed >> 24);
	}
}
