#include "PvP/BSPvpGameMode.h"

#include "BestSlayer.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/BSAutoPilot.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Hero/Control/BSHeroViewComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Loading/BSRunPreload.h"
#include "Match/BSMatchFx.h"
#include "Match/BSMatchHeroRig.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"
#include "Presentation/BSCombatFx.h"
#include "PvP/BSPvpArenaActor.h"
#include "PvP/BSPvpDirector.h"
#include "PvP/BSPvpHeroes.h"
#include "PvP/BSPvpHudActor.h"
#include "PvP/BSPvpLobbyStage.h"
#include "PvP/BSPvpPlayerController.h"
#include "UI/Menus/BSMenuCatalog.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UI/Menus/BSMenuTransit.h"
#include "UI/Menus/BSMenuTravel.h"
#include "Vfx/BSVfxWorld.h"
#include "Waves/BSMatchFeed.h"
#include "Core/BSLangue.h"

namespace BSPvpGameModeImpl
{
	const TCHAR* const MenusSwitch = TEXT("bs.Menu.Auto");
	/** Salon tel que le joueur l'a laissé en repartant vers l'accueil (MatchSettings.pvp_choices). */
	TArray<FString>& LastChoices()
	{
		static TArray<FString> Kept;
		return Kept;
	}
	/** Fondu depuis le noir entre la plongée du salon et la partie (s). */
	constexpr float CutFadeS = 0.45f;
	/** Partie de contrôle : l'écran de fin reste le temps d'une capture (s). */
	constexpr float AutoQuitS = 8.f;

	/** Option de l'adresse, sinon de la ligne de commande. */
	FString Choice(const FString& Options, const TCHAR* Key)
	{
		FString Value = UGameplayStatics::ParseOption(Options, Key);
		if (Value.IsEmpty()) { FParse::Value(FCommandLine::Get(), *(FString(Key) + TEXT("=")), Value, false); }
		return Value;
	}
}

ABSPvpGameMode::ABSPvpGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = ABSPvpFantassin::StaticClass();
	PlayerControllerClass = ABSPvpPlayerController::StaticClass();
	HUDClass = ABSPvpHud::StaticClass();
}

void ABSPvpGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	using namespace BSPvpGameModeImpl;
	Super::InitGame(MapName, Options, ErrorMessage);
	// Accueil, pause et fin de partie du jeu solo : éteints ici, rendus en partant
	if (IConsoleVariable* Menus = IConsoleManager::Get().FindConsoleVariable(MenusSwitch))
	{
		MenusBefore = Menus->GetInt();
		Menus->Set(0, ECVF_SetByConsole);
	}
	bAuto = ABSAutoPilot::Requested();
	const TArray<FString> Heroes = BSMenuCatalog::HeroIds();
	const FString Lobby = Choice(Options, TEXT("BSPvpLobby"));
	// Retour au salon : l'adresse décide, même si le jeu a été lancé avec des héros en ligne de commande
	const bool bBack = UGameplayStatics::HasOption(Options, TEXT("BSPvpLobby"));
	const FString Seats = bBack ? UGameplayStatics::ParseOption(Options, TEXT("BSPvpSeats")) : Choice(Options, TEXT("BSPvpSeats"));
	Choices = BSPvpLobbyModel::Read(Lobby, Heroes);
	if (Choices.Num() == 0) { Choices = LastChoices(); }
	Playing = BSPvpLobbyModel::Read(Seats, Heroes);
	if (!Seats.IsEmpty() && Playing.Num() == 0) { UE_LOG(LogBestSlayer, Warning, TEXT("PvP : BSPvpSeats « %s » illisible, le salon s'ouvre"), *Seats); }
	const FString Hero = UBSMenuSubsystem::GetLaunch().Hero;
	if (Heroes.Contains(Hero)) { LocalHero = Hero; }
	if (bAuto && Playing.Num() == 0) { Playing = {LocalHero, BSPvpLobbyModel::Random(), BSPvpLobbyModel::Random(), BSPvpLobbyModel::Random()}; }
	bDirect = Playing.Num() == 4;
	Humans = UGameplayStatics::ParseOption(Options, TEXT("BSPvpHumans"));
	HumanSlot = FCString::Atoi(*UGameplayStatics::ParseOption(Options, TEXT("BSPvpSlot")));
	MatchSeed = FCString::Atoi(*Choice(Options, TEXT("BSSeed")));
	if (MatchSeed == 0) { MatchSeed = static_cast<int64>(GetTypeHash(FDateTime::Now().GetTicks()) & 0x7fffffff) | 1; }
	ClockOffset = FMath::Max(FCString::Atof(*Choice(Options, TEXT("BSPvpClock"))), 0.f);
}

