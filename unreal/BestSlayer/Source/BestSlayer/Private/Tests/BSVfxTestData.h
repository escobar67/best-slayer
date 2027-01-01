#pragma once

// Vraies données des effets pour les tests : assets/data (feedback.json, heroes/*.json) et Data/vfx.json du projet Unreal.
//  - Unreal (PC) : lues par BSFlatJsonLoader.
//  - Cloud (g++) : BSVfxJsonFixture.h, généré par unreal/tools/cloud-tests/modules/vfx.fixture.sh.

#include "CoreMinimal.h"
#include "Vfx/BSVfxConfig.h"

#ifdef BS_CLOUD_TESTS
#include "BSVfxJsonFixture.h"
#else
#include "Data/BSDataTuning.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Misc/Paths.h"
#endif

namespace BSVfxTestData
{
#ifdef BS_CLOUD_TESTS
	inline bool Load(const TCHAR* Relative, FBSFlatJson& Out)
	{
		const auto& M = BSVfxJsonFixture::Files();
		const auto It = M.find(Relative);
		if (It == M.end())
		{
			return false;
		}
		for (const BSVfxJsonFixture::FEntry& E : It->second)
		{
			if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); }
		}
		return true;
	}
	/** Fichier du jeu avec ses réglages propres à Unreal (reglages/). */
	inline bool LoadTuned(const TCHAR* Name, FBSFlatJson& Out) { return Load(*(FString(Name) + TEXT("_regle.json")), Out); }
	inline bool LoadVfx(FBSFlatJson& Out) { return Load(TEXT("vfx.json"), Out); }
	inline bool LoadRemains(FBSFlatJson& Out) { return Load(TEXT("depouilles.json"), Out); }
#else
	inline bool Load(const TCHAR* Relative, FBSFlatJson& Out)
	{
		TArray<FString> Errors;
		return BSFlatJsonLoader::LoadDataFile(Relative, Out, Errors);
	}
	/** Le lecteur du moteur applique reglages/, même quand les tests tournent sous -BSSansReglages. */
	inline bool LoadTuned(const TCHAR* Name, FBSFlatJson& Out)
	{
		const BSDataTuning::FScopedOn Tuned;
		return Load(*(FString(Name) + TEXT(".json")), Out);
	}
	inline bool LoadVfx(FBSFlatJson& Out)
	{
		TArray<FString> Errors;
		return BSFlatJsonLoader::LoadFile(FPaths::ProjectDir() / TEXT("Data/vfx.json"), Out, Errors);
	}
	inline bool LoadRemains(FBSFlatJson& Out)
	{
		TArray<FString> Errors;
		return BSFlatJsonLoader::LoadFile(FPaths::ProjectDir() / TEXT("Data/depouilles.json"), Out, Errors);
	}
#endif

	inline bool LoadAll(FBSVfxSources& S)
	{
		return Load(TEXT("feedback.json"), S.Feedback) && Load(TEXT("heroes/fantassin.json"), S.Fantassin) && Load(TEXT("heroes/severe.json"), S.Severe)
			&& Load(TEXT("heroes/demain_9.json"), S.Demain9) && Load(TEXT("heroes/breche.json"), S.Breche) && LoadVfx(S.Vfx);
	}
}
