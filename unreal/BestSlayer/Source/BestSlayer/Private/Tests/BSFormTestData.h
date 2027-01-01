#pragma once

// Data/formes_armes.json pour les tests : lu par BSFlatJsonLoader sur le PC, par BSFormesFixture.h au cloud (modules/formes.fixture.sh).

#include "BSVfxTestData.h"
#include "Vfx/BSBuildForms.h"

#ifdef BS_CLOUD_TESTS
#include "BSFormesFixture.h"
#endif

namespace BSFormTestData
{
	inline bool Load(FBSFlatJson& Out)
	{
#ifdef BS_CLOUD_TESTS
		for (const BSFormesFixture::FEntry& E : BSFormesFixture::Entries)
		{
			if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); }
		}
		return true;
#else
		TArray<FString> Errors;
		return BSFlatJsonLoader::LoadFile(FPaths::ProjectDir() / TEXT("Data/formes_armes.json"), Out, Errors);
#endif
	}
}