UClass* ABSPvpGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	UClass* Hero = BSPvpHeroes::ClassFor(LocalHero);
	return Hero ? Hero : Super::GetDefaultPawnClassForController_Implementation(InController);
}

bool ABSPvpGameMode::PlayerCanRestart_Implementation(APlayerController* Player)
{
	// Le héros naît au lancement de la partie, pas à l'ouverture de la carte
	return bSeated && Super::PlayerCanRestart_Implementation(Player);
}

ABSPvpHud* ABSPvpGameMode::Screens() const
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	return Player ? Player->GetHUD<ABSPvpHud>() : nullptr;
}

bool ABSPvpGameMode::PlaceArena()
{
	UWorld* World = GetWorld();
	TArray<AActor*> Old;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		FBSArenaStage Found;
		if (BSArenaStage::Describe(*It, Found)) { Old.Add(*It); }
	}
	for (AActor* Arena : Old) { Arena->Destroy(); }
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABSPvpArena* Court = World->SpawnActor<ABSPvpArena>(ABSPvpArena::StaticClass(), FTransform::Identity, Params);
	if (!Court || !Court->HasPlan() || !BSArenaStage::Describe(Court, Stage))
	{
		UE_LOG(LogBestSlayer, Error, TEXT("PvP : arène du Débordement impossible à poser (arena_debordement.json)"));
		return false;
	}
	BSArenaStage::SpawnCharacterFill(*World, Stage);
	return true;
}

void ABSPvpGameMode::StartPlay()
{
	Super::StartPlay();
	UWorld* World = GetWorld();
	FBSPreloadRun Load;
	Load.Arena = TEXT("debordement");
	UBSRunPreload::Prepare(this, Load, bDirect); // au salon, tout arrive derrière les choix
	if (!World || !PlaceArena())
	{
		bBroken = true;
		return;
	}
	const IConsoleVariable* Vfx = IConsoleManager::Get().FindConsoleVariable(TEXT("bs.Vfx.World"));
	if (!Vfx || Vfx->GetInt() != 0) { World->SpawnActor<ABSVfxWorld>(ABSVfxWorld::StaticClass(), FTransform::Identity); }
	World->SpawnActor<ABSCombatFx>(ABSCombatFx::StaticClass(), FTransform::Identity);
	World->SpawnActor<ABSMatchFx>(ABSMatchFx::StaticClass(), FTransform::Identity);
	if (!bDirect)
	{
		OpenLobby();
		return;
	}
	TArray<FBSPvpSeat> Seats = BSPvpLobbyModel::Resolve(Playing, MatchSeed, BSMenuCatalog::HeroIds());
	if (!Humans.IsEmpty() && !BSPvpLobbyModel::Hold(Seats, Humans, HumanSlot))
	{
		UE_LOG(LogBestSlayer, Error, TEXT("PvP : emplacements « %s » (ici %d) illisibles"), *Humans, HumanSlot);
		bBroken = true;
		return;
	}
	BeginMatch(Seats);
}

