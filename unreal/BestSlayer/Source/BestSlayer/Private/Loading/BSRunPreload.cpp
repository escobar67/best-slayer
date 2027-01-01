#include "Loading/BSRunPreload.h"

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "BestSlayer.h"
#include "CoreGlobals.h"
#include "Data/BSGamePaths.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Misc/CoreDelegates.h"
#include "Misc/PackageName.h"
#include "Presentation/BSPresentationData.h"
#include "UI/Menus/BSMenuTransit.h"
#include "UObject/Package.h"
#include "Waves/BSMatchFeed.h"

namespace BSRunPreloadDetail
{
	/** Pas de temps retenu au plus : l'ouverture d'une carte n'épuise pas l'attente à elle seule. */
	constexpr float MaxStepS = 0.1f;
	/** Au-delà, un chargement en vague n'est plus nommé un par un au journal. */
	constexpr int32 LoggedStalls = 40;
}

void UBSRunPreload::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	SyncHandle = FCoreDelegates::OnSyncLoadPackage.AddUObject(this, &UBSRunPreload::HandleSyncLoad);
}

void UBSRunPreload::Deinitialize()
{
	FCoreDelegates::OnSyncLoadPackage.Remove(SyncHandle);
	FTSTicker::GetCoreTicker().RemoveTicker(StepHandle);
	StepHandle.Reset();
	Queue.Reset();
	Held.Reset();
	Before.Reset();
	Super::Deinitialize();
}

UBSRunPreload* UBSRunPreload::Of(const UObject* Context)
{
	const UWorld* World = GEngine != nullptr ? GEngine->GetWorldFromContextObject(Context, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* Game = World != nullptr ? World->GetGameInstance() : nullptr;
	return Game != nullptr ? Game->GetSubsystem<UBSRunPreload>() : nullptr;
}

void UBSRunPreload::Prepare(const UObject* Context, const FBSPreloadRun& Run, bool bWait)
{
	if (UBSRunPreload* Self = Of(Context)) { Self->Begin(Run, bWait); }
}

bool UBSRunPreload::IsHolding(const UObject* Context)
{
	const UBSRunPreload* Self = Of(Context);
	return Self != nullptr && Self->bWaiting && Self->Gate.Holds(Self->Rules.MaxWaitS);
}

void UBSRunPreload::StopWaiting(const UObject* Context)
{
	if (UBSRunPreload* Self = Of(Context)) { Self->bWaiting = false; }
}

float UBSRunPreload::Share(const UObject* Context)
{
	const UBSRunPreload* Self = Of(Context);
	return Self != nullptr && Self->bWaiting ? Self->Gate.Share() : -1.f;
}

bool UBSRunPreload::ReadRules()
{
	if (bRulesRead) { return bRulesOk; }
	bRulesRead = true;
	TArray<FString> Errors;
	FBSFlatJson Json;
	FBSFlatJson Maps;
	BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/prechargement.json")), Json, Errors);
	BSFlatJsonLoader::LoadDataFile(TEXT("arena_maps.json"), Maps, Errors);
	TArray<FString> ArenaIds;
	for (const FBSFlatJson::FEntry& Entry : Maps.Entries)
	{
		TArray<FString> Parts;
		Entry.Key.ParseIntoArray(Parts, TEXT("."));
		if (Parts.Num() > 2 && Parts[0] == TEXT("maps")) { ArenaIds.AddUnique(Parts[1]); }
	}
	bRulesOk = Rules.Load(Json, ArenaIds, Errors);
	const FBSPresentationData& Show = FBSPresentationData::Get();
	for (const TPair<FName, FBSModelEntry>& Pair : Show.Models)
	{
		if (!Pair.Value.Path.StartsWith(TEXT("characters/")) || Pair.Value.Parts.Num() > 0) { continue; }
		FBSPreloadHero Hero;
		Hero.Id = Pair.Key.ToString();
		Hero.Folders.Add(TEXT("Models/") + Pair.Value.Path + TEXT("/"));
		if (!Pair.Value.PackPath.IsEmpty()) { Hero.Folders.Add(Pair.Value.PackPath + TEXT("/")); } // gestes du pack : sinon chaque premier coup les lit sur le disque
		for (const TPair<FString, FName>& Prop : Pair.Value.Props)
		{
			if (const FBSModelEntry* Model = Show.FindModel(Prop.Value)) { Hero.Folders.Add(TEXT("Models/") + Model->Path + TEXT("/")); }
		}
		Heroes.Add(Hero);
	}
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Error, TEXT("Préchargement : %s"), *Error); }
	return bRulesOk;
}

