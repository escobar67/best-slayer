#pragma once

// Réglages audio pour les tests : les scénarios tournent sur les VRAIES données du jeu (assets/data/audio.json).
//  - Unreal (PC) : lus par FBSAudioDataLoader.
//  - Cloud (g++) : BSAudioJsonFixture.h, généré par unreal/tools/cloud-tests/modules/audio.fixture.sh avec la même règle.

#include "CoreMinimal.h"
#include "Audio/BSAudioRules.h"
#include "Audio/BSAudioTypes.h"

#ifdef BS_CLOUD_TESTS

#include "BSAudioJsonFixture.h"

namespace BSAudioTestData
{
	inline const FBSAudioConfig& Config()
	{
		static FBSAudioConfig C;
		static bool bDone = false;
		if (!bDone)
		{
			BSAudioJsonFixture::Fill(C);
			bDone = true;
		}
		return C;
	}
	inline FBSStringTable FantassinSfx()
	{
		FBSStringTable T;
		BSAudioJsonFixture::FantassinSfx(T);
		return T;
	}
	inline FBSCueTable Cues()
	{
		FBSCueTable C;
		BSAudioJsonFixture::Cues(C);
		return C;
	}
	/** Vraie recharge de la compétence de chaque héros (s), `heroes/<id>.json > skill > cooldown`. */
	inline FBSFloatTable SkillCooldowns()
	{
		FBSFloatTable T;
		BSAudioJsonFixture::SkillCooldowns(T);
		return T;
	}
	inline FString FonderieAmbience() { return BSAudioJsonFixture::FonderieAmbience(); }
	inline FString ReadDodgeSound() { return BSAudioJsonFixture::ReadDodgeSound(); }
}

#else

#include "Audio/BSAudioDataLoader.h"
#include "Data/BSGameDataSubsystem.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace BSAudioTestData
{
	inline const FBSAudioConfig& Config()
	{
		static FBSAudioConfig C;
		static bool bDone = false;
		if (!bDone)
		{
			TArray<FString> Errors;
			FBSAudioDataLoader::Load(UBSGameDataSubsystem::ResolveDataDirectory(), C, Errors);
			FBSAudioDataLoader::LoadOverlay(FBSAudioDataLoader::DefaultCuesFile(), C, Errors);   // comme le jeu
			bDone = true;
		}
		return C;
	}
	inline FBSStringTable FantassinSfx()
	{
		FBSStringTable T;
		TArray<FString> Errors;
		FBSAudioDataLoader::LoadHeroSfx(UBSGameDataSubsystem::ResolveDataDirectory(), TEXT("fantassin"), T, Errors);
		return T;
	}
	inline FBSCueTable Cues()
	{
		FBSCueTable C;
		TArray<FString> Errors;
		FBSAudioDataLoader::LoadCues(FBSAudioDataLoader::DefaultCuesFile(), C, Errors);
		return C;
	}
	inline FBSFloatTable SkillCooldowns()
	{
		FBSFloatTable T;
		for (const TCHAR* Who : {TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")})
		{
			FString Text;
			TSharedPtr<FJsonObject> Root;
			const TSharedPtr<FJsonObject>* Skill = nullptr;
			const FString File = FPaths::Combine(UBSGameDataSubsystem::ResolveDataDirectory(), TEXT("heroes"), FString(Who) + TEXT(".json"));
			if (!FFileHelper::LoadFileToString(Text, *File))
			{
				continue;
			}
			if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) && Root.IsValid() && Root->TryGetObjectField(TEXT("skill"), Skill))
			{
				T.Set(Who, static_cast<float>((*Skill)->GetNumberField(TEXT("cooldown"))));
			}
		}
		return T;
	}
	inline FString FonderieAmbience()
	{
		return FBSAudioDataLoader::LoadMapAmbience(UBSGameDataSubsystem::ResolveDataDirectory(), TEXT("fonderie"));
	}
	inline FString ReadDodgeSound() { return FBSAudioDataLoader::LoadReadDodgeSound(UBSGameDataSubsystem::ResolveDataDirectory()); }
}

#endif
