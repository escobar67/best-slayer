#include "Hub/BSHubNight.h"

#include "Arena/BSArenaLayout.h"
#include "BestSlayer.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

ABSHubNight::ABSHubNight()
{
	USceneComponent* Base = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Base);
	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("LuneDuHub"));
	Moon->SetupAttachment(Base);
	Moon->SetMobility(EComponentMobility::Movable);
	Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("LumiereDuHub"));
	Sky->SetupAttachment(Base);
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->bRealTimeCapture = true;
	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("BrumeDuHub"));
	Fog->SetupAttachment(Base);
	Eye = CreateDefaultSubobject<UPostProcessComponent>(TEXT("ImageDuHub"));
	Eye->SetupAttachment(Base);
	Eye->bUnbound = true;
	Dome = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("CielDuHub"));
	Dome->SetupAttachment(Base);
	Dome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Dome->SetCastShadow(false);
	Dome->bAffectDynamicIndirectLighting = false;
	Dome->bAffectDistanceFieldLighting = false;
}

ABSHubNight* ABSHubNight::Raise(UWorld& World, const FVector& Center)
{
	ABSHubNight* Night = World.SpawnActor<ABSHubNight>(ABSHubNight::StaticClass(), FTransform(Center));
	if (Night != nullptr)
	{
		Night->SilenceMap();
		Night->BuildDome();
		Night->Light();
	}
	return Night;
}

void ABSHubNight::SilenceMap()
{
	int32 Silenced = 0;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (*It == this || It->IsA<APawn>())
		{
			continue;
		}
		if (APostProcessVolume* Volume = Cast<APostProcessVolume>(*It))
		{
			Volume->bUnbound = false;
			++Silenced;
			continue;
		}
		It->ForEachComponent<USceneComponent>(false, [&Silenced](USceneComponent* C)
		{
			if (UPostProcessComponent* Lens = Cast<UPostProcessComponent>(C))
			{
				// Seule l'image de l'arène fixe l'exposition ; les coups de poing des effets ne la touchent pas
				if (Lens->Settings.bOverride_AutoExposureBias)
				{
					Lens->bEnabled = false;
					++Silenced;
				}
			}
			else if (Cast<UDirectionalLightComponent>(C) != nullptr || Cast<USkyLightComponent>(C) != nullptr
				|| Cast<UExponentialHeightFogComponent>(C) != nullptr || Cast<USkyAtmosphereComponent>(C) != nullptr)
			{
				C->SetVisibility(false);
				++Silenced;
			}
		});
	}
	UE_LOG(LogBestSlayer, Log, TEXT("Hub : %d lumière(s) et réglage(s) d'image de la carte éteints"), Silenced);
}

