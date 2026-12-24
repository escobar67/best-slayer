#include "Loading/BSOpeningProbe.h"

#include "BestSlayer.h"
#include "Core/BSSettingsSubsystem.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UI/Menus/BSMenuTransit.h"
#include "UnrealClient.h"
#include "Waves/BSMatchFeed.h"

bool UBSOpeningProbe::ShouldCreateSubsystem(UObject* Outer) const
{
	return FParse::Param(FCommandLine::Get(), TEXT("BSOuverture")) && Super::ShouldCreateSubsystem(Outer);
}

void UBSOpeningProbe::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LastAt = FPlatformTime::Seconds();
	Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UBSOpeningProbe::Step), 0.f);
}

void UBSOpeningProbe::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(Ticker);
	Super::Deinitialize();
}

bool UBSOpeningProbe::Step(float /*DeltaTime*/)
{
	const double At = FPlatformTime::Seconds();
	const float Real = static_cast<float>(At - LastAt); // un chargement compte en entier : le temps du jeu, lui, est borné
	LastAt = At;
	const UWorld* World = GetWorld();
	UBSMenuSubsystem* Menus = World != nullptr ? World->GetSubsystem<UBSMenuSubsystem>() : nullptr;
	const UBSMatchFeed* Feed = World != nullptr ? World->GetSubsystem<UBSMatchFeed>() : nullptr;
	const UBSSettingsSubsystem* Settings = UBSSettingsSubsystem::Get();
	const UGameViewportClient* Client = GEngine != nullptr ? GEngine->GameViewport.Get() : nullptr;
	FBSOpeningRules::FNow Now;
	Now.bHome = Menus != nullptr && Menus->IsHomeOnTop();
	Now.bVeil = UBSMenuTransit::IsHiding(World);
	Now.bMatch = Feed != nullptr && Feed->IsLive() && !UBSMenuTransit::IsLeaving(World);
	Now.bMenu = Menus != nullptr && Menus->IsMenuOpen();
	Now.bOver = Feed != nullptr && Feed->IsOver();
	Now.bFront = Client == nullptr || Client->Viewport == nullptr || Client->Viewport->IsForegroundWindow();
	Now.Wave = Feed != nullptr ? Feed->GetWave() : 0;
	Now.JudgedS = Settings != nullptr ? Settings->GetJudgedSeconds() : 0.f;
	Now.bBench = Settings != nullptr && Settings->GetMachine().Gpu >= 0.f;
	if (Settings != nullptr) { LowestShare = FMath::Min(LowestShare, Settings->GetFrameShare()); }
	Frames += Rules.GetStep() == EBSOpeningStep::Play && Now.bMatch && !Now.bMenu ? 1 : 0;
	const EBSOpeningAct Act = Rules.Update(Now, Real);
	if (Act == EBSOpeningAct::Launch)
	{
		UE_LOG(LogBestSlayer, Log, TEXT("Essai d'ouverture : accueil vu, partie lancée."));
		Menus->PressLaunch();
	}
	else if (Act == EBSOpeningAct::Finish)
	{
		WriteReport();
		FPlatformMisc::RequestExit(false);
		return false;
	}
	return true;
}

void UBSOpeningProbe::WriteReport() const
{
	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("verdict"), Rules.Verdict());
	Root->SetStringField(TEXT("raison"), Rules.Why());
	Root->SetNumberField(TEXT("accueil_s"), Rules.HomeS);
	Root->SetNumberField(TEXT("voile_s"), Rules.VeilS);
	Root->SetNumberField(TEXT("partie_s"), Rules.ArriveS);
	Root->SetNumberField(TEXT("vague"), Rules.Wave);
	Root->SetNumberField(TEXT("secondes_jugees"), Rules.JudgedS);
	Root->SetNumberField(TEXT("images_jouees"), Frames);
	Root->SetNumberField(TEXT("finesse_la_plus_basse"), LowestShare);
	if (const UBSSettingsSubsystem* Settings = UBSSettingsSubsystem::Get())
	{
		const FBSMachineReading Machine = Settings->GetMachine();
		const FBSMachineRules::FTier* Tier = Settings->GetMachineRules().TierOf(Machine);
		const FBSGameSettings& S = Settings->GetStore().Get();
		Root->SetNumberField(TEXT("banc_carte"), Machine.Gpu);
		Root->SetNumberField(TEXT("banc_processeur"), Machine.Cpu);
		Root->SetBoolField(TEXT("rayons_possibles"), Machine.bRays);
		Root->SetStringField(TEXT("palier"), Tier != nullptr ? Tier->Id : FString(TEXT("aucun")));
		Root->SetNumberField(TEXT("profil"), S.Profile);
		Root->SetNumberField(TEXT("qualite"), S.Quality);
		Root->SetBoolField(TEXT("rayons"), S.bHardwareRays);
		Root->SetNumberField(TEXT("lignes"), S.RenderLines);
		Root->SetNumberField(TEXT("ecran_hz"), Settings->GetScreenHz());
	}
	FString Text;
	FJsonSerializer::Serialize(Root, TJsonWriterFactory<>::Create(&Text));
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Livraison/ouverture.json"));
	FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogBestSlayer, Log, TEXT("Essai d'ouverture : %s, %s."), *Rules.Verdict(), *Rules.Why());
}
