#include "Game/BSGameMode.h"

#include "Arena/BSArenaActor.h"
#include "Game/BSAutoPilot.h"
#include "BestSlayer.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/BSPlayActors.h"
#include "Game/BSPlayableHero.h"
#include "Game/BSPlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"
#include "Presentation/BSCombatFx.h"
#include "Presentation/BSPresentationData.h"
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

void ABSGameMode::SpawnCharacterFill(const ABSArenaActor* Arena)
{
	const FBSPresentationData& P = FBSPresentationData::Get();
	UDirectionalLightComponent* Moon = Arena ? Arena->FindComponentByClass<UDirectionalLightComponent>() : nullptr;
	if (!Moon || P.CharacterFillLux <= 0.f)
	{
		return;
	}
	// Une seule lumière directionnelle sert au brouillard et aux translucides : la lune (sinon message du moteur à l'écran)
	Moon->ForwardShadingPriority = 1;
	Moon->MarkRenderStateDirty();
	const FRotator Rot(P.CharacterFillPitchDeg, Moon->GetComponentRotation().Yaw + 180.f, 0.f);
	ADirectionalLight* Fill = GetWorld()->SpawnActorDeferred<ADirectionalLight>(ADirectionalLight::StaticClass(), FTransform(Rot));
	if (!Fill)
	{
		return;
	}
	if (UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(Fill->GetLightComponent()))
	{
		L->SetMobility(EComponentMobility::Movable);
		L->SetAtmosphereSunLight(false); // la lune reste le seul astre du ciel
		L->SetCastShadows(false);
		L->SetVolumetricScatteringIntensity(0.f);
		L->SetIndirectLightingIntensity(0.f);
		L->SetLightingChannels(false, true, false);
		L->SetIntensity(P.CharacterFillLux);
		L->SetLightColor(FLinearColor(FColor::FromHex(P.CharacterFillColor)), true);
	}
	Fill->FinishSpawning(FTransform(Rot));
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
	SpawnCharacterFill(Arena);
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
