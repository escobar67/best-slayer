#pragma once

// JSON des vagues et des Élites pour les tests : les VRAIES données du jeu, comme BSHeroTestData.h.
//  - Unreal (PC) : lus par BSFlatJsonLoader.
//  - Cloud (g++) : BSWaveJsonFixture.h, généré par unreal/tools/cloud-tests/modules/vagues_elites.fixture.sh.

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Progression/BSGameRng.h"
#include "Waves/BSWavePlacer.h"
#include "Waves/BSWaveTables.h"

#ifdef BS_CLOUD_TESTS
#include "BSWaveJsonFixture.h"
#include <cstring>
#else
#include "Hero/Common/BSFlatJsonLoader.h"
#endif

namespace BSWaveTestData
{
	inline FBSFlatJson Load(const TCHAR* Relative)
	{
		FBSFlatJson Out;
#ifdef BS_CLOUD_TESTS
		for (const BSWaveJsonFixture::FEntry& E : BSWaveJsonFixture::Entries)
		{
			if (std::strcmp(E.File, Relative) != 0) { continue; }
			if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); }
		}
#else
		TArray<FString> Errors;
		BSFlatJsonLoader::LoadDataFile(Relative, Out, Errors);
#endif
		return Out;
	}

	/** Tables d'une partie ; bAllTypes : aussi les types que le jeu Unreal ne sait pas encore faire apparaître. */
	inline FBSWaveTables Tables(const FString& Difficulty, const FString& Map, bool bAllTypes, const FString& Mode = FString())
	{
		static const FBSFlatJson Waves = Load(TEXT("arena_waves.json"));
		static const FBSFlatJson Enemies = Load(TEXT("enemies.json"));
		static const FBSFlatJson Maps = Load(TEXT("arena_maps.json"));
		FBSWaveSelection S;
		S.Difficulty = Difficulty;
		S.Map = Map;
		S.Mode = Mode;
		if (!bAllTypes)
		{
			S.AvailableTypes = {TEXT("faucheur"), TEXT("tireur"), TEXT("tank"), TEXT("petard")};
		}
		FBSWaveTables Out;
		TArray<FString> Errors;
		FBSWaveTables::Build(Waves, Enemies, Maps, S, Out, Errors);
		return Out;
	}

	/** Sol libre partout, sauf ce que le test occupe : un bloc de 8 m au centre et un pilier en (12 ; 5) si bObstacles. */
	class FGround final : public IBSWaveGround
	{
	public:
		explicit FGround(bool bInObstacles = false) : bObstacles(bInObstacles) {}
		virtual bool IsFree(const FVector2D& P) const override
		{
			return !bObstacles || (FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y)) > 4.0 && BSWavePlacer::Distance(P, FVector2D(12.0, 5.0)) > 2.0);
		}

	private:
		bool bObstacles;
	};
}