void ABSHubNight::BuildDome()
{
	// Le ciel peint du Radôme, repeint en nuit : même matière, autres couleurs
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/BestSlayer/Arena/Radome/MI_Radome_Ciel"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Paint == nullptr)
	{
		// Sans elle, la brume devient le fond : une nuit bleue unie plutôt qu'un vide noir
		UE_LOG(LogBestSlayer, Warning, TEXT("Hub : ciel peint absent (build_radome.py), fond de brume à la place"));
		Fog->SetFogMaxOpacity(1.f);
		return;
	}
	constexpr int32 Rings = 16;
	constexpr int32 Sides = 32;
	const float R = Look.DomeM * 100.f;
	TArray<FVector> Points;
	TArray<FVector> Normals;
	TArray<FVector2D> UV;
	TArray<int32> Index;
	for (int32 I = 0; I <= Rings; ++I)
	{
		const double Up = UE_DOUBLE_PI * (static_cast<double>(I) / static_cast<double>(Rings) - 0.5);
		for (int32 J = 0; J <= Sides; ++J)
		{
			const double Turn = UE_DOUBLE_TWO_PI * static_cast<double>(J) / static_cast<double>(Sides);
			const FVector Dir(FMath::Cos(Up) * FMath::Cos(Turn), FMath::Cos(Up) * FMath::Sin(Turn), FMath::Sin(Up));
			Points.Add(Dir * R);
			Normals.Add(-Dir);
			UV.Add(FVector2D(static_cast<double>(J) / Sides, static_cast<double>(I) / Rings));
		}
	}
	for (int32 I = 0; I < Rings; ++I)
	{
		for (int32 J = 0; J < Sides; ++J)
		{
			const int32 A = I * (Sides + 1) + J;
			const int32 B = A + Sides + 1;
			for (const int32 V : {A, B, A + 1, A + 1, B, B + 1}) { Index.Add(V); }
		}
	}
	Dome->CreateMeshSection(0, Points, Index, Normals, UV, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
	UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Paint, this);
	Dome->SetMaterial(0, Mid);
	if (Mid == nullptr)
	{
		return;
	}
	Mid->SetVectorParameterValue(TEXT("Zenith"), Look.Zenith);
	Mid->SetVectorParameterValue(TEXT("Horizon"), Look.Horizon);
	Mid->SetVectorParameterValue(TEXT("Ground"), Look.Ground);
	Mid->SetVectorParameterValue(TEXT("CloudLit"), Look.CloudLit);
	Mid->SetVectorParameterValue(TEXT("CloudShade"), Look.CloudShade);
	Mid->SetVectorParameterValue(TEXT("LightTint"), Look.MoonGlow);
	const FVector Toward = Look.MoonInSky.GetSafeNormal();
	Mid->SetVectorParameterValue(TEXT("SunDir"), FLinearColor(static_cast<float>(Toward.X), static_cast<float>(Toward.Y), static_cast<float>(Toward.Z), 1.f));
	struct FKnob
	{
		const TCHAR* Name;
		float Value;
	};
	// Lune nette derrière des nuages troués ; ni rayons ni bancs dorés du couchant
	for (const FKnob& Knob : {FKnob{TEXT("Stars"), Look.Stars}, FKnob{TEXT("CloudGain"), 1.f}, FKnob{TEXT("Coverage"), 0.42f}, FKnob{TEXT("Sharpness"), 0.16f},
		FKnob{TEXT("Cirrus"), 0.f}, FKnob{TEXT("Rays"), 0.f}, FKnob{TEXT("Halo"), 0.12f}, FKnob{TEXT("DiscPower"), 3500.f}, FKnob{TEXT("DiscGain"), 2.4f},
		FKnob{TEXT("Banks"), 0.f}, FKnob{TEXT("Volume"), 1.f}})
	{
		Mid->SetScalarParameterValue(Knob.Name, Knob.Value);
	}
	// Le ciel peint garde ses étoiles ; tours et îles, plus proches, prennent la brume
	Fog->SetFogCutoffDistance((Look.DomeM - 60.f) * 100.f);
}

void ABSHubNight::Light()
{
	Moon->SetWorldRotation(BSArenaSpace::GodotLightDirectionToUnreal(Look.MoonRotationDeg).Rotation());
	Moon->SetIntensity(Look.MoonEnergy * Look.LuxPerEnergy);
	Moon->SetLightColor(FLinearColor(FColor(static_cast<uint8>(Look.MoonColor.R * 255.f), static_cast<uint8>(Look.MoonColor.G * 255.f), static_cast<uint8>(Look.MoonColor.B * 255.f))), true);
	Moon->SetLightSourceAngle(0.9f);
	Moon->SetCastShadows(true);
	Moon->SetDynamicShadowDistanceMovableLight(Look.ShadowM * 100.f);
	Moon->SetAtmosphereSunLight(false);

	Sky->SetIntensity(Look.SkyLight);
	Sky->bLowerHemisphereIsBlack = false;
	Sky->SetLowerHemisphereColor(Look.LowerSky);
	Sky->MarkRenderStateDirty();

	Fog->SetFogDensity(Look.FogDensity);
	Fog->SetFogHeightFalloff(Look.FogFalloff);
	Fog->SetFogInscatteringColor(Look.FogColor);
	if (Dome->GetNumSections() > 0) { Fog->SetFogMaxOpacity(Look.FogMaxOpacity); }

	FPostProcessSettings& S = Eye->Settings;
	S.bOverride_AutoExposureMethod = true;
	S.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = Look.ExposureEV;
	S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	S.AutoExposureApplyPhysicalCameraExposure = false;
	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = Look.Bloom;
	S.bOverride_BloomThreshold = true;
	S.BloomThreshold = Look.BloomThreshold;
	S.bOverride_ColorContrast = true;
	S.ColorContrast = FVector4(1.0, 1.0, 1.0, Look.Contrast);
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = Look.Vignette;
}
