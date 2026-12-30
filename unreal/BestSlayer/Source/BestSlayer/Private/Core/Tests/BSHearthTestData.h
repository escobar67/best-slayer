#pragma once

#include "BSCoreTestData.h"
#include "Core/BSHearth.h"
#include "Hero/Common/BSFlatJson.h"

#ifdef BS_CLOUD_TESTS
#include "BSFoyerFixture.h"
#else
#include "Data/BSDataTuning.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#endif

/** Données du Foyer telles que le jeu les lit : réglages d'Unreal compris. */
namespace BSHearthTestData
{
	inline FBSSaveValue Hearth()
	{
		std::string Text;
#ifdef BS_CLOUD_TESTS
		Text = BSFoyerFixture::Hearth();
#else
		FString Raw;
		if (FFileHelper::LoadFileToString(Raw, *(FPaths::ProjectDir() / TEXT("Data/foyer.json")))) { Text = BSSaveJson::ToUtf8(Raw); }
#endif
		FBSSaveValue Out;
		BSSaveJson::Parse(Text, Out);
		return Out;
	}

	inline FBSFlatJson Tuned(const TCHAR* File)
	{
		FBSFlatJson Out;
#ifdef BS_CLOUD_TESTS
		for (const BSFoyerFixture::FEntry& E : BSFoyerFixture::Entries)
		{
			if (FString(E.File) != FString(File)) { continue; }
			if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); }
		}
#else
		const BSDataTuning::FScopedOn On;
		TArray<FString> Errors;
		BSFlatJsonLoader::LoadDataFile(File, Out, Errors);
#endif
		return Out;
	}

	inline FBSProfileConfig Config()
	{
		FBSProfileConfig Out = BSCoreTestData::SaveConfig();
		Out.SetHearth(Hearth());
		return Out;
	}
}
