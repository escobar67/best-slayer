#include "UI/Menus/BSMenuTravel.h"

#include "UI/Menus/BSMenuSeed.h"

namespace BSMenuTravelDetail
{
	void AddOption(FString& Out, const TCHAR* Key, const FString& Value)
	{
		if (!Value.IsEmpty())
		{
			Out = Out + FString(TEXT("?")) + FString(Key) + FString(TEXT("=")) + Value;
		}
	}
}

const FString& BSMenuTravel::FullGameMode()
{
	static const FString Path = FString(TEXT("/Script/BestSlayer.BSMatchGameMode"));
	return Path;
}

const FString& BSMenuTravel::MiniGameMode()
{
	static const FString Path = FString(TEXT("/Script/BestSlayer.BSGameMode"));
	return Path;
}

bool BSMenuTravel::IsFullGame(const FBSMenuLaunch& Launch)
{
	return Launch.Mode != FString(TEXT("mini"));
}

FString BSMenuTravel::Options(const FBSMenuLaunch& Launch)
{
	const bool bFull = IsFullGame(Launch);
	FString Out = FString(TEXT("game=")) + (bFull ? FullGameMode() : MiniGameMode());
	if (!bFull)
	{
		// Un seul héros et une seule arène : rien d'autre à dire
		return Out;
	}
	using BSMenuTravelDetail::AddOption;
	AddOption(Out, TEXT("BSHero"), Launch.Hero);
	AddOption(Out, TEXT("BSMode"), Launch.Mode);
	AddOption(Out, TEXT("BSMap"), Launch.Map);
	AddOption(Out, TEXT("BSDifficulty"), Launch.Difficulty);
	FString Trials;
	for (const FString& Trial : Launch.Trials) { Trials = Trials.IsEmpty() ? Trial : Trials + FString(TEXT(",")) + Trial; }
	AddOption(Out, TEXT("BSEpreuves"), Trials);
	if (Launch.Seed != 0)
	{
		// La partie lit une graine sur 32 bits : la même graine tapée donne toujours la même partie
		AddOption(Out, TEXT("BSSeed"), FString::FromInt(BSMenuSeed::ToRunSeed(Launch.Seed)));
	}
	return Out;
}

FString BSMenuTravel::ResumeOptions(const FBSMenuLaunch& Launch)
{
	FBSMenuLaunch Kept = Launch;
	Kept.Trials.Reset(); // déjà dans la partie reprise, avec ses mutateurs
	Kept.Seed = 0; // la graine de la partie est gardée telle quelle, elle ne repasse pas par la saisie
	return Options(Kept) + FString(TEXT("?BSResume=1"));
}

FString BSMenuTravel::WaitingOptions()
{
	return FString(TEXT("game=")) + FullGameMode();
}

FString BSMenuTravel::CourtOptions(const FString& Hero)
{
	using BSMenuTravelDetail::AddOption;
	FString Out = FString(TEXT("game=/Script/BestSlayer.BSPracticeGameMode"));
	AddOption(Out, TEXT("BSHero"), Hero);
	AddOption(Out, TEXT("BSMap"), FString(TEXT("astres_morts")));
	AddOption(Out, TEXT("BSBoss"), FString(TEXT("astrarique")));
	return Out;
}

FString BSMenuTravel::VersusOptions()
{
	return FString(TEXT("game=/Script/BestSlayer.BSPvpGameMode"));
}
