#pragma once

// Valeurs de enemies.json pour les tests des ennemis : les scénarios tournent sur les VRAIES données du jeu.
//  - Unreal (PC) : lues par le lecteur de la partie courte (FBSGameDataLoader::ParseEnemy, listes aplaties comprises).
//  - Cloud (g++) : BSEnemyJsonFixture.h, généré depuis assets/data/enemies.json par unreal/tools/cloud-tests/run.sh,
//    avec la même règle d'aplatissement des listes (« <clé>_<index> »).

#include "CoreMinimal.h"

#ifdef BS_CLOUD_TESTS

#include <map>
#include <string>
#include "BSEnemyJsonFixture.h"

namespace BSEnemyTestData
{
	/** enemies.json > types > Type > Key (Default si absente). */
	inline float Number(const TCHAR* Type, const TCHAR* Key, float Default)
	{
		const auto& M = BSEnemyJsonFixture::Types();
		const auto It = M.find(std::string(Type) + "." + Key);
		return It == M.end() ? Default : It->second;
	}
	/** enemies.json > Key (réglages communs : min_telegraph, prep_jitter…). */
	inline float Root(const TCHAR* Key, float Default)
	{
		const auto& M = BSEnemyJsonFixture::Root();
		const auto It = M.find(Key);
		return It == M.end() ? Default : It->second;
	}
	/** Vrai si la fiche existe dans enemies.json. */
	inline bool HasType(const TCHAR* Type) { return BSEnemyJsonFixture::TypeIds().count(Type) > 0; }
}

#else

#include "Data/BSGameDataLoader.h"
#include "Data/BSGameDataSubsystem.h"
#include "Dom/JsonObject.h"

namespace BSEnemyTestData
{
	inline TSharedPtr<FJsonObject> Raw()
	{
		static TSharedPtr<FJsonObject> Cached;
		if (!Cached.IsValid())
		{
			TArray<FString> Errors;
			Cached = FBSGameDataLoader::ReadJsonFile(UBSGameDataSubsystem::ResolveDataDirectory() / TEXT("enemies.json"), Errors);
		}
		return Cached;
	}
	inline bool HasType(const TCHAR* Type)
	{
		const TSharedPtr<FJsonObject>* Types = nullptr;
		return Raw().IsValid() && Raw()->TryGetObjectField(TEXT("types"), Types) && Types && (*Types)->HasField(Type);
	}
	inline float Number(const TCHAR* Type, const TCHAR* Key, float Default)
	{
		const TSharedPtr<FJsonObject>* Types = nullptr;
		const TSharedPtr<FJsonObject>* Fiche = nullptr;
		if (!Raw().IsValid() || !Raw()->TryGetObjectField(TEXT("types"), Types) || !Types || !(*Types)->TryGetObjectField(Type, Fiche) || !Fiche)
		{
			return Default;
		}
		FBSEnemyData Data;
		TArray<FString> Errors;
		FBSGameDataLoader::ParseEnemy(FName(Type), *Fiche, Data, Errors);
		return Data.GetNumber(FName(Key), Default);
	}
	inline float Root(const TCHAR* Key, float Default)
	{
		double Value = 0.0;
		return Raw().IsValid() && Raw()->TryGetNumberField(Key, Value) ? static_cast<float>(Value) : Default;
	}
}

#endif

namespace BSEnemyTestData
{
	/** Lecteur pour les FromData des cerveaux (même signature que dans les acteurs). */
	struct FGetter
	{
		const TCHAR* Type;
		float operator()(const TCHAR* Key, float Default) const { return Number(Type, Key, Default); }
	};
	struct FRootGetter
	{
		float operator()(const TCHAR* Key, float Default) const { return Root(Key, Default); }
	};
}
