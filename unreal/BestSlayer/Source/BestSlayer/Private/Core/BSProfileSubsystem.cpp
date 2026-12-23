#include "Core/BSProfileSubsystem.h"

#include "BestSlayer.h"
#include "Core/BSContentHash.h"
#include "Core/BSSettingsSubsystem.h"
#include "CoreGlobals.h"
#include "Data/BSGameDataSubsystem.h"
#include "HAL/PlatformMisc.h"
#include "Misc/Paths.h"

namespace BSProfileSubsystemDetail
{
	TWeakObjectPtr<UBSProfileSubsystem> ActiveProfile;

	bool ReadGameData(const std::string& Name, std::string& Out)
	{
		return FBSEngineDisk::ReadWhole(FPaths::Combine(UBSGameDataSubsystem::ResolveDataDirectory(), BSSaveJson::FromUtf8(Name)), Out);
	}

	FBSSaveValue GameJson(const char* Name)
	{
		std::string Text;
		FBSSaveValue Out;
		if (!ReadGameData(Name, Text) || !BSSaveJson::Parse(Text, Out))
		{
			UE_LOG(LogBestSlayer, Error, TEXT("Profil : %s illisible, valeurs de départ prises."), *BSSaveJson::FromUtf8(Name));
			return FBSSaveValue::Object();
		}
		return Out;
	}
}

UBSProfileSubsystem* UBSProfileSubsystem::Get() { return BSProfileSubsystemDetail::ActiveProfile.Get(); }

bool UBSProfileSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return !IsRunningCommandlet() && Super::ShouldCreateSubsystem(Outer);
}

FBSProfileConfig UBSProfileSubsystem::ReadConfig()
{
	using namespace BSProfileSubsystemDetail;
	FBSProfileConfig Config = FBSProfileConfig::FromData(GameJson("progression.json"), GameJson("meta.json"), GameJson("arena_waves.json"));
	const FBSContentStamp Stamp = BSContentHash::Compute(&ReadGameData);
	Config.DataVersion = Stamp.DataVersion;
	Config.ContentHash = Stamp.Hash;
	return Config;
}

bool UBSProfileSubsystem::ReadGodotProfile(std::string& Out)
{
	const FString Roaming = FPlatformMisc::GetEnvironmentVariable(TEXT("APPDATA"));
	return !Roaming.IsEmpty() && FBSEngineDisk::ReadWhole(FPaths::Combine(Roaming, TEXT("Godot/app_userdata/BestSlayer/profile.json")), Out);
}

void UBSProfileSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Notice.Configure(BSProfileSubsystemDetail::GameJson("hud.json"));
	if (UBSSettingsSubsystem* Settings = Collection.InitializeDependency<UBSSettingsSubsystem>())
	{
		SettingsFailedHandle = Settings->OnSaveFailed.AddUObject(this, &UBSProfileSubsystem::Say);
		if (Settings->GetStore().WasDamaged())
		{
			Say(TEXT("Tes options étaient illisibles : elles sont revenues au départ (l'ancien fichier est conservé)."));
		}
		else if (Settings->GetStore().IsLocked())
		{
			Say(TEXT("Tes options sont tenues par un autre programme : elles reviendront au prochain lancement."));
		}
	}
	Disk = MakeUnique<FBSEngineDisk>(FBSEngineDisk::PlayerFolder());
	Store = MakeUnique<FBSProfileStore>(*Disk, ReadConfig());
	Store->OnSaved = [this](const std::string& Reason)
	{
		UE_LOG(LogBestSlayer, Verbose, TEXT("Profil écrit (%s)."), *BSSaveJson::FromUtf8(Reason));
		Notice.NoteSaved();
		OnSaved.Broadcast();
	};
	Store->OnSaveFailed = [this](const FString& Message)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("%s"), *Message);
		Say(TEXT("La sauvegarde n'a pas pu être écrite. Le jeu réessaie chaque minute et à la fermeture."));
	};
	Store->OnNotice = [this](const FString& Message)
	{
		UE_LOG(LogBestSlayer, Display, TEXT("%s"), *Message);
		Say(Message);
	};
	std::string Godot;
	const bool bGodot = ReadGodotProfile(Godot);
	Store->Load(bGodot ? &Godot : nullptr);
	UE_LOG(LogBestSlayer, Log, TEXT("Profil lu dans %s%s."), *Disk->GetFolder(), Store->IsReadOnly() ? TEXT(" (lecture seule : le jeu est déjà ouvert)") : TEXT(""));
	// Horloge du moteur et non du monde : elle bat aussi pendant la pause et les chargements, sinon le verrou se périme
	Heartbeat = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UBSProfileSubsystem::HandleHeartbeat),
		static_cast<float>(FBSProfileStore::LockHeartbeatS));
	BSProfileSubsystemDetail::ActiveProfile = this;
}

void UBSProfileSubsystem::Say(const FString& Message)
{
	Notice.Say(Message);
	OnMessage.Broadcast(Message);
}

void UBSProfileSubsystem::Deinitialize()
{
	if (UBSSettingsSubsystem* Settings = UBSSettingsSubsystem::Get())
	{
		Settings->OnSaveFailed.Remove(SettingsFailedHandle);
	}
	FTSTicker::GetCoreTicker().RemoveTicker(Heartbeat);
	OnClosing.Broadcast();
	if (Store.IsValid())
	{
		Store->Close();
	}
	if (Get() == this)
	{
		BSProfileSubsystemDetail::ActiveProfile.Reset();
	}
	Super::Deinitialize();
}

bool UBSProfileSubsystem::HandleHeartbeat(float /*DeltaTime*/)
{
	// Peut tomber en plein combat : un fichier tenu attendra la minute suivante plutôt que de figer l'image
	Disk->bPatient = false;
	Store->TouchLock();
	Disk->bPatient = true;
	return true;
}

void UBSProfileSubsystem::RecordMatch(EBSMatchResult Result, const FBSMatchMeasures& Measures)
{
	if (!Store->IsMatchOpen())
	{
		return;
	}
	Store->RecordMatch(Result, Measures);
	OnMatchRecorded.Broadcast(Store->GetLastReport());
}
