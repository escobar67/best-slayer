#include "Match/BSMatchGameMode.h"

#include "Arena/BSArenaActor.h"
#include "BestSlayer.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchFx.h"
#include "Match/BSMatchHeroes.h"
#include "Match/BSMatchHud.h"
#include "Match/BSMatchPlay.h"
#include "Match/BSMatchPlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"
#include "Presentation/BSCombatFx.h"
#include "Presentation/BSPresentationData.h"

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
	if (MatchSeed == 0)
	{
		MatchSeed = static_cast<int32>(GetTypeHash(FDateTime::Now().GetTicks()) & 0x7fffffff) | 1;
	}
}

UClass* ABSMatchGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	UClass* Hero = BSMatchHeroes::ClassFor(HeroId);
	return Hero ? Hero : Super::GetDefaultPawnClassForController_Implementation(InController);
}

ABSArenaActor* ABSMatchGameMode::FindOrSpawnArena()
{
	for (TActorIterator<ABSArenaActor> It(GetWorld()); It; ++It)
	{
		return *It;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return GetWorld()->SpawnActor<ABSArenaActor>(ABSArenaActor::StaticClass(), FTransform::Identity, Params);
}

AActor* ABSMatchGameMode::FindOrSpawnBossDoor(const ABSArenaActor* Arena)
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

void ABSMatchGameMode::SpawnFill(const ABSArenaActor* Arena)
{
	const FBSPresentationData& P = FBSPresentationData::Get();
	UDirectionalLightComponent* Moon = Arena ? Arena->FindComponentByClass<UDirectionalLightComponent>() : nullptr;
	if (!Moon || P.CharacterFillLux <= 0.f)
	{
		return;
	}
	Moon->SetForwardShadingPriority(1);
	const FTransform Xf(FRotator(P.CharacterFillPitchDeg, Moon->GetComponentRotation().Yaw + 180.f, 0.f));
	ADirectionalLight* Fill = GetWorld()->SpawnActorDeferred<ADirectionalLight>(ADirectionalLight::StaticClass(), Xf);
	if (!Fill)
	{
		return;
	}
	if (UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(Fill->GetLightComponent()))
	{
		L->SetMobility(EComponentMobility::Movable);
		L->SetAtmosphereSunLight(false);
		L->SetCastShadows(false);
		L->SetVolumetricScatteringIntensity(0.f);
		L->SetIndirectLightingIntensity(0.f);
		L->SetLightingChannels(false, true, false);
		L->SetIntensity(P.CharacterFillLux);
		L->SetLightColor(FLinearColor(FColor::FromHex(P.CharacterFillColor)), true);
	}
	Fill->FinishSpawning(Xf);
}

void ABSMatchGameMode::StartPlay()
{
	Super::StartPlay();
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const ABSArenaActor* Arena = FindOrSpawnArena();
	SpawnFill(Arena);
	// Au centre de l'arène, au sol : portes, bornes et points d'apparition sont relatifs au directeur
	FVector Center = Arena ? Arena->GetActorLocation() : FVector::ZeroVector;
	if (Arena)
	{
		Center.Z = Arena->GetHeroStart().GetLocation().Z;
	}
	ABSMatchDirector* Spawned = World->SpawnActorDeferred<ABSMatchDirector>(ABSMatchDirector::StaticClass(), FTransform(Center), this,
		nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Spawned)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Directeur de partie non créé"));
		return;
	}
	Spawned->Mode = MatchMode;
	Spawned->FinalBoss = BossId;
	Spawned->Seed = MatchSeed;
	Spawned->bHold = bMenu;
	Spawned->BossDoor = FindOrSpawnBossDoor(Arena);
	Spawned->FinishSpawning(FTransform(Center));
	Director = Spawned;
	// Morts d'ennemis et coups du Fantassin, puis coups des trois autres héros
	World->SpawnActor<ABSCombatFx>(ABSCombatFx::StaticClass(), FTransform::Identity);
	World->SpawnActor<ABSMatchFx>(ABSMatchFx::StaticClass(), FTransform::Identity);
}

void ABSMatchGameMode::BSMatchRestart() { Reload(false); }
void ABSMatchGameMode::BackToMenu() { Reload(true); }

void ABSMatchGameMode::Reload(bool bToMenu)
{
	FString Options = FString(TEXT("game=/Script/BestSlayer.BSMatchGameMode?BSHero=")) + HeroId;
	if (!BossId.IsEmpty()) { Options += FString(TEXT("?BSBoss=")) + BossId; }
	if (!MatchMode.IsEmpty()) { Options += FString(TEXT("?BSMode=")) + MatchMode; }
	if (bToMenu) { Options += TEXT("?BSMenu=1"); }
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)), true, Options);
}

void ABSMatchGameMode::Choose(const FString& Hero, const FString& Boss)
{
	HeroId = Hero;
	BossId = Boss;
}
