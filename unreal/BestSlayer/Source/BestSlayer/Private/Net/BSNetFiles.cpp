#include "Net/BSNetFiles.h"

#include "BestSlayer.h"
#include "Data/BSDataTuning.h"
#include "Data/BSGameDataSubsystem.h"
#include "Containers/StringConv.h"
#include "Data/BSGamePaths.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace BSNetFilesImpl
{
	FString TicketPath()
	{
		return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Net"), TEXT("retour.txt"));
	}

	FString NamePath()
	{
		return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Net"), TEXT("nom.txt"));
	}

	void HashText(FSHA1& Hash, const FString& Text)
	{
		const FTCHARToUTF8 Utf8(*Text);
		Hash.Update(reinterpret_cast<const uint8*>(Utf8.Get()), static_cast<uint64>(Utf8.Length()));
	}
}

bool BSNetFiles::Load(FBSNetConfig& OutConfig, FBSNetCatalog& OutCatalog, TArray<FString>& OutErrors)
{
	FBSFlatJson Net;
	FBSFlatJson MapsJson;
	FBSFlatJson Waves;
	FBSFlatJson Hud;
	FBSFlatJson Coop;
	const bool bRead = BSFlatJsonLoader::LoadDataFile(TEXT("net.json"), Net, OutErrors)
		&& BSFlatJsonLoader::LoadDataFile(TEXT("arena_maps.json"), MapsJson, OutErrors)
		&& BSFlatJsonLoader::LoadDataFile(TEXT("arena_waves.json"), Waves, OutErrors)
		&& BSFlatJsonLoader::LoadDataFile(TEXT("hud.json"), Hud, OutErrors);
	// Fichier absent (jeu empaqueté sans Data/) : les valeurs par défaut suffisent, la partie en ligne reste possible
	TArray<FString> CoopErrors;
	if (!BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/coop.json")), Coop, CoopErrors))
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Data/coop.json illisible : réglages de coop par défaut"));
	}
	FBSFlatJson Mutators;
	TArray<FString> TrialErrors; // illisible : le salon se passe du Banc d'épreuve
	if (BSFlatJsonLoader::LoadDataFile(TEXT("mutators.json"), Mutators, TrialErrors)) { OutCatalog.LoadTrials(Mutators); }
	return bRead && OutConfig.Load(Net, OutErrors) && OutConfig.LoadCoop(Coop, OutErrors) && OutCatalog.Load(MapsJson, Waves, Hud, OutErrors);
}

bool BSNetFiles::LoadBuild(FBSNetBuild& Out, TArray<FString>& OutErrors)
{
	const FString Dir = UBSGameDataSubsystem::ResolveDataDirectory();
	const FString ManifestPath = FPaths::Combine(Dir, TEXT("data_manifest.json"));
	FString Text;
	TSharedPtr<FJsonObject> Manifest;
	if (!FFileHelper::LoadFileToString(Text, *ManifestPath)
		|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Manifest) || !Manifest.IsValid())
	{
		OutErrors.Add(FString::Printf(TEXT("%s : manifeste illisible"), *ManifestPath));
		return false;
	}
	double Version = 0.0;
	const TSharedPtr<FJsonObject>* Files = nullptr;
	if (!Manifest->TryGetNumberField(TEXT("data_version"), Version) || !Manifest->TryGetObjectField(TEXT("files"), Files) || !Files)
	{
		OutErrors.Add(FString::Printf(TEXT("%s : data_version ou files absent"), *ManifestPath));
		return false;
	}
	TArray<FString> Domains;
	for (const TPair<FString, TSharedPtr<FJsonValue>>& Entry : (*Files)->Values)
	{
		Domains.Add(Entry.Key);
	}
	// Ordre des octets, sans dépendre de la langue ni de la casse : deux postes doivent tomber sur la même empreinte
	Domains.Sort([](const FString& A, const FString& B) { return A.Compare(B, ESearchCase::CaseSensitive) < 0; });
	FSHA1 Hash;
	for (const FString& Domain : Domains)
	{
		const FString File = FPaths::Combine(Dir, (*Files)->GetStringField(Domain));
		if (!FFileHelper::LoadFileToString(Text, *File))
		{
			OutErrors.Add(FString::Printf(TEXT("%s : fichier du manifeste illisible"), *File));
			return false;
		}
		BSNetFilesImpl::HashText(Hash, Domain);
		BSNetFilesImpl::HashText(Hash, Text.Replace(TEXT("\r\n"), TEXT("\n")));
		// Deux postes aux réglages différents ne doivent pas jouer ensemble : ils comptent dans l'empreinte
		const FString Tuning = BSDataTuning::FileFor(File);
		if (!Tuning.IsEmpty() && FPaths::FileExists(Tuning))
		{
			if (!FFileHelper::LoadFileToString(Text, *Tuning))
			{
				OutErrors.Add(FString::Printf(TEXT("%s : réglages illisibles"), *Tuning));
				return false;
			}
			BSNetFilesImpl::HashText(Hash, Text.Replace(TEXT("\r\n"), TEXT("\n")));
		}
	}
	Hash.Final();
	uint8 Digest[20];
	Hash.GetHash(Digest);
	Out = FBSNetBuild();
	Out.DataVersion = static_cast<int32>(Version);
	Out.ContentHash.Reset();
	for (const uint8 Byte : Digest)
	{
		Out.ContentHash += FString::Printf(TEXT("%02x"), static_cast<int32>(Byte));
	}
	Out.GenVersion = ArenaGenVersion;
	Out.VersionId = TEXT("unreal");
	if (GConfig)
	{
		GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Out.VersionId, GGameIni);
	}
	return true;
}

bool BSNetFiles::ReadTicket(FBSNetTicket& Out)
{
	const FString Path = BSNetFilesImpl::TicketPath();
	FString Text;
	if (!IFileManager::Get().FileExists(*Path) || !FFileHelper::LoadFileToString(Text, *Path))
	{
		return false;
	}
	return Out.FromText(Text);
}

void BSNetFiles::WriteTicket(const FBSNetTicket* Ticket)
{
	const FString Path = BSNetFilesImpl::TicketPath();
	IFileManager& Files = IFileManager::Get();
	if (!Ticket)
	{
		if (Files.FileExists(*Path)) { Files.Delete(*Path); }
		return;
	}
	Files.MakeDirectory(*FPaths::GetPath(Path), true);
	// Jamais à moitié écrit : un jeu tué pendant l'écriture garde le billet d'avant
	const FString Next = Path + TEXT(".tmp");
	if (!FFileHelper::SaveStringToFile(Ticket->ToText(), *Next, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)
		|| !Files.Move(*Path, *Next, true))
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Réseau : billet de retour non écrit (%s)"), *Path);
	}
}

FString BSNetFiles::ReadName()
{
	FString Text;
	const FString Path = BSNetFilesImpl::NamePath();
	return IFileManager::Get().FileExists(*Path) && FFileHelper::LoadFileToString(Text, *Path) ? BSNetName::Clean(Text) : FString();
}

void BSNetFiles::WriteName(const FString& Name)
{
	const FString Path = BSNetFilesImpl::NamePath();
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
	if (!FFileHelper::SaveStringToFile(Name, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Réseau : nom du joueur non écrit (%s)"), *Path);
	}
}
