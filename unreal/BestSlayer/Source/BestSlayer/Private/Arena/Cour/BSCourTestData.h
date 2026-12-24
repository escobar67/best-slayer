#pragma once

// JSON de la Cour pour les tests : les VRAIES données du jeu (cloud : cour.fixture.sh ; PC : BSFlatJsonLoader).

#include "Arena/Cour/BSCourLayout.h"

#ifdef BS_CLOUD_TESTS
#include "BSCourJsonFixture.h"
#else
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Misc/Paths.h"
#endif

namespace BSCourTestData
{
	struct FFiles
	{
		FBSFlatJson Arena, Waves, Maps, Grade, Render;
		TArray<FString> Errors;
	};

	inline const FFiles& Files()
	{
		static const FFiles Loaded = []
		{
			FFiles F;
#ifdef BS_CLOUD_TESTS
			BSCourJsonFixture::LoadArena(F.Arena);
			BSCourJsonFixture::LoadWaves(F.Waves);
			BSCourJsonFixture::LoadMaps(F.Maps);
			BSCourJsonFixture::LoadGrade(F.Grade);
			BSCourJsonFixture::LoadRender(F.Render);
#else
			BSFlatJsonLoader::LoadDataFile(TEXT("arena_layout.json"), F.Arena, F.Errors);
			BSFlatJsonLoader::LoadDataFile(TEXT("arena_waves.json"), F.Waves, F.Errors);
			BSFlatJsonLoader::LoadDataFile(TEXT("arena_maps.json"), F.Maps, F.Errors);
			BSFlatJsonLoader::LoadDataFile(TEXT("arena_grade.json"), F.Grade, F.Errors);
			BSFlatJsonLoader::LoadFile(FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Data/arena_render_cour.json")), F.Render, F.Errors);
#endif
			return F;
		}();
		return Loaded;
	}

	/** Disposition lue, relief pas encore tiré ; bOk faux si une clé manque. */
	inline FBSCourLayout Read(EBSCourPlace Place, bool& bOk)
	{
		const FFiles& F = Files();
		FBSCourLayout Out;
		TArray<FString> Errors = F.Errors;
		bOk = FBSCourLayout::Parse(Place, F.Arena, F.Waves, F.Maps, F.Grade, F.Render, Out, Errors) && Errors.Num() == 0;
		return Out;
	}
}
