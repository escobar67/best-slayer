#include "UI/Menus/BSMenuDataLoader.h"

#include "Data/BSGameDataSubsystem.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace BSMenuDataDetail
{
	const TCHAR* SettingsSection = TEXT("BestSlayer.Menus");
	const TCHAR* ProfileSection = TEXT("BestSlayer.Profil");

	/** Un seul parcours pour lire et écrire : une clé ne peut pas être sauvée sous un nom et relue sous un autre. */
	struct FStore
	{
		const TCHAR* Section;
		bool bSave;

		void Key(const TCHAR* Name, float& V) const
		{
			bSave ? GConfig->SetFloat(Section, Name, V, GGameUserSettingsIni) : static_cast<void>(GConfig->GetFloat(Section, Name, V, GGameUserSettingsIni));
		}
		void Key(const TCHAR* Name, int32& V) const
		{
			bSave ? GConfig->SetInt(Section, Name, V, GGameUserSettingsIni) : static_cast<void>(GConfig->GetInt(Section, Name, V, GGameUserSettingsIni));
		}
		void Key(const TCHAR* Name, bool& V) const
		{
			bSave ? GConfig->SetBool(Section, Name, V, GGameUserSettingsIni) : static_cast<void>(GConfig->GetBool(Section, Name, V, GGameUserSettingsIni));
		}
		void Key(const TCHAR* Name, FString& V) const
		{
			bSave ? GConfig->SetString(Section, Name, *V, GGameUserSettingsIni) : static_cast<void>(GConfig->GetString(Section, Name, V, GGameUserSettingsIni));
		}
	};

	void Walk(const FStore& Store, FBSMenuSettings& V)
	{
		Store.Key(TEXT("Master"), V.Master);
		Store.Key(TEXT("Music"), V.Music);
		Store.Key(TEXT("Effects"), V.Effects);
		Store.Key(TEXT("Ambience"), V.Ambience);
		Store.Key(TEXT("Voices"), V.Voices);
		Store.Key(TEXT("Interface"), V.Interface);
		Store.Key(TEXT("WindowMode"), V.WindowMode);
		Store.Key(TEXT("VSync"), V.bVSync);
		Store.Key(TEXT("FpsLimit"), V.FpsLimit);
		Store.Key(TEXT("RenderScale"), V.RenderScale);
		Store.Key(TEXT("Quality"), V.Quality);
		Store.Key(TEXT("HudScale"), V.HudScale);
		Store.Key(TEXT("HudOpacity"), V.HudOpacity);
		Store.Key(TEXT("Colorblind"), V.Colorblind);
		Store.Key(TEXT("CinematicCamera"), V.Cinematic);
		Store.Key(TEXT("ReduceMotion"), V.bReduceMotion);
		Store.Key(TEXT("Photosensitive"), V.bPhotosensitive);
		Store.Key(TEXT("MouseSensitivity"), V.MouseSensitivity);
		Store.Key(TEXT("PadSensitivity"), V.PadSensitivity);
		Store.Key(TEXT("InvertY"), V.bInvertY);
		Store.Key(TEXT("AimAssist"), V.bAimAssist);
		Store.Key(TEXT("OfferReserve"), V.bOfferReserve);
	}

	void Walk(const FStore& Store, FBSMenuProfile& V)
	{
		Store.Key(TEXT("Games"), V.Games);
		Store.Key(TEXT("Victories"), V.Victories);
		Store.Key(TEXT("Defeats"), V.Defeats);
		Store.Key(TEXT("Abandons"), V.Abandons);
		Store.Key(TEXT("Kills"), V.Kills);
		Store.Key(TEXT("BestLevel"), V.BestLevel);
		Store.Key(TEXT("BestTime"), V.BestTime);
		Store.Key(TEXT("Pm"), V.Pm);
		Store.Key(TEXT("Hero"), V.Last.Hero);
		Store.Key(TEXT("Map"), V.Last.Map);
		Store.Key(TEXT("Mode"), V.Last.Mode);
		Store.Key(TEXT("Difficulty"), V.Last.Difficulty);
		FString Recent = FString::Join(V.Recent, TEXT("|"));
		Store.Key(TEXT("Recent"), Recent);
		if (!Store.bSave)
		{
			V.Recent.Reset();
			Recent.ParseIntoArray(V.Recent, TEXT("|"));
		}
		// Une partie passée : « graine;héros;arène;mode;difficulté », dans l'ordre de Recent
		FString Runs;
		for (const FBSMenuLaunch& Past : V.RecentRuns)
		{
			Runs += FString::Printf(TEXT("%s;%s;%s;%s;%s|"), *Past.SeedText, *Past.Hero, *Past.Map, *Past.Mode, *Past.Difficulty);
		}
		Store.Key(TEXT("RecentRuns"), Runs);
		if (!Store.bSave)
		{
			V.RecentRuns.Reset();
			TArray<FString> Rows;
			Runs.ParseIntoArray(Rows, TEXT("|"));
			for (const FString& Row : Rows)
			{
				TArray<FString> Parts;
				Row.ParseIntoArray(Parts, TEXT(";"), false);
				Parts.SetNum(5);
				FBSMenuLaunch Past;
				Past.SeedText = Parts[0];
				Past.Hero = Parts[1];
				Past.Map = Parts[2];
				Past.Mode = Parts[3];
				Past.Difficulty = Parts[4];
				V.RecentRuns.Add(Past);
			}
			// Profil d'avant l'historique rejouable : ses lignes n'ont pas de graine
			V.RecentRuns.SetNum(V.Recent.Num());
		}
	}
}

