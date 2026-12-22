#include "Match/BSMatchGameMode.h"

#include "Arena/BSArenaActor.h"
#include "Arena/Radome/BSRadomeArenaActor.h"
#include "BestSlayer.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/BSAutoPilot.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchFx.h"
#include "Match/BSMatchHeroes.h"
#include "Match/BSMatchHud.h"
#include "Match/BSMatchPilot.h"
#include "Match/BSMatchPlay.h"
#include "Match/BSMatchPlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Presentation/BSCombatFx.h"
#include "Presentation/BSPresentationData.h"
#include "Vfx/BSVfxWorld.h"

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

FString ABSMatchGameMode::GetArenaId() const
{
	TActorIterator<ABSRadomeArenaActor> It(GetWorld());
	return It ? TEXT("radome") : TEXT("fonderie");
}

TArray<FString> ABSMatchGameMode::GetArenas() const
{
	TArray<FString> Out;
	const FString Here = GetArenaId();
	for (const FString& Id : BSMatchPlay::Arenas())
	{
		if (Id == Here || FPackageName::DoesPackageExist(BSMatchPlay::ArenaMap(Id))) { Out.Add(Id); }
	}
	return Out;
}

ABSMatchGameMode::FArena ABSMatchGameMode::FindOrSpawnArena()
{
	FArena Out;
	const auto Read = [&Out](auto* Arena)
	{
		Out.Actor = Arena;
		Out.HeroStart = Arena->GetHeroStart();
		Out.BossDoor = Arena->GetBossDoor();
	};
	for (TActorIterator<ABSRadomeArenaActor> It(GetWorld()); It; ++It)
	{
		Read(*It);
		return Out;
	}
	for (TActorIterator<ABSArenaActor> It(GetWorld()); It; ++It)
	{
		Read(*It);
		return Out;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ABSArenaActor* Spawned = GetWorld()->SpawnActor<ABSArenaActor>(ABSArenaActor::StaticClass(), FTransform::Identity, Params))
	{
		Read(Spawned);
	}
	return Out;
}

AActor* ABSMatchGameMode::FindOrSpawnBossDoor(const FArena& Arena)
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("PorteBoss")))
		{
			return *It;
		}
	}
	if (!Arena.Actor)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATargetPoint* Door = GetWorld()->SpawnActor<ATargetPoint>(ATargetPoint::StaticClass(), Arena.BossDoor, Params);
	if (Door)
	{
		Door->Tags.Add(TEXT("PorteBoss"));
	}
	return Door;
}

void ABSMatchGameMode::SpawnFill(const AActor* Arena)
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
	const FArena Arena = FindOrSpawnArena();
	SpawnFill(Arena.Actor);
	// Au centre de l'arène, au sol : portes, bornes et points d'apparition sont relatifs au directeur
	FVector Center = Arena.Actor ? Arena.Actor->GetActorLocation() : FVector::ZeroVector;
	if (Arena.Actor)
	{
		Center.Z = Arena.HeroStart.GetLocation().Z;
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
	Spawned->Map = GetArenaId();
	Spawned->Seed = MatchSeed;
	Spawned->bHold = bMenu;
	Spawned->BossDoor = FindOrSpawnBossDoor(Arena);
	Spawned->FinishSpawning(FTransform(Center));
	Director = Spawned;
	// Morts d'ennemis et coups du Fantassin, puis coups des trois autres héros
	World->SpawnActor<ABSCombatFx>(ABSCombatFx::StaticClass(), FTransform::Identity);
	World->SpawnActor<ABSMatchFx>(ABSMatchFx::StaticClass(), FTransform::Identity);
	// Effets des kits et des boss : même réglage que la mini-version (bs.Vfx.World)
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
	FString Options = FString(TEXT("game=/Script/BestSlayer.BSMatchGameMode?BSHero=")) + HeroId;
	if (!BossId.IsEmpty()) { Options += FString(TEXT("?BSBoss=")) + BossId; }
	if (!MatchMode.IsEmpty()) { Options += FString(TEXT("?BSMode=")) + MatchMode; }
	if (bSeedAsked && !bToMenu) { Options += FString(TEXT("?BSSeed=")) + FString::FromInt(MatchSeed); }
	if (bToMenu) { Options += TEXT("?BSMenu=1"); }
	const bool bMove = !NextArena.IsEmpty() && NextArena != GetArenaId();
	const FString Level = bMove ? BSMatchPlay::ArenaMap(NextArena) : UGameplayStatics::GetCurrentLevelName(this, true);
	UGameplayStatics::OpenLevel(this, FName(*Level), true, Options);
}

void ABSMatchGameMode::Choose(const FString& Hero, const FString& Boss, const FString& Arena)
{
	NextArena = Arena;
	HeroId = Hero;
	BossId = Boss;
}
