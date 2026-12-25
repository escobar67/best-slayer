#include "Data/BSBundleGuard.h"
#include "Core/BSSettingsModel.h"
#include "Core/BSSaveJson.h"
#include "Core/BSLangueLoader.h"

#include "BestSlayer.h"
#include "Data/BSGamePaths.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

FString UBSBundleGuard::ReportPath()
{
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Livraison/embarque.json"));
}

bool UBSBundleGuard::ReadManifest(TArray<FBSBundleItem>& Out, FString& OutCommit)
{
	FString Text;
	TSharedPtr<FJsonObject> Root;
	if (!FFileHelper::LoadFileToString(Text, *(BSGamePaths::BundleDir() / BSGamePaths::Manifest))
		|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
	{
		return false;
	}
	Root->TryGetStringField(TEXT("commit"), OutCommit);
	const auto Read = [&](const TCHAR* Field, bool bPackages)
	{
		const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
		if (!Root->TryGetArrayField(Field, Rows) || Rows == nullptr) { return; }
		for (const TSharedPtr<FJsonValue>& Row : *Rows)
		{
			const TSharedPtr<FJsonObject> Entry = Row.IsValid() ? Row->AsObject() : nullptr;
			if (!Entry.IsValid()) { continue; }
			FBSBundleItem Item;
			Entry->TryGetStringField(TEXT("chemin"), Item.Path);
			Entry->TryGetBoolField(TEXT("vital"), Item.bVital);
			if (bPackages)
			{
				Item.bFound = FPackageName::DoesPackageExist(Item.Path);
			}
			else
			{
				double Bytes = 0.0;
				Entry->TryGetNumberField(TEXT("octets"), Bytes);
				Item.Bytes = static_cast<int64>(Bytes);
				Item.FoundBytes = IFileManager::Get().FileSize(*(BSGamePaths::BundleDir() / Item.Path));
				Item.bFound = Item.FoundBytes >= 0;
			}
			Out.Add(Item);
		}
	};
	Read(TEXT("fichiers"), false);
	Read(TEXT("paquets"), true);
	return true;
}

void UBSBundleGuard::WriteReport(const FBSBundleReport& Report, const FString& Commit, double Ms)
{
	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("commit"), Commit);
	Root->SetStringField(TEXT("verdict"), Report.Verdict == EBSBundleVerdict::Whole ? TEXT("entier") : Report.Verdict == EBSBundleVerdict::Poorer ? TEXT("incomplet") : TEXT("casse"));
	Root->SetNumberField(TEXT("controles"), Report.Checked);
	Root->SetNumberField(TEXT("vitaux_manquants"), Report.VitalMissing);
	Root->SetNumberField(TEXT("ms"), Ms);
	TArray<TSharedPtr<FJsonValue>> Rows;
	for (const FString& Line : Report.Missing) { Rows.Add(MakeShared<FJsonValueString>(Line)); }
	Root->SetArrayField(TEXT("manquants"), Rows);
	FString Text;
	FJsonSerializer::Serialize(Root, TJsonWriterFactory<>::Create(&Text));
	FFileHelper::SaveStringToFile(Text, *ReportPath(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

void UBSBundleGuard::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (!BSGamePaths::IsBundled()) { return; }
	const double From = FPlatformTime::Seconds();
	TArray<FBSBundleItem> Items;
	FString Commit;
	const bool bRead = ReadManifest(Items, Commit);
	const FBSBundleReport Report = FBSBundleReport::Judge(Items, bRead);
	WriteReport(Report, Commit, (FPlatformTime::Seconds() - From) * 1000.0);
	if (Report.Verdict == EBSBundleVerdict::Whole)
	{
		UE_LOG(LogBestSlayer, Log, TEXT("Livraison : %d fichiers et assets présents (version %s)."), Report.Checked, *Commit);
		return;
	}
	for (const FString& Line : Report.Missing) { UE_LOG(LogBestSlayer, Error, TEXT("Livraison : %s manque."), *Line); }
	// Les options ne sont pas encore lues : le message suit la langue du PC
	BSLangueLoader::Apply(BSSaveJson::FromUtf8(BSSettingsModel::LanguageOf(0, BSSaveJson::ToUtf8(FPlatformMisc::GetDefaultLocale()))));
	if (!FApp::IsUnattended())
	{
		FPlatformMisc::MessageBoxExt(EAppMsgType::Ok, *Report.PlayerText(ReportPath()), TEXT("Best Slayer"));
	}
	if (Report.Verdict == EBSBundleVerdict::Broken)
	{
		// Avant toute carte : rien n'est ouvert, rien n'est à enregistrer. Sortie immédiate, sinon le jeu s'ouvre muet derrière
		FPlatformMisc::RequestExitWithStatus(true, BrokenExitCode, TEXT("BSBundleGuard"));
	}
}