bool BSMenuDataLoader::LoadFiles(FBSMenuFiles& Out, TArray<FString>& OutErrors)
{
	const FString Assets = FPaths::Combine(UBSGameDataSubsystem::ResolveDataDirectory(), TEXT(".."));
	const FString PoPath = FPaths::Combine(Assets, TEXT("i18n"), TEXT("fr.po"));
	bool bOk = FFileHelper::LoadFileToString(Out.Po, *PoPath);
	if (!bOk)
	{
		OutErrors.Add(FString::Printf(TEXT("%s illisible"), *PoPath));
	}
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("hud.json"), Out.Hud, OutErrors);
	BSMenuOptions::SetHudBounds(Out.Hud);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("arena_maps.json"), Out.Maps, OutErrors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("arena_waves.json"), Out.Waves, OutErrors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("meta.json"), Out.Meta, OutErrors);
	bOk &= BSFlatJsonLoader::LoadFile(FPaths::Combine(Assets, TEXT("ui"), TEXT("maps"), TEXT("map_art.json")), Out.MapArt, OutErrors);
	bOk &= BSFlatJsonLoader::LoadFile(FPaths::Combine(Assets, TEXT("ui"), TEXT("credits.json")), Out.Credits, OutErrors);
	for (const FString& Id : BSMenuCatalog::HeroIds())
	{
		FBSFlatJson Hero;
		bOk &= BSFlatJsonLoader::LoadDataFile(FString::Printf(TEXT("heroes/%s.json"), *Id), Hero, OutErrors);
		Out.Heroes.Add(Hero);
	}
	return bOk;
}

FBSMenuSettings BSMenuDataLoader::LoadSettings()
{
	FBSMenuSettings Settings;
	if (GConfig != nullptr)
	{
		BSMenuDataDetail::Walk(BSMenuDataDetail::FStore{BSMenuDataDetail::SettingsSection, false}, Settings);
	}
	return BSMenuOptions::Clamp(Settings);
}

void BSMenuDataLoader::SaveSettings(const FBSMenuSettings& Settings)
{
	if (GConfig != nullptr)
	{
		FBSMenuSettings Copy = Settings;
		BSMenuDataDetail::Walk(BSMenuDataDetail::FStore{BSMenuDataDetail::SettingsSection, true}, Copy);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

FBSMenuProfile BSMenuDataLoader::LoadProfile()
{
	FBSMenuProfile Profile;
	if (GConfig != nullptr)
	{
		BSMenuDataDetail::Walk(BSMenuDataDetail::FStore{BSMenuDataDetail::ProfileSection, false}, Profile);
	}
	return Profile;
}

void BSMenuDataLoader::SaveProfile(const FBSMenuProfile& Profile)
{
	if (GConfig != nullptr)
	{
		FBSMenuProfile Copy = Profile;
		BSMenuDataDetail::Walk(BSMenuDataDetail::FStore{BSMenuDataDetail::ProfileSection, true}, Copy);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}
