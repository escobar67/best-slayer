#pragma once

// Valeurs de bosses.json > astrarique pour les tests : les scénarios tournent sur les VRAIES données du jeu.
//  - Unreal (PC) : lecteur commun (FBSGameDataLoader::ParseBoss) et lecteur des anneaux (FBSAstrariqueData).
//  - Cloud (g++) : BSAstrariqueJsonFixture.h, généré par unreal/tools/cloud-tests/modules/astrarique.fixture.sh.

#include "Bosses/Astrarique/BSAstrariqueLogic.h"
#include "CoreMinimal.h"

#ifdef BS_CLOUD_TESTS

#include <map>
#include <string>
#include "BSAstrariqueJsonFixture.h"

namespace BSAstrariqueTestData
{
	inline float Attack(const TCHAR* AttackId, const TCHAR* Key, float Default)
	{
		const auto& M = BSAstrariqueJsonFixture::Attacks();
		const auto It = M.find(std::string(AttackId) + "." + Key);
		return It == M.end() ? Default : It->second;
	}
	inline float Root(const TCHAR* Key, float Default)
	{
		const auto& M = BSAstrariqueJsonFixture::Root();
		const auto It = M.find(Key);
		return It == M.end() ? Default : It->second;
	}
	inline float MinTelegraph() { return BSAstrariqueJsonFixture::MinTelegraph; }
	inline TArray<FBSAstrariqueRing> Rings(int32 Phase) { return BSAstrariqueJsonFixture::Rings(Phase); }
}

#else

#include "Bosses/Astrarique/BSAstrariqueData.h"
#include "Data/BSGameDataLoader.h"
#include "Data/BSGameDataSubsystem.h"
#include "Dom/JsonObject.h"

namespace BSAstrariqueTestData
{
	struct FLoaded
	{
		FBSBossData Boss;
		FBSBossCommonData Common;
		FBSAstrariqueData Own;
	};
	inline const FLoaded& Loaded()
	{
		static const FLoaded Cached = []
		{
			FLoaded L;
			TArray<FString> Errors;
			const FString Dir = UBSGameDataSubsystem::ResolveDataDirectory();
			const TSharedPtr<FJsonObject> Raw = FBSGameDataLoader::ReadJsonFile(Dir / TEXT("bosses.json"), Errors);
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (Raw.IsValid() && Raw->TryGetObjectField(TEXT("astrarique"), Obj) && Obj)
			{
				FBSGameDataLoader::ParseBoss(TEXT("astrarique"), *Obj, L.Boss, Errors);
				FBSGameDataLoader::ParseBossCommon(Raw, L.Common, Errors);
			}
			L.Own.Load(Dir, Errors);
			return L;
		}();
		return Cached;
	}
	inline float Attack(const TCHAR* AttackId, const TCHAR* Key, float Default)
	{
		const FBSBossAttackData* Cfg = Loaded().Boss.Attacks.Find(FName(AttackId));
		const float* Found = Cfg ? Cfg->Numbers.Find(FName(Key)) : nullptr;
		return Found ? *Found : Default;
	}
	inline float Root(const TCHAR* Key, float Default) { return Loaded().Boss.GetNumber(FName(Key), Default); }
	inline float MinTelegraph() { return Loaded().Common.MinTelegraph; }
	inline TArray<FBSAstrariqueRing> Rings(int32 Phase) { return Loaded().Own.RingsOf(Phase); }
}

#endif
