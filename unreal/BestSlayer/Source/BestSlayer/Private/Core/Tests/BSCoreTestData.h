#pragma once

#include "Core/BSProfileStore.h"
#include <string>

#ifdef BS_CLOUD_TESTS
#include "BSCoreJsonFixture.h"
#else
#include "Data/BSGameDataSubsystem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#endif

/** Vrais fichiers de données et disque en mémoire, pour les tests de Core/. */
namespace BSCoreTestData
{
	inline FBSSaveValue JsonOf(const char* Name)
	{
		std::string Text;
#ifdef BS_CLOUD_TESTS
		for (const auto& File : BSCoreJsonFixture::Files)
		{
			if (std::string(File.Name) == Name)
			{
				Text = File.Text;
			}
		}
#else
		FString Raw;
		if (FFileHelper::LoadFileToString(Raw, *FPaths::Combine(UBSGameDataSubsystem::ResolveDataDirectory(), UTF8_TO_TCHAR(Name))))
		{
			Text = BSSaveJson::ToUtf8(Raw);
		}
#endif
		FBSSaveValue Out;
		BSSaveJson::Parse(Text, Out);
		return Out;
	}

	inline FBSProfileConfig SaveConfig()
	{
		FBSProfileConfig Out = FBSProfileConfig::FromData(JsonOf("progression.json"), JsonOf("meta.json"), JsonOf("arena_waves.json"));
		Out.DataVersion = 7;
		Out.ContentHash = "abc";
		return Out;
	}

	inline FBSMatchMeasures Measures(const char* Hero = "fantassin", double Duration = 300.0)
	{
		FBSMatchMeasures M;
		M.Hero = Hero;
		M.Seed = 42;
		M.Duration = Duration;
		M.Kills = 10;
		M.Level = 3;
		M.DamageDealt = 500;
		M.GoldEarned = 20;
		M.Wave = 2;
		M.MaxStreak = 4;
		M.RespawnsUsed = 1;
		return M;
	}

	/** Profil relu depuis le disque, comme au lancement suivant. */
	inline FBSSaveValue OnDisk(const FBSMemoryDisk& Disk, const char* Name = "profile.json")
	{
		std::string Bytes;
		FBSSaveValue Out;
		if (Disk.Read(Name, Bytes))
		{
			BSSaveJson::Unseal(Bytes, Out);
		}
		return Out;
	}

	inline std::string Sorted(const FBSSaveValue& V) { return BSSaveJson::Write(BSSaveJson::Normalize(V), false, true); }
}
