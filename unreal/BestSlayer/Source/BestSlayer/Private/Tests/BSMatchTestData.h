#pragma once

// JSON du jeu aplatis pour les tests BestSlayer.Match.* : les VRAIES données, lues par BSFlatJsonLoader sur le PC, par
// BSMatchJsonFixture.h au cloud (unreal/tools/cloud-tests/modules/match.fixture.sh).

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"

#ifdef BS_CLOUD_TESTS

#include "BSMatchJsonFixture.h"

namespace BSMatchTestData
{
	/** Fichier du dossier des données (« events.json ») ; faux s'il n'existe pas. */
	inline bool Load(const TCHAR* File, FBSFlatJson& Out)
	{
		const FString Wanted(File);
		bool bFound = false;
		for (const BSMatchJsonFixture::FEntry& E : BSMatchJsonFixture::Entries)
		{
			if (FString(E.File) == Wanted)
			{
				bFound = true;
				if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); }
			}
		}
		return bFound;
	}
}

#else

#include "Hero/Common/BSFlatJsonLoader.h"

namespace BSMatchTestData
{
	inline bool Load(const TCHAR* File, FBSFlatJson& Out)
	{
		TArray<FString> Errors;
		return BSFlatJsonLoader::LoadDataFile(File, Out, Errors);
	}
}

#endif
