#include "Game/BSGameMode.h"

#include "Arena/BSArenaStage.h"
#include "Game/BSAutoPilot.h"
#include "BestSlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/BSPlayActors.h"
#include "Game/BSPlayableHero.h"
#include "Game/BSPlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"
#include "Presentation/BSCombatFx.h"
#include "UI/BSCombatHud.h"
#include "Waves/BSWaveDirector.h"
#include "HAL/IConsoleManager.h"
#include "Vfx/BSVfxWorld.h"

namespace
{
	TAutoConsoleVariable<int32> CVarBSVfxWorld(TEXT("bs.Vfx.World"), 1,
		TEXT("1 : effets de Vfx/ (ondes, impacts des boss, orbes, héros). 0 : effets de coup seuls."), ECVF_Default);
}

ABSGameMode::ABSGameMode()
{
	DefaultPawnClass = ABSPlayableHero::StaticClass();
	PlayerControllerClass = ABSPlayerController::StaticClass();
	HUDClass = ABSCombatHud::StaticClass();
}

int32 ABSGameMode::PickSeed() const
{
	int32 Seed = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("BSSeed="), Seed) && Seed != 0)
	{
		return Seed;
	}
	return static_cast<int32>(GetTypeHash(FDateTime::Now().GetTicks()) & 0x7fffffff) | 1;
}

void ABSGameMode::StartPlay()
{
	Super::StartPlay();
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (TActorIterator<ABSWaveDirector> It(World); It; ++It)
	{
		// Une carte qui pose déjà son directeur (Blueprint, tests) garde le sien
		Director = *It;
		return;
	}
	const FBSArenaStage Stage = BSArenaStage::FindOrSpawn(*World);
	BSArenaStage::SpawnCharacterFill(*World, Stage);
	// Au centre de l'arène, au sol : portes, bornes et tolérance de sol des apparitions sont relatives au directeur
	const FVector Center = Stage.Center;
	ABSWaveDirector* Spawned = World->SpawnActorDeferred<ABSWaveDirector>(ABSWaveDirector::StaticClass(), FTransform(Center), this,
		nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Spawned)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Directeur de vagues non créé : pas de partie"));
		return;
	}
	Spawned->EnemyClasses = {
		{TEXT("faucheur"), ABSPlayFaucheur::StaticClass()},
		{TEXT("tireur"), ABSPlayTireur::StaticClass()},
		{TEXT("tank"), ABSPlayTank::StaticClass()},
		{TEXT("petard"), ABSPlayPetard::StaticClass()},
	};
	Spawned->BossClass = ABSPlayContremaitre::StaticClass();
	Spawned->BossSpawnPoint = BSArenaStage::FindOrSpawnBossDoor(*World, Stage);
	Spawned->Seed = PickSeed();
	Spawned->FinishSpawning(FTransform(Center));
	Director = Spawned;
	World->SpawnActor<ABSCombatFx>(ABSCombatFx::StaticClass(), FTransform::Identity);
	if (CVarBSVfxWorld.GetValueOnGameThread() != 0)
	{
		World->SpawnActor<ABSVfxWorld>(ABSVfxWorld::StaticClass(), FTransform::Identity);
	}
	UE_LOG(LogBestSlayer, Log, TEXT("Partie lancée (graine %d)"), Spawned->Seed);
	if (ABSAutoPilot::Requested())
	{
		World->SpawnActor<ABSAutoPilot>(ABSAutoPilot::StaticClass(), FTransform::Identity);
	}
}

void ABSGameMode::BSRestart()
{
	if (UWorld* World = GetWorld())
	{
		World->ServerTravel(TEXT("?Restart"), false);
	}
}
