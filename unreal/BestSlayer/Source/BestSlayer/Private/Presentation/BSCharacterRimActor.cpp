#include "Presentation/BSCharacterRimActor.h"

#include "BestSlayer.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Data/BSGamePaths.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Common/BSFlatJsonLoader.h"

ABSCharacterRim::ABSCharacterRim()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // après la caméra : le contour ne traîne pas d'une image
	bReplicates = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
}

void ABSCharacterRim::Raise(UWorld& World, const FString& MapId)
{
	for (TActorIterator<ABSCharacterRim> It(&World); It; ++It)
	{
		It->Destroy();
	}
	if (World.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	FBSFlatJson Json;
	TArray<FString> Errors;
	FBSCharacterRim Wanted;
	if (!BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/contour_personnages.json")), Json, Errors))
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("contour_personnages.json illisible"));
		return;
	}
	if (!Wanted.Load(Json, MapId) || !Wanted.IsOn())
	{
		return;
	}
	ABSCharacterRim* Rim = World.SpawnActor<ABSCharacterRim>();
	if (!Rim)
	{
		return;
	}
	Rim->Look = Wanted;
	for (int32 I = 0; I < FBSCharacterRim::LampCount; ++I)
	{
		const FBSRimLamp Lamp = Wanted.Lamp(I, 0.f);
		if (Lamp.Lux <= 0.f)
		{
			Rim->Lamps.Add(nullptr);
			continue;
		}
		UDirectionalLightComponent* L = NewObject<UDirectionalLightComponent>(Rim);
		L->SetMobility(EComponentMobility::Movable);
		L->SetAtmosphereSunLight(false); // l'astre de l'arène reste le seul du ciel
		L->SetCastShadows(false);
		L->SetVolumetricScatteringIntensity(0.f);
		L->SetIndirectLightingIntensity(0.f);
		L->SetLightingChannels(false, true, false); // personnages seuls (BSModelPresenter)
		L->SetIntensity(Lamp.Lux);
		L->SetLightColor(FLinearColor(FColor::FromHex(Lamp.Color)), true);
		L->SetupAttachment(Rim->GetRootComponent());
		L->SetUsingAbsoluteRotation(true);
		L->RegisterComponent();
		Rim->Lamps.Add(L);
	}
	Rim->Follow(0.f);
}

void ABSCharacterRim::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->PlayerCameraManager)
	{
		Follow(Player->PlayerCameraManager->GetCameraRotation().Yaw);
	}
}

void ABSCharacterRim::Follow(float CameraYawDeg)
{
	for (int32 I = 0; I < Lamps.Num(); ++I)
	{
		if (Lamps[I])
		{
			const FBSRimLamp Lamp = Look.Lamp(I, CameraYawDeg);
			Lamps[I]->SetWorldRotation(FRotator(Lamp.PitchDeg, Lamp.YawDeg, 0.f));
		}
	}
}