void ABSPvpGameMode::OpenLobby()
{
	ABSPvpHud* Hud = Screens();
	if (!Hud)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("PvP : pas d'écran pour ouvrir le salon"));
		bBroken = true;
		return;
	}
	LobbyStage = GetWorld()->SpawnActor<ABSPvpLobbyStage>(ABSPvpLobbyStage::StaticClass(), FTransform(Stage.Center));
	if (LobbyStage) { LobbyStage->Build(Cast<ABSPvpArena>(Stage.Actor.Get()), Hud->AllowsMotion()); }
	if (UBSMatchFeed* Feed = UBSMatchFeed::Of(this)) { Feed->MenuTheme = TEXT("pvp_lobby"); }
	Hud->OpenLobby(LocalHero, MatchSeed, Choices);
	if (LobbyStage && Hud->GetLobby()) { LobbyStage->Follow(*Hud->GetLobby()); }
}

void ABSPvpGameMode::BeginMatch(const TArray<FBSPvpSeat>& Seats)
{
	UWorld* World = GetWorld();
	ABSMatchPlayerController* Player = Cast<ABSMatchPlayerController>(World->GetFirstPlayerController());
	if (!Player)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("PvP : aucun joueur pour la partie"));
		bBroken = true;
		return;
	}
	Playing.Reset();
	int32 LocalSlot = 1;
	for (const FBSPvpSeat& Seat : Seats)
	{
		Playing.Add(Seat.HeroId);
		if (Seat.bLocal)
		{
			LocalHero = Seat.HeroId;
			LocalSlot = Seat.Slot;
		}
	}
	if (Choices.Num() == 0) { Choices = Playing; }
	bSeated = true;
	const ACharacter* Model = Cast<ACharacter>(GetDefaultPawnClassForController_Implementation(Player)->GetDefaultObject());
	const float Half = Model ? Model->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : 90.f;
	// Au centre d'abord : le directeur le pose aussitôt à la place de son équipe
	RestartPlayerAtTransform(Player, FTransform(Stage.HeroStart.GetLocation() + FVector(0.f, 0.f, Half + 2.f)));
	APawn* Hero = Player->GetPawn();
	if (!Hero)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("PvP : héros « %s » impossible à poser"), *LocalHero);
		bBroken = true;
		return;
	}
	if (DrivesHero()) { Player->SetPiloted(bAuto); }
	Player->SetViewTarget(Hero);
	ABSPvpDirector* Lead = World->SpawnActorDeferred<ABSPvpDirector>(LeadClass(), FTransform(Stage.Center), this, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Lead)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("PvP : directeur de partie non créé"));
		bBroken = true;
		return;
	}
	Lead->Seats = Seats;
	Lead->Seed = MatchSeed;
	Lead->Arena = Cast<ABSPvpArena>(Stage.Actor.Get());
	Lead->LocalSlot = LocalSlot;
	Lead->bAutoLocal = bAuto && DrivesHero();
	Lead->ClockOffsetS = ClockOffset;
	Lead->FinishSpawning(FTransform(Stage.Center));
	Director = Lead;
	const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Hero);
	Player->SetControlRotation(FRotator(Rig ? Rig->GetStartPitchDeg() : 0.f, Hero->GetActorRotation().Yaw, 0.f));
	if (UBSHeroViewComponent* Look = Hero->FindComponentByClass<UBSHeroViewComponent>()) { Look->NotePlacedLook(); }
	Player->ResumeKeys();
	if (ABSPvpHud* Hud = Screens()) { Hud->OpenMatch(*Lead); }
	UE_LOG(LogBestSlayer, Log, TEXT("PvP : %s, graine %lld"), *BSPvpLobbyModel::Join(Playing), MatchSeed);
}

TSubclassOf<ABSPvpDirector> ABSPvpGameMode::LeadClass() const { return ABSPvpDirector::StaticClass(); }

void ABSPvpGameMode::WatchLobby()
{
	ABSPvpHud* Hud = Screens();
	const FBSPvpLobby* Lobby = Hud ? Hud->GetLobby() : nullptr;
	if (!Lobby)
	{
		return;
	}
	if (LobbyStage) { LobbyStage->Follow(*Lobby); }
	Choices = Lobby->GetChoices();
	if (Lobby->IsClosed())
	{
		GoHome();
		return;
	}
	if (!Lobby->IsLaunched())
	{
		return;
	}
	const TArray<FBSPvpSeat> Seats = Lobby->Seats();
	Hud->CloseLobby();
	if (LobbyStage)
	{
		LobbyStage->Destroy();
		LobbyStage = nullptr;
	}
	BeginMatch(Seats);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->PlayerCameraManager) { Player->PlayerCameraManager->StartCameraFade(1.f, 0.f, BSPvpGameModeImpl::CutFadeS, FLinearColor::Black, false, false); }
}