TArray<FString> UBSRunPreload::Everything()
{
	TArray<FString> Out;
	IAssetRegistry* Registry = IAssetRegistry::Get();
	if (Registry == nullptr) { return Out; }
	const FString Root = FString(FBSPreloadRules::Root()).LeftChop(1);
	if (!BSGamePaths::IsBundled())
	{
		// Éditeur : le registre se remplit en fond, notre dossier est lu tout de suite. Empaqueté : il est complet d'origine
		Registry->ScanPathsSynchronous({Root});
	}
	TArray<FAssetData> Found;
	Registry->GetAssetsByPath(FName(*Root), Found, true);
	TSet<FName> Seen;
	for (const FAssetData& Asset : Found)
	{
		bool bKnown = false;
		Seen.Add(Asset.PackageName, &bKnown);
		if (!bKnown) { Out.Add(Asset.PackageName.ToString()); }
	}
	return Out;
}

UObject* UBSRunPreload::MainAsset(const FString& PackageName)
{
	UPackage* Package = FindPackage(nullptr, *PackageName);
	return Package != nullptr && Package->IsFullyLoaded() ? FindObject<UObject>(Package, *FPackageName::GetShortName(PackageName)) : nullptr;
}

void UBSRunPreload::Begin(const FBSPreloadRun& Run, bool bWait)
{
	if (!ReadRules()) { return; }
	const TArray<FString> Wanted = Rules.Choose(Everything(), Run, Heroes);
	// Les demandes encore en vol se terminent seules ; ce qu'elles rendent est repris si la nouvelle partie en veut
	for (UObject* Old : Held) { Before.AddUnique(Old); }
	Held.Reset();
	Queue = Wanted;
	Next = 0;
	Flying.Reset();
	Stalls.Reset();
	Gate = FBSPreloadGate();
	Gate.Total = Queue.Num();
	bWaiting = bWait;
	StartedAt = FPlatformTime::Seconds();
	LastStep = StartedAt;
	if (!StepHandle.IsValid())
	{
		StepHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UBSRunPreload::Step), 0.f);
	}
	Pump();
}

void UBSRunPreload::Pump()
{
	const int32 Room = bWaiting ? Rules.InFlight : Rules.InFlightHome;
	while (Next < Queue.Num() && Flying.Num() < Room)
	{
		const FString Name = Queue[Next++];
		if (UObject* Ready = MainAsset(Name))
		{
			Held.Add(Ready);
			++Gate.Done;
			continue;
		}
		Flying.Add(FName(*Name));
		LoadPackageAsync(Name, FLoadPackageAsyncDelegate::CreateUObject(this, &UBSRunPreload::HandlePackage), bWaiting ? 100 : 0);
	}
}

void UBSRunPreload::HandlePackage(const FName& PackageName, UPackage* Loaded, EAsyncLoadingResult::Type Result)
{
	if (Flying.Remove(PackageName) == 0)
	{
		return; // demandé pour une partie abandonnée
	}
	++Gate.Done;
	if (UObject* Asset = Loaded != nullptr ? FindObject<UObject>(Loaded, *FPackageName::GetShortName(PackageName.ToString())) : nullptr)
	{
		Held.Add(Asset);
	}
	else if (Result != EAsyncLoadingResult::Succeeded)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Préchargement : %s ne se charge pas"), *PackageName.ToString());
	}
}

bool UBSRunPreload::Step(float DeltaTime)
{
	const double Now = FPlatformTime::Seconds();
	Gate.Waited += FMath::Min(static_cast<float>(Now - LastStep), BSRunPreloadDetail::MaxStepS);
	LastStep = Now;
	Pump();
	if (!Gate.IsComplete()) { return true; }
	Before.Reset();
	bWaiting = false;
	StepHandle.Reset();
	UE_LOG(LogBestSlayer, Log, TEXT("Préchargement : %d assets prêts en %.1f s"), Held.Num(), Now - StartedAt);
	return false;
}

bool UBSRunPreload::InWave() const
{
	const UGameInstance* Game = GetGameInstance();
	const UWorld* World = Game != nullptr ? Game->GetWorld() : nullptr;
	const UBSMatchFeed* Feed = World != nullptr ? World->GetSubsystem<UBSMatchFeed>() : nullptr;
	return Feed != nullptr && Feed->IsLive() && (Feed->GetPhase() == EBSMatchPhase::Wave || Feed->GetPhase() == EBSMatchPhase::Boss) && !UBSMenuTransit::IsHiding(World);
}

void UBSRunPreload::NoteStall(const UObject* Context, const FString& What)
{
	UBSRunPreload* Self = Of(Context);
	if (Self == nullptr || !Self->InWave()) { return; }
	Self->Stalls.Add(What);
	if (Self->Stalls.Num() <= BSRunPreloadDetail::LoggedStalls)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Chargement bloquant en pleine vague : %s (prechargement.json ne le couvre pas)"), *What);
	}
}

void UBSRunPreload::HandleSyncLoad(const FString& PackageName)
{
	// Le moteur prévient aussi pour un paquet déjà en mémoire, et pour les siens
	if (!IsInGameThread() || !PackageName.StartsWith(FBSPreloadRules::Root()) || MainAsset(PackageName) != nullptr) { return; }
	NoteStall(GetGameInstance(), PackageName);
}
