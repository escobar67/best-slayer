#pragma once

// Valeurs de bosses.json pour les tests des boss : les scénarios tournent sur les VRAIES données du jeu.
//  - Unreal (PC) : lues par le lecteur de la partie courte (FBSGameDataLoader::ParseBossCommon, ParseBoss).
//  - Cloud (g++) : BSBossJsonFixture.h, généré depuis assets/data/bosses.json par modules/boss.fixture.sh, avec les
//    mêmes règles (nombres imbriqués en clés pointées, listes en « <clé>_<i> », phases sinon phase2_at).

#include "CoreMinimal.h"
#include "Data/BSGameDataTypes.h"

#ifdef BS_CLOUD_TESTS

#include "BSBossJsonFixture.h"

namespace BSBossTestData
{
	inline FBSBossCommonData Common() { return BSBossJsonFixture::Common(); }
	/** bosses.json > Id ; faux si le boss n'existe pas. */
	inline bool Boss(const FName& Id, FBSBossData& Out) { return BSBossJsonFixture::Boss(Id, Out); }
}

#else

#include "Data/BSGameDataLoader.h"
#include "Data/BSGameDataSubsystem.h"
#include "Dom/JsonObject.h"

namespace BSBossTestData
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
	inline FBSBossCommonData Common()
	{
		FBSBossCommonData C;
		TArray<FString> Errors;
		if (Raw().IsValid())
		{
			FBSGameDataLoader::ParseBossCommon(Raw(), C, Errors);
		}
		return C;
	}
	inline bool Boss(const FName& Id, FBSBossData& Out)
	{
		const TSharedPtr<FJsonObject>* Obj = nullptr;
		TArray<FString> Errors;
		return Raw().IsValid() && Raw()->TryGetObjectField(Id.ToString(), Obj) && Obj && FBSGameDataLoader::ParseBoss(Id, *Obj, Out, Errors);
	}
}

#endif
