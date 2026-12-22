#pragma once

// Valeurs de bosses.json > mere_crachat pour les tests de la Mère-Crachat : les scénarios tournent sur les VRAIES données.
//  - Unreal (PC) : lues par le lecteur de la partie courte (FBSGameDataLoader::ParseBoss, objets imbriqués aplatis).
//  - Cloud (g++) : BSCrapaudJsonFixture.h, généré par unreal/tools/cloud-tests/modules/crapaud.fixture.sh, même règle.

#include "CoreMinimal.h"

#ifdef BS_CLOUD_TESTS

#include <map>
#include <string>
#include "BSCrapaudJsonFixture.h"

namespace BSCrapaudTestData
{
	/** bosses.json > mere_crachat > attacks > Attack > Key (clés imbriquées pointées : « beam.wall_ray_height »). */
	inline float Attack(const TCHAR* AttackId, const TCHAR* Key, float Default)
	{
		const auto& M = BSCrapaudJsonFixture::Attacks();
		const auto It = M.find(std::string(AttackId) + "." + Key);
		return It == M.end() ? Default : It->second;
	}
	/** bosses.json > mere_crachat > Key (hors attaques : keep_min, hop_time…). */
	inline float Root(const TCHAR* Key, float Default)
	{
		const auto& M = BSCrapaudJsonFixture::Root();
		const auto It = M.find(Key);
		return It == M.end() ? Default : It->second;
	}
	/** bosses.json > min_telegraph. */
	inline float MinTelegraph() { return BSCrapaudJsonFixture::Common().at("min_telegraph"); }
}

#else

#include "Data/BSGameDataLoader.h"
#include "Data/BSGameDataSubsystem.h"
#include "Dom/JsonObject.h"

namespace BSCrapaudTestData
{
	inline TSharedPtr<FJsonObject> Raw()
	{
		static TSharedPtr<FJsonObject> Cached;
		if (!Cached.IsValid())
		{
			TArray<FString> Errors;
			Cached = FBSGameDataLoader::ReadJsonFile(UBSGameDataSubsystem::ResolveDataDirectory() / TEXT("bosses.json"), Errors);
		}
		return Cached;
	}
	inline const FBSBossData& Boss()
	{
		static FBSBossData Data;
		static bool bParsed = false;
		const TSharedPtr<FJsonObject>* Obj = nullptr;
		if (!bParsed && Raw().IsValid() && Raw()->TryGetObjectField(TEXT("mere_crachat"), Obj) && Obj)
		{
			TArray<FString> Errors;
			FBSGameDataLoader::ParseBoss(TEXT("mere_crachat"), *Obj, Data, Errors);
			bParsed = true;
		}
		return Data;
	}
	inline float Attack(const TCHAR* AttackId, const TCHAR* Key, float Default)
	{
		const FBSBossAttackData* A = Boss().Attacks.Find(FName(AttackId));
		return A ? A->GetNumber(FName(Key), Default) : Default;
	}
	inline float Root(const TCHAR* Key, float Default) { return Boss().GetNumber(FName(Key), Default); }
	inline float MinTelegraph()
	{
		double Value = 0.5;
		return Raw().IsValid() && Raw()->TryGetNumberField(TEXT("min_telegraph"), Value) ? static_cast<float>(Value) : 0.5f;
	}
}

#endif
