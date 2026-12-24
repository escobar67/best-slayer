#include "Hub/BSHubTour.h"

#include "BestSlayer.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Combat/BSHittable.h"
#include "Components/PointLightComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UI/Menus/BSMenuHubActor.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

namespace BSHubTourDetail
{
	/** Lumen, textures et ombres se posent, une fois les shaders prêts. */
	constexpr float FirstSettleS = 12.f;
	constexpr float SettleS = 4.f;
	constexpr float MeasureS = 3.f;
	/** Laisse partir la capture avant de bouger la caméra. */
	constexpr float AfterShotS = 0.5f;
	/** Attente des shaders, toutes vues comprises : au-delà, le tour continue et le rapport le dit. */
	constexpr float ShaderWaitMaxS = 240.f;

	FString OutDir()
	{
		return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("HubTour"));
	}
}

ABSHubTour::ABSHubTour()
{
	PrimaryActorTick.bCanEverTick = true;
}

bool ABSHubTour::Requested()
{
	return FParse::Param(FCommandLine::Get(), TEXT("BSHubTour"));
}

void ABSHubTour::Place(const BSHubTour::FStop& Stop)
{
	// Les réglages du joueur remettent une limite de cadence : levée à chaque arrêt, sinon on mesurerait l'écran
	for (const TCHAR* Name : {TEXT("t.MaxFPS"), TEXT("r.VSync")})
	{
		if (IConsoleVariable* Limit = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Limit->Set(0, ECVF_SetByConsole);
		}
	}
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC == nullptr || Hub == nullptr)
	{
		return;
	}
	if (Stop.bNoShadow)
	{
		TArray<UPointLightComponent*> Lamps;
		Hub->GetComponents(Lamps);
		for (UPointLightComponent* Lamp : Lamps) { Lamp->SetCastShadows(false); }
	}
	if (Stop.bGameView)
	{
		PC->SetViewTargetWithBlend(PC->GetPawn(), 0.f);
		return;
	}
	if (Camera == nullptr)
	{
		Camera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity);
	}
	if (Camera != nullptr)
	{
		const FVector Eye = Hub->PointToWorld(Stop.Eye.X, Stop.Eye.Y, Stop.Eye.Z);
		const FVector Target = Hub->PointToWorld(Stop.Target.X, Stop.Target.Y, Stop.Target.Z);
		Camera->SetActorLocationAndRotation(Eye, (Target - Eye).Rotation());
		Camera->GetCameraComponent()->SetFieldOfView(70.f);
		PC->SetViewTargetWithBlend(Camera, 0.f);
	}
}

void ABSHubTour::Strike()
{
	ABSMenuHubDummy* Dummy = Hub != nullptr ? Hub->GetDummy() : nullptr;
	if (Dummy == nullptr || Camera == nullptr)
	{
		return;
	}
	FBSHitPacket Packet;
	Packet.BaseDamage = 40;
	Packet.Direction = (Dummy->GetActorLocation() - Camera->GetActorLocation()).GetSafeNormal2D();
	Dummy->ReceiveHeroHit(Packet);
}

void ABSHubTour::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = FPlatformTime::Seconds();
	const float Real = LastSeconds > 0.0 ? static_cast<float>(Now - LastSeconds) : 0.f;
	LastSeconds = Now;
	if (bDone)
	{
		return;
	}
	const TArray<BSHubTour::FStop>& Stops = BSHubTour::Stops();
	if (Index >= Stops.Num())
	{
		Finish();
		return;
	}
	const BSHubTour::FStop& Stop = Stops[Index];
	if (!bPlaced)
	{
		Place(Stop);
		bPlaced = true;
		StopTime = 0.f;
		return;
	}
	if (!bShot && !bStruck && ShadersPending())
	{
		// Les matières viennent d'être refaites : l'éditeur les compile à la première vue. Rien ne se mesure avant.
		if (ShaderWaitS < BSHubTourDetail::ShaderWaitMaxS)
		{
			ShaderWaitS += Real;
			StopTime = 0.f;
			FrameMs.Reset();
			return;
		}
		bShadersLate = true;
	}
	StopTime += Real;
	const float Settle = Index == 0 ? BSHubTourDetail::FirstSettleS : BSHubTourDetail::SettleS;
	const float ShotAt = Settle + BSHubTourDetail::MeasureS;
	if (StopTime > Settle && StopTime < ShotAt)
	{
		FrameMs.Add(Real * 1000.f);
		return;
	}
	if (StopTime >= ShotAt && !bShot)
	{
		if (Stop.bStrike && !bStruck)
		{
			// L'image suivante : le mannequin a eu le temps de s'éclairer, quel que soit l'ordre des acteurs
			Strike();
			bStruck = true;
			return;
		}
		const FString Path = FPaths::Combine(BSHubTourDetail::OutDir(), FString(TEXT("hub_")) + Stop.Name + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(Path, Stop.bGameView, false);
		Taken.Add({FString(Stop.Name), BSHubTour::Measure(FrameMs)});
		bShot = true;
		return;
	}
	if (StopTime >= ShotAt + BSHubTourDetail::AfterShotS)
	{
		++Index;
		FrameMs.Reset();
		bPlaced = bStruck = bShot = false;
	}
}

bool ABSHubTour::ShadersPending()
{
#if WITH_EDITOR
	return GShaderCompilingManager != nullptr && GShaderCompilingManager->IsCompiling();
#else
	return false;
#endif
}

void ABSHubTour::Finish()
{
	bDone = true;
	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	const TSharedRef<FJsonObject> Views = MakeShared<FJsonObject>();
	for (const FTaken& T : Taken)
	{
		const TSharedRef<FJsonObject> V = MakeShared<FJsonObject>();
		V->SetNumberField(TEXT("images"), T.Frames.Count);
		V->SetNumberField(TEXT("ms_moyenne"), T.Frames.MeanMs);
		V->SetNumberField(TEXT("ms_99e_centile"), T.Frames.P99Ms);
		V->SetNumberField(TEXT("ms_pire"), T.Frames.WorstMs);
		Views->SetObjectField(T.Name, V);
	}
	Root->SetObjectField(TEXT("vues"), Views);
	Root->SetBoolField(TEXT("shaders_en_retard"), bShadersLate);
	// Des temps d'image ne se comparent qu'à taille et qualité égales
	int32 Wide = 0;
	int32 High = 0;
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->GetViewportSize(Wide, High); }
	Root->SetNumberField(TEXT("largeur"), Wide);
	Root->SetNumberField(TEXT("hauteur"), High);
	for (const TCHAR* Name : {TEXT("sg.GlobalIlluminationQuality"), TEXT("sg.ShadowQuality"), TEXT("sg.ReflectionQuality"), TEXT("r.ScreenPercentage")})
	{
		if (const IConsoleVariable* Setting = IConsoleManager::Get().FindConsoleVariable(Name)) { Root->SetNumberField(Name, Setting->GetFloat()); }
	}
	FString Text;
	FJsonSerializer::Serialize(Root, TJsonWriterFactory<>::Create(&Text));
	const FString Path = FPaths::Combine(BSHubTourDetail::OutDir(), TEXT("hub_report.json"));
	FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogBestSlayer, Display, TEXT("Tour du hub terminé : %s"), *Path);
	FPlatformMisc::RequestExit(false);
}
