#include "Core/BSQualityLevel.h"

#include "BestSlayer.h"
#include "Data/BSGamePaths.h"
#include "HAL/IConsoleManager.h"
#include "Hero/Common/BSFlatJsonLoader.h"

namespace BSQualityLevelImpl
{
	int32 GroupLevel(const TCHAR* Group)
	{
		const IConsoleVariable* Level = IConsoleManager::Get().FindConsoleVariable(Group);
		return Level != nullptr ? Level->GetInt() : FBSQualityTiers::Levels - 1;
	}
}

const FBSQualityTiers& BSQualityLevel::Tiers()
{
	static const FBSQualityTiers Loaded = []
	{
		FBSQualityTiers T;
		FBSFlatJson Json;
		TArray<FString> Errors;
		if (BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/niveaux_qualite.json")), Json, Errors)) { T.Load(Json); }
		for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("Niveaux de qualité : %s"), *Error); }
		return T;
	}();
	return Loaded;
}

float BSQualityLevel::FoeReach()
{
	return FBSQualityTiers::At(Tiers().FoeReach, BSQualityLevelImpl::GroupLevel(TEXT("sg.ViewDistanceQuality")));
}

float BSQualityLevel::FxDensity()
{
	return FBSQualityTiers::At(Tiers().FxDensity, BSQualityLevelImpl::GroupLevel(TEXT("sg.EffectsQuality")));
}
