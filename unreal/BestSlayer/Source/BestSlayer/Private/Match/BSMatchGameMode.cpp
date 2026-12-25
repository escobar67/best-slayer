#include "Match/BSMatchGameMode.h"

#include "BestSlayer.h"
#include "Components/CapsuleComponent.h"
#include "Core/BSProfileSubsystem.h"
#include "Core/BSRunSave.h"
#include "Engine/World.h"
#include "Game/BSAutoPilot.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Hero/Control/BSHeroControlSeat.h"
#include "Kismet/GameplayStatics.h"
#include "Loading/BSRunPreload.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchFx.h"
#include "Match/BSMatchHeroes.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchHud.h"
#include "Match/BSMatchPilot.h"
#include "Match/BSMatchPlay.h"
#include "Match/BSMatchPlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Presentation/BSCombatFx.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "Vfx/BSVfxWorld.h"
#include "Waves/BSMatchFeed.h"

ABSMatchGameMode::ABSMatchGameMode()
{
	DefaultPawnClass = ABSMatchSevere::StaticClass();
	PlayerControllerClass = ABSMatchPlayerController::StaticClass();
	HUDClass = ABSMatchHud::StaticClass();
}

FString ABSMatchGameMode::ReadChoice(const FString& Options, const TCHAR* Key)
{
	FString Value = UGameplayStatics::ParseOption(Options, Key);
	if (Value.IsEmpty())
	{
		FParse::Value(FCommandLine::Get(), *(FString(Key) + TEXT("=")), Value);
	}
	return Value;
}

void ABSMatchGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	const FString Hero = ReadChoice(Options, TEXT("BSHero"));
	if (!Hero.IsEmpty())
	{
		const FString Id = BSMatchPlay::HeroIdOf(Hero);
		if (Id.IsEmpty()) { UE_LOG(LogBestSlayer, Warning, TEXT("Héros « %s » inconnu : Sévère"), *Hero); }
		else { HeroId = Id; }
		bMenu = UGameplayStatics::HasOption(Options, TEXT("BSMenu"));
	}
	// Une relance porte toujours le héros : le boss vide veut alors dire « celui du mode », pas la ligne de commande
	const FString Boss = UGameplayStatics::HasOption(Options, TEXT("BSHero")) ? UGameplayStatics::ParseOption(Options, TEXT("BSBoss")) : ReadChoice(Options, TEXT("BSBoss"));
	if (!Boss.IsEmpty())
	{
		BossId = BSMatchPlay::BossIdOf(Boss);
		if (BossId.IsEmpty()) { UE_LOG(LogBestSlayer, Warning, TEXT("Boss « %s » inconnu : celui du mode"), *Boss); }
	}
	MatchMode = ReadChoice(Options, TEXT("BSMode"));
	MatchSeed = FCString::Atoi(*ReadChoice(Options, TEXT("BSSeed")));
	bSeedAsked = MatchSeed != 0;
	WantedArena = ReadChoice(Options, TEXT("BSMap"));
	Difficulty = ReadChoice(Options, TEXT("BSDifficulty"));
	Mutators = ReadChoice(Options, TEXT("BSMutators"));
	Epreuves = ReadChoice(Options, TEXT("BSEpreuves"));
	bTeamPlay = UGameplayStatics::HasOption(Options, TEXT("BSTeam"));
	bHeroInAddress = UGameplayStatics::HasOption(Options, TEXT("BSHero"));
	bResume = UGameplayStatics::HasOption(Options, TEXT("BSResume"));
	bMenu = bMenu && !ABSAutoPilot::Requested(); // le pilote de contrôle n'a personne pour choisir
	if (!bSeedAsked)
	{
		MatchSeed = static_cast<int32>(GetTypeHash(FDateTime::Now().GetTicks()) & 0x7fffffff) | 1;
	}
}

UClass* ABSMatchGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	UClass* Hero = BSMatchHeroes::ClassFor(HeroId);
	return Hero ? Hero : Super::GetDefaultPawnClassForController_Implementation(InController);
}

bool ABSMatchGameMode::MenusInCharge(const UObject* Context)
{
	const UBSMatchFeed* Feed = UBSMatchFeed::Of(Context);
	return Feed && Feed->bMenusInCharge;
}

void ABSMatchGameMode::SeatHero()
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	ACharacter* Hero = Player ? Cast<ACharacter>(Player->GetPawn()) : nullptr;
	if (!Hero || !Stage.IsValid())
	{
		return;
	}
	// Le héros naît avant l'arène, au départ de la carte ouverte : il rejoint celui de l'arène en place
	const FRotator Look(0.f, Stage.HeroStart.Rotator().Yaw, 0.f);
	const float Half = Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	Hero->SetActorLocationAndRotation(Stage.HeroStart.GetLocation() + FVector(0.f, 0.f, Half + 2.f), Look, false, nullptr, ETeleportType::TeleportPhysics);
	const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Hero);
	Player->SetControlRotation(FRotator(Rig ? Rig->GetStartPitchDeg() : 0.f, Look.Yaw, 0.f));
	// Regard, plans de caméra, arrivée, mort et relève ; l'arrivée part au lever du voile (ABSMatchDirector::Tick)
	BSHeroControl::Seat(*Hero);
}

