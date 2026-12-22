#include "Game/BSGameMode.h"

#include "Arena/BSArenaActor.h"
#include "Game/BSAutoPilot.h"
#include "BestSlayer.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/BSPlayActors.h"
#include "Game/BSPlayableHero.h"
#include "Game/BSPlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"
#include "UI/BSCombatHud.h"
#include "Waves/BSWaveDirector.h"

ABSGameMode::ABSGameMode()
{
	DefaultPawnClass = ABSPlayableHero::StaticClass();
	PlayerControllerClass = ABSPlayerController::StaticClass();
	HUDClass = ABSCombatHud::StaticClass();
}

ABSArenaActor* ABSGameMode::FindOrSpawnArena()
{
	for (TActorIterator<ABSArenaActor> It(GetWorld()); It; ++It)
	{
		return *It;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UE_LOG(LogBestSlayer, Log, TEXT("Pas d'arène dans la carte : La Fonderie est posée à l'origine"));
	return GetWorld()->SpawnActor<ABSArenaActor>(ABSArenaActor::StaticClass(), FTransform::Identity, Params);
}

AActor* ABSGameMode::FindOrSpawnBossDoor(ABSArenaActor* Arena)
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("PorteBoss")))
		{
			return *It;
		}
	}
	if (!Arena)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATargetPoint* Door = GetWorld()->SpawnActor<ATargetPoint>(ATargetPoint::StaticClass(), Arena->GetBossDoor(), Params);
	if (Door)
	{
		Door->Tags.Add(TEXT("PorteBoss"));
	}
	return Door;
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
	ABSArenaActor* Arena = FindOrSpawnArena();
	// Au centre de l'arène, au sol : portes, bornes et tolérance de sol des apparitions sont relatives au directeur
	FVector Center = Arena ? Arena->GetActorLocation() : FVector::ZeroVector;
	if (Arena)
	{
		Center.Z = Arena->GetHeroStart().GetLocation().Z;
	}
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
	Spawned->BossSpawnPoint = FindOrSpawnBossDoor(Arena);
	Spawned->Seed = PickSeed();
	Spawned->FinishSpawning(FTransform(Center));
	Director = Spawned;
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
