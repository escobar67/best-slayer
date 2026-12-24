#pragma once

// Octets du vrai modèle du Fanal pour les tests (assets/models/pvp/prp_fanal.glb).

#include "CoreMinimal.h"

#ifdef BS_CLOUD_TESTS
#include <cstdio>
#include "BSPvpFanalPath.h"
#else
#include "Data/BSGameDataSubsystem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#endif

namespace BSPvpFanalFile
{
	inline bool Load(TArray<uint8>& Out)
	{
#ifdef BS_CLOUD_TESTS
		std::FILE* F = std::fopen(BSPvpFanalPath::Glb, "rb");
		if (F == nullptr) { return false; }
		for (int C = std::fgetc(F); C != EOF; C = std::fgetc(F)) { Out.Add(static_cast<uint8>(C)); }
		std::fclose(F);
		return Out.Num() > 0;
#else
		return FFileHelper::LoadFileToArray(Out, *FPaths::Combine(UBSGameDataSubsystem::ResolveDataDirectory(), TEXT("../models/pvp/prp_fanal.glb")));
#endif
	}
}