void ABSMatchGameMode::StartPlay()
{
	Super::StartPlay();
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (const UBSProfileSubsystem* Profile = bResume ? UBSProfileSubsystem::Get() : nullptr)
	{
		// L'arène se construit avant que le directeur ne relise la sauvegarde : même graine, donc même relief qu'à la suspension
		if (const FBSRunSave* Kept = Profile->GetPrepared()) { MatchSeed = static_cast<int32>(static_cast<uint32>(Kept->Seed)); }
	}
	// Accueil du jeu ouvert : la partie attend ; il recharge la carte avec les choix
	const bool bHoldRun = MenusInCharge(this) ? !bHeroInAddress && !ABSAutoPilot::Requested() : bMenu;
	FBSPreloadRun Load;
	if (!bHoldRun && !bTeamPlay) { Load.Heroes.Add(HeroId); }
	Load.Arena = WantedArena;
	UBSRunPreload::Prepare(this, Load, !bHoldRun);
	Stage = BSArenaStage::FindOrSpawn(*World, WantedArena, MatchSeed);
	SeatHero();
	BSArenaStage::SpawnCharacterFill(*World, Stage);
	// Au centre de l'arène, au sol : portes, bornes et points d'apparition sont relatifs au directeur
	const FVector Center = Stage.Center;
	ABSMatchDirector* Spawned = World->SpawnActorDeferred<ABSMatchDirector>(ABSMatchDirector::StaticClass(), FTransform(Center), this,
		nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Spawned)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Directeur de partie non créé"));
		return;
	}
	Spawned->Mode = MatchMode;
	Spawned->FinalBoss = BossId;
	if (Stage.IsValid()) { Spawned->Map = Stage.MapId; }
	Spawned->Difficulty = Difficulty;
	Spawned->Seed = MatchSeed;
	Spawned->bSeedAsked = bSeedAsked;
	Spawned->Mutators = Mutators;
	Spawned->Epreuves = Epreuves;
	Spawned->bTeamPlay = bTeamPlay;
	Spawned->bResume = bResume;
	Spawned->bHold = bHoldRun;
	Spawned->BossDoor = BSArenaStage::FindOrSpawnBossDoor(*World, Stage);
	Spawned->FinishSpawning(FTransform(Center));
	Director = Spawned;
	// Morts d'ennemis et coups du Fantassin, puis coups des trois autres héros
	World->SpawnActor<ABSCombatFx>(ABSCombatFx::StaticClass(), FTransform::Identity);
	World->SpawnActor<ABSMatchFx>(ABSMatchFx::StaticClass(), FTransform::Identity);
	// Effets des kits et des boss : même réglage que la partie courte (bs.Vfx.World)
	const IConsoleVariable* Vfx = IConsoleManager::Get().FindConsoleVariable(TEXT("bs.Vfx.World"));
	if (!Vfx || Vfx->GetInt() != 0)
	{
		World->SpawnActor<ABSVfxWorld>(ABSVfxWorld::StaticClass(), FTransform::Identity);
	}
	if (ABSAutoPilot::Requested())
	{
		World->SpawnActor<ABSMatchPilot>(ABSMatchPilot::StaticClass(), FTransform::Identity);
	}
}

void ABSMatchGameMode::BSMatchRestart() { Reload(false); }
void ABSMatchGameMode::BackToMenu() { Reload(true); }

void ABSMatchGameMode::Reload(bool bToMenu)
{
	FBSMatchLaunch Next;
	Next.Hero = HeroId;
	Next.Boss = BossId;
	Next.Mode = MatchMode;
	Next.Map = BSArenaStage::CanBuild(WantedArena) ? WantedArena : GetArenaId();
	Next.Difficulty = Difficulty;
	Next.Seed = bSeedAsked && !bToMenu ? MatchSeed : 0;
	Next.bMenu = bToMenu;
	// Une arène dont la carte n'est pas encore construite se pose dans celle qui est ouverte
	const FString Wanted = BSArenaStage::LevelOf(Next.Map);
	const FString Level = !Wanted.IsEmpty() && FPackageName::DoesPackageExist(Wanted) ? Wanted : UGameplayStatics::GetCurrentLevelName(this, true);
	const FString Options = BSMatchPlay::LaunchOptions(Next);
	if (UBSMenuSubsystem* Menus = GetWorld()->GetSubsystem<UBSMenuSubsystem>())
	{
		FBSMenuLaunch Shown;
		Shown.Hero = HeroId;
		Shown.Map = Next.Map;
		Shown.Difficulty = Difficulty;
		Menus->LeaveMatch(Shown, bToMenu, Level, Options);
		return;
	}
	UGameplayStatics::OpenLevel(this, FName(*Level), true, Options);
}

void ABSMatchGameMode::Choose(const FString& Hero, const FString& Boss, const FString& Arena)
{
	if (!Arena.IsEmpty()) { WantedArena = Arena; }
	HeroId = Hero;
	BossId = Boss;
}