void ABSPvpGameMode::WatchEnd()
{
	const ABSPvpHud* Hud = Screens();
	switch (Hud ? Hud->GetEndAnswer() : EBSPvpEndAnswer::None)
	{
	case EBSPvpEndAnswer::Replay: Again(true); break;
	case EBSPvpEndAnswer::Lobby: Again(false); break;
	case EBSPvpEndAnswer::Menu: GoHome(); break;
	default: break;
	}
}

void ABSPvpGameMode::Again(bool bKeepSeats)
{
	bLeaving = true;
	if (TakeLeave(false)) { return; }
	FString Url = BSMenuTravel::VersusOptions() + TEXT("?BSPvpLobby=") + BSPvpLobbyModel::Join(Choices);
	if (bKeepSeats) { Url += TEXT("?BSPvpSeats=") + BSPvpLobbyModel::Join(Playing); }
	const FString Level = UGameplayStatics::GetCurrentLevelName(this, true);
	if (UBSMenuSubsystem* Menus = GetWorld()->GetSubsystem<UBSMenuSubsystem>())
	{
		FBSMenuLaunch Shown;
		Shown.Hero = LocalHero;
		Shown.Map = Stage.MapId;
		Menus->LeaveMatch(Shown, false, Level, Url);
		return;
	}
	UGameplayStatics::OpenLevel(this, FName(*Level), true, Url);
}

void ABSPvpGameMode::GoHome()
{
	bLeaving = true;
	if (TakeLeave(true)) { return; }
	if (Choices.Num() == 4) { BSPvpGameModeImpl::LastChoices() = Choices; }
	const bool bFailed = bBroken || (Director && !Director->GetFailure().IsEmpty());
	if (UBSMenuSubsystem* Menus = GetWorld()->GetSubsystem<UBSMenuSubsystem>())
	{
		Menus->GoHome(TEXT("versus"), bFailed ? FString(BS_TR("Le Débordement n'a pas pu démarrer. Le reste du jeu n'est pas touché.")) : FString());
	}
}

void ABSPvpGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Sous le voile d'arrivée, un départ serait ignoré : un échec dès le chargement attend qu'il se lève
	if (bLeaving || UBSMenuTransit::IsLeaving(GetWorld()))
	{
		return;
	}
	if (bBroken && !bAuto)
	{
		GoHome(); // l'accueil le dit, la cause est au journal : jamais d'écran sans issue
		return;
	}
	if (!Director && !bBroken)
	{
		WatchLobby();
		return;
	}
	const FBSPvpMatch* Match = Director ? Director->GetMatch() : nullptr;
	if (!bAuto)
	{
		if (!Director->GetFailure().IsEmpty()) { GoHome(); } // écrit au journal par le directeur : ne pas laisser le joueur bloqué
		else { WatchEnd(); }
		return;
	}
	if (QuitWait < 0.f && ((Match && Match->IsFinished()) || bBroken || !Director->GetFailure().IsEmpty())) { QuitWait = BSPvpGameModeImpl::AutoQuitS; }
	if (QuitWait >= 0.f)
	{
		QuitWait -= DeltaSeconds;
		if (QuitWait < 0.f)
		{
			bLeaving = true;
			FPlatformMisc::RequestExit(false);
		}
	}
}

void ABSPvpGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	IConsoleVariable* Menus = MenusBefore >= 0 ? IConsoleManager::Get().FindConsoleVariable(BSPvpGameModeImpl::MenusSwitch) : nullptr;
	if (Menus) { Menus->Set(MenusBefore, ECVF_SetByConsole); }
	Super::EndPlay(EndPlayReason);
}
