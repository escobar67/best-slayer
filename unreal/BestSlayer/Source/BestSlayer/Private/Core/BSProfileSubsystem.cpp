#include "Core/BSProfileSubsystem.h"
#include "Core/BSLangue.h"

#include "BestSlayer.h"
#include "Core/BSContentHash.h"
#include "Core/BSSettingsSubsystem.h"
#include "CoreGlobals.h"
#include "Data/BSGameDataSubsystem.h"
#include "Data/BSGamePaths.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/Paths.h"

namespace BSProfileSubsystemDetail
{
	TWeakObjectPtr<UBSProfileSubsystem> ActiveProfile;
	/** Le profil range les parties complètes en solo sous « arena_solo_<mode> » ; la partie ne connaît que son mode. */
	const char* const SoloPrefix = "arena_solo_";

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

TArray<FString> UBSProfileSubsystem::HearthLocked(const char* Kind) const
{
	TArray<FString> Out;
	if (Store.IsValid())
	{
		for (const std::string& Id : BSHearth::Locked(Kind, Store->Get(), Store->HearthData())) { Out.Add(BSSaveJson::FromUtf8(Id)); }
	}
	return Out;
}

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
	// Propre à Unreal : absent ou abîmé, le jeu se joue sans Foyer, rien n'est verrouillé
	std::string Text;
	FBSSaveValue Hearth;
	if (FBSEngineDisk::ReadWhole(BSGamePaths::Project(TEXT("Data/foyer.json")), Text) && BSSaveJson::Parse(Text, Hearth)) { Config.SetHearth(Hearth); }
	else { UE_LOG(LogBestSlayer, Error, TEXT("Profil : Data/foyer.json illisible, pas de Foyer.")); }
	return Config;
}

bool UBSProfileSubsystem::ReadGodotProfile(std::string& Out, bool& bOutPresent)
{
	bOutPresent = false;
	const FString Roaming = FPlatformMisc::GetEnvironmentVariable(TEXT("APPDATA"));
	const FString Folder = FPaths::Combine(Roaming, TEXT("Godot/app_userdata/BestSlayer"));
	if (Roaming.IsEmpty() || !IFileManager::Get().DirectoryExists(*Folder))
	{
		return false;   // ne pas créer le dossier d'un jeu jamais installé
	}
	// Le profil, sinon son secours le plus récent
	const FBSEngineDisk Godot(Folder);
	for (const char* Name : {"profile.json", "profile.json.bak1", "profile.json.bak2", "profile.json.bak3"})
	{
		FBSSaveValue Sound;
		bOutPresent |= Godot.Exists(Name);
		if (Godot.Read(Name, Out) && BSSaveJson::Unseal(Out, Sound))
		{
			return true;
		}
	}
	return false;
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
			Say(BS_TR("Tes options étaient illisibles : elles sont revenues au départ (l'ancien fichier est conservé)."));
		}
		else if (Settings->GetStore().IsLocked())
		{
			Say(BS_TR("Tes options sont tenues par un autre programme : elles reviendront au prochain lancement."));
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
		Say(BS_TR("La sauvegarde n'a pas pu être écrite. Le jeu réessaie chaque minute et à la fermeture."));
	};
	Store->OnNotice = [this](const FString& Message)
	{
		UE_LOG(LogBestSlayer, Display, TEXT("%s"), *Message);
		Say(Message);
	};
	std::string Godot;
	bool bPresent = false;
	const bool bGodot = ReadGodotProfile(Godot, bPresent);
	Store->Load(bGodot ? &Godot : nullptr);
	if (bPresent && !bGodot && Store->Summary().Played == 0)
	{
		Say(BS_TR("Ton profil de la version Godot n'a pas pu être lu. Relance le jeu avant de jouer pour le reprendre."));
	}
	UE_LOG(LogBestSlayer, Log, TEXT("Profil lu dans %s%s."), *Disk->GetFolder(), Store->IsReadOnly() ? TEXT(" (lecture seule pour l'instant)") : TEXT(""));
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
	// Peut tomber en plein combat : un fichier tenu attendra la minute suivante
	DuringPlay([](FBSProfileStore& Profile) { Profile.TouchLock(); });
	return true;
}

void UBSProfileSubsystem::DuringPlay(TFunctionRef<void(FBSProfileStore&)> Work)
{
	Disk->bPatient = false;
	Work(*Store);
	Disk->bPatient = true;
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

// --- Partie suspendue -----------------------------------------------------------------------------------------------------

bool UBSProfileSubsystem::SuspendRun(const FBSRunSave& Save)
{
	FBSRunSave Kept = Save;
	Kept.Mode = BSProfileSubsystemDetail::SoloPrefix + Kept.Mode;
	return Store->SaveSuspend(BSRunSave::Encode(Kept));
}

bool UBSProfileSubsystem::PrepareResume()
{
	if (Prepared.IsValid())
	{
		return true;
	}
	const FBSSaveValue Data = Store->ReadSuspend();
	if (!Data.IsObject())
	{
		return false; // le profil l'a dit au joueur
	}
	TUniquePtr<FBSRunSave> Read = MakeUnique<FBSRunSave>();
	if (!BSRunSave::Decode(Data, *Read))
	{
		Say(BS_TR("La partie suspendue est illisible : elle compte comme un abandon."));
		Store->AbandonSuspend();
		return false;
	}
	if (Read->Mode.rfind(BSProfileSubsystemDetail::SoloPrefix, 0) == 0)
	{
		Read->Mode.erase(0, std::string(BSProfileSubsystemDetail::SoloPrefix).size());
	}
	Prepared = MoveTemp(Read);
	return true;
}

bool UBSProfileSubsystem::StartPrepared()
{
	Prepared.Reset();
	return Store->StartSuspend();
}

void UBSProfileSubsystem::ReturnPrepared()
{
	const bool bKept = Prepared.IsValid() || Store->HasSuspend();
	Prepared.Reset();
	Say(bKept ? BS_TR("La partie n'a pas pu reprendre. Elle est gardée : réessaie depuis l'accueil.")
		: BS_TR("La partie suspendue n'a pas pu être reprise."));
}

void UBSProfileSubsystem::AbandonSuspend()
{
	Prepared.Reset();
	Store->AbandonSuspend();
}
