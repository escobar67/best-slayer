#include "Presentation/BSCharacterRimActor.h"

#include "BestSlayer.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Data/BSGamePaths.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Common/BSFlatJsonLoader.h"

namespace BSCharacterRimDetail
{
	/** contour_personnages.json, lu une fois. */
	const FBSFlatJson& Settings()
	{
		static const FBSFlatJson Read = []
		{
			FBSFlatJson Json;
			TArray<FString> Errors;
			if (!BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/contour_personnages.json")), Json, Errors))
			{
				UE_LOG(LogBestSlayer, Warning, TEXT("contour_personnages.json illisible"));
			}
			return Json;
		}();
		return Read;
	}
}

ABSCharacterRim::ABSCharacterRim()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // après la caméra : le contour ne traîne pas d'une image
	bReplicates = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
}

bool ABSCharacterRim::Raise(UWorld& World, const FString& MapId)
{
	for (TActorIterator<ABSCharacterRim> It(&World); It; ++It)
	{
		It->Destroy();
	}
	if (World.GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	FBSCharacterRim Wanted;
	if (!Wanted.Load(BSCharacterRimDetail::Settings(), MapId) || !Wanted.IsOn())
	{
		return false;
	}
	ABSCharacterRim* Rim = World.SpawnActor<ABSCharacterRim>();
	if (!Rim)
	{
		return false;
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
		const bool bDark = I == FBSCharacterRim::DarkLamp;
		L->SetLightingChannels(false, !bDark, bDark); // personnages seuls (BSModelPresenter)
		L->SetAffectTranslucentLighting(false);
		if (I < 2)
		{
			L->SetSpecularScale(Wanted.Gloss); // le fer noir ne renvoie que des reflets : son supplément les garde
		}
		L->SetIntensity(Lamp.Lux);
		L->SetLightColor(FLinearColor(FColor::FromHex(Lamp.Color)), true);
		L->SetupAttachment(Rim->GetRootComponent());
		L->SetUsingAbsoluteRotation(true);
		L->RegisterComponent();
		Rim->Lamps.Add(L);
	}
	Rim->Follow(0.f);
	return true;
}

bool ABSCharacterRim::IsDark(const FString& TypeId)
{
	static const TArray<FString> Types = FBSCharacterRim::ReadDark(BSCharacterRimDetail::Settings());
	return Types.Contains(TypeId);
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
