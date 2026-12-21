#pragma once

// JSON du jeu aplatis (FBSFlatJson) pour les tests des héros du roster : les tests tournent sur les VRAIES données.
//  - Unreal (PC) : lus par BSFlatJsonLoader dans le dossier des données (UBSGameDataSubsystem::ResolveDataDirectory).
//  - Cloud (g++) : BSHeroJsonFixture.h, généré par unreal/tools/cloud-tests/modules/heros_commun.fixture.sh.

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"

#ifdef BS_CLOUD_TESTS

#include "BSHeroJsonFixture.h"

namespace BSHeroTestData
{
	/** Fichier relatif au dossier des données (« stats.json », « heroes/severe.json ») ; faux s'il n'existe pas. */
	inline bool Load(const TCHAR* Relative, FBSFlatJson& Out)
	{
		const auto& M = BSHeroJsonFixture::Files();
		const auto It = M.find(Relative);
		if (It == M.end())
		{
			return false;
		}
		for (const BSHeroJsonFixture::FEntry& E : It->second)
		{
			if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); }
		}
		return true;
	}
}

#else

#include "Hero/Common/BSFlatJsonLoader.h"

namespace BSHeroTestData
{
	inline bool Load(const TCHAR* Relative, FBSFlatJson& Out)
	{
		TArray<FString> Errors;
		return BSFlatJsonLoader::LoadDataFile(Relative, Out, Errors);
	}
}

#endif
