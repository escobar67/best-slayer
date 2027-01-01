#include "Core/BSCoreMenuBridge.h"
#include "Core/BSLangue.h"
#include "Core/BSProfileSubsystem.h"
#include "Core/BSSettingsSubsystem.h"
#include "CoreGlobals.h"
#include "Data/BSGameDataSubsystem.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"

namespace BSCoreMenuBridgeEngine
{
	const TCHAR* OldSection = TEXT("BestSlayer.Menus");

	FString HeroName(const std::string& Id)
	{
		static std::map<std::string, FString> Names;
		const auto Known = Names.find(Id);
		if (Known != Names.end())
		{
			return BSLangue::Tr(Known->second);
		}
		FString Name = BSSaveJson::FromUtf8(Id);
		std::string Text;
		FBSSaveValue Hero;
		// L'identifiant vient du fichier du joueur : il ne doit pas pouvoir désigner un autre dossier
		const bool bSafe = !Id.empty() && Id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == std::string::npos;
		if (bSafe && FBSEngineDisk::ReadWhole(FPaths::Combine(UBSGameDataSubsystem::ResolveDataDirectory(), TEXT("heroes"), Name + TEXT(".json")), Text)
			&& BSSaveJson::Parse(Text, Hero) && Hero["name"].IsText())
		{
			Name = BSSaveJson::FromUtf8(Hero["name"].AsText());
		}
		Names[Id] = Name;
		return BSLangue::Tr(Name);
	}

	void ReadKey(const TCHAR* Name, float& V) { GConfig->GetFloat(OldSection, Name, V, GGameUserSettingsIni); }
	void ReadKey(const TCHAR* Name, int32& V) { GConfig->GetInt(OldSection, Name, V, GGameUserSettingsIni); }
	void ReadKey(const TCHAR* Name, bool& V) { GConfig->GetBool(OldSection, Name, V, GGameUserSettingsIni); }
}

bool BSCoreMenuBridge::ReadOldSettings(FBSGameSettings& InOut)
{
	using namespace BSCoreMenuBridgeEngine;
	FString Probe;
	if (GConfig == nullptr || !GConfig->GetString(OldSection, TEXT("Master"), Probe, GGameUserSettingsIni))
	{
		return false;
	}
	FBSMenuSettings V = ToMenu(InOut);
	ReadKey(TEXT("Master"), V.Master);
	ReadKey(TEXT("Music"), V.Music);
	ReadKey(TEXT("Effects"), V.Effects);
	ReadKey(TEXT("Ambience"), V.Ambience);
	ReadKey(TEXT("Voices"), V.Voices);
	ReadKey(TEXT("Interface"), V.Interface);
	ReadKey(TEXT("WindowMode"), V.WindowMode);
	ReadKey(TEXT("VSync"), V.bVSync);
	ReadKey(TEXT("FpsLimit"), V.FpsLimit);
	ReadKey(TEXT("RenderScale"), V.RenderScale);
	ReadKey(TEXT("Quality"), V.Quality);
	ReadKey(TEXT("HudScale"), V.HudScale);
	ReadKey(TEXT("HudOpacity"), V.HudOpacity);
	ReadKey(TEXT("Colorblind"), V.Colorblind);
	ReadKey(TEXT("CinematicCamera"), V.Cinematic);
	ReadKey(TEXT("ReduceMotion"), V.bReduceMotion);
	ReadKey(TEXT("Photosensitive"), V.bPhotosensitive);
	ReadKey(TEXT("MouseSensitivity"), V.MouseSensitivity);
	ReadKey(TEXT("PadSensitivity"), V.PadSensitivity);
	ReadKey(TEXT("InvertY"), V.bInvertY);
	ReadKey(TEXT("AimAssist"), V.bAimAssist);
	ReadKey(TEXT("OfferReserve"), V.bOfferReserve);
	InOut = FromMenu(BSMenuOptions::Clamp(V), InOut);
	return true;
}

FBSMenuSettings BSCoreMenuBridge::LoadSettings() { return BSMenuOptions::Clamp(ToMenu(UBSSettingsSubsystem::Current())); }

FBSMenuMachine BSCoreMenuBridge::MachineFor(const UBSSettingsSubsystem& Owner)
{
	const FBSMachineReading Reading = Owner.GetMachine();
	const FBSMachineRules Rules = Owner.GetMachineRules();
	FBSMenuMachine Out;
	Out.WindowLines = BSMachine::WindowLines(Reading.ScreenLines);
	Out.bRays = Reading.bRays;
	Out.bWindow = !GIsEditor;
	if (Reading.Gpu >= 0.f)
	{
		Out.Bench = BS_SAY("Carte : %d. Processeur : %d. Une RTX 3070 fait environ 500.", FMath::RoundToInt(Reading.Gpu), FMath::RoundToInt(Reading.Cpu));
	}
	if (Rules.Tiers.Num() > 0)
	{
		Out.ForProfile = [Rules, Reading](const FBSMenuSettings& Old, int32 Profile)
		{
			FBSGameSettings S = FromMenu(Old, UBSSettingsSubsystem::Current());
			Rules.Apply(S, Profile, Reading);
			return ToMenu(S);
		};
	}
	return Out;
}

TArray<BSCoreMenuBridge::FCommandLine> BSCoreMenuBridge::LoadCommands()
{
	const UBSSettingsSubsystem* Active = UBSSettingsSubsystem::Get();
	return Active != nullptr ? Commands(Active->GetStore().GetBindings(), Active->GetLayout()) : Commands(BSSettingsModel::DefaultBindings(), FBSKeyLayout());
}

void BSCoreMenuBridge::SaveSettings(const FBSMenuSettings& Settings, const FBSMenuSettings& Seen)
{
	if (UBSSettingsSubsystem* Active = UBSSettingsSubsystem::Get())
	{
		Active->ChangeSoon(Merge(Settings, Seen, Active->GetStore().Get()));
	}
}

FBSMenuProfile BSCoreMenuBridge::LoadProfile()
{
	const UBSProfileSubsystem* Active = UBSProfileSubsystem::Get();
	return Active != nullptr ? ToMenu(Active->GetStore(), &BSCoreMenuBridgeEngine::HeroName) : FBSMenuProfile();
}

void BSCoreMenuBridge::SaveProfile(const FBSMenuProfile& Profile)
{
	UBSProfileSubsystem* Active = UBSProfileSubsystem::Get();
	if (Active == nullptr || Profile.Last.Hero.IsEmpty())
	{
		return;
	}
	Active->GetStore().RememberLaunch(LaunchToSave(Profile.Last));
}
