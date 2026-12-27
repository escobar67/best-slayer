#include "Match/BSMatchNight.h"

#include "Arena/BSFonderieKit.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Hero/Common/BSFlatJson.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchHeroRig.h"
#include "MaterialTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Vfx/BSVfxDanger.h"
#include "Vfx/BSVfxWorld.h"

namespace
{
	/** Lampes pour les ennemis : au-delà, les plus lointains restent sombres. */
	constexpr int32 MatchNightLamps = 20;
	/** Teinte du halo du héros, clair de lune (`match_server.gd`). */
	const FLinearColor MatchNightHalo(0.72f, 0.84f, 1.f);
	constexpr float MatchNightHaloZ = 220.f;
	constexpr float MatchNightFoeZ = 120.f;
	/** Couleurs du ciel peint (Radôme et Cour de jour, puis Cour de nuit) qui s'éteignent avec la nuit. */
	const TCHAR* const MatchNightSkyColors[] = {TEXT("Zenith"), TEXT("Horizon"), TEXT("Ground"), TEXT("CloudLit"), TEXT("CloudShade"), TEXT("LightTint"),
		TEXT("CloudDark"), TEXT("MoonGlow"), TEXT("Nebula")};
	/** Part de jour des matières lumineuses de La Fonderie (build_fonderie_kit.py : « Nuit », 1 = jour). */
	const FName MatchNightDay(TEXT("Nuit"));
	/** Étiquette des lumières d'arène sans ombre qui baissent quand même. */
	const FName MatchNightFades(TEXT("NuitNeon"));
}

ABSMatchNight::ABSMatchNight()
	: Pool(MatchNightLamps)
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // après les déplacements : les lueurs collent aux corps
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

ABSMatchNight* ABSMatchNight::Fall(ABSMatchDirector& Director, const FBSFlatJson& MutatorsJson, const FBSFlatJson& BossesJson, float FadeS)
{
	UWorld* World = Director.GetWorld();
	const UBSMatchHeroRig* Rig = Director.GetRig();
	ABSMatchNight* Night = World && Rig && Rig->GetOwner() ? FallFor(*World, *Rig->GetOwner(), MutatorsJson, BossesJson, FadeS) : nullptr;
	if (Night) { Night->Match = &Director; }
	return Night;
}

ABSMatchNight* ABSMatchNight::FallFor(UWorld& World, AActor& HeroBody, const FBSFlatJson& MutatorsJson, const FBSFlatJson& BossesJson, float FadeS)
{
	ABSMatchNight* Night = World.SpawnActor<ABSMatchNight>(ABSMatchNight::StaticClass(), FTransform::Identity);
	if (!Night)
	{
		return nullptr;
	}
	Night->Lone = &HeroBody;
	Night->Tuning.Load(MutatorsJson);
	Night->FadeTime = FMath::Max(FadeS, 0.05f);
	if (const ABSVfxWorld* Vfx = ABSVfxWorld::Find(Night)) { Night->CandelaPerEnergy = Vfx->GetConfig().CandelaPerEnergy; }
	for (const TCHAR* Id : {TEXT("contremaitre"), TEXT("mere_crachat"), TEXT("grand_recycleur"), TEXT("astrarique")})
	{
		Night->BossColors.Add(FName(Id), FLinearColor(FColor::FromHex(BossesJson.TextOr(FString(Id) + TEXT(".model.telegraph"), TEXT("#E0331F")))));
	}
	Night->Gather();
	Night->HeroLamp = Night->MakeLamp(Night->Tuning.HeroGlowRangeCm);
	Night->HeroLamp->SetLightColor(MatchNightHalo);
	for (int32 i = 0; i < MatchNightLamps; ++i) { Night->Lamps.Add(Night->MakeLamp(Night->Tuning.EnemyGlowRangeCm)); }
	return Night;
}

UPointLightComponent* ABSMatchNight::MakeLamp(float RangeCm)
{
	UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetupAttachment(GetRootComponent());
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetIntensity(0.f);
	Lamp->SetAttenuationRadius(RangeCm);
	Lamp->SetCastShadows(false);
	Lamp->SetVisibility(false);
	Lamp->RegisterComponent();
	return Lamp;
}

void ABSMatchNight::Gather()
{
	bool bPainted = false;
	bool bSunFeedsSky = false;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		It->ForEachComponent<USceneComponent>(false, [&](USceneComponent* C)
		{
			if (UDirectionalLightComponent* Sun = Cast<UDirectionalLightComponent>(C))
			{
				// Les lumières d'appoint sans ombre (contre-jour, personnages) gardent les silhouettes lisibles
				// sauf celles que l'arène étiquette : un appoint qui remplace le rebond du ciel baisse avec lui
				if (!Sun->CastShadows && !Sun->ComponentHasTag(MatchNightFades)) { return; }
				Suns.Add({Sun, Sun->Intensity});
				bSunFeedsSky = bSunFeedsSky || Sun->bAtmosphereSunLight;
			}
			else if (UPointLightComponent* Lamp = Cast<UPointLightComponent>(C))
			{
				if (Lamp->ComponentHasTag(MatchNightFades)) { Rebounds.Add({Lamp, Lamp->Intensity}); }
			}
			else if (USkyLightComponent* Sky = Cast<USkyLightComponent>(C))
			{
				Skies.Add({Sky, Sky->Intensity});
			}
			else if (UExponentialHeightFogComponent* Fog = Cast<UExponentialHeightFogComponent>(C))
			{
				Fogs.Add({Fog, Fog->FogDensity, Fog->FogInscatteringLuminance, FLinearColor(Fog->VolumetricFogAlbedo)});
			}
			else if (UPostProcessComponent* Volume = Cast<UPostProcessComponent>(C))
			{
				if (Volume->Settings.bOverride_AutoExposureBias) { Eyes.Add({Volume, Volume->Settings.AutoExposureBias}); }
			}
			else if (UStaticMeshComponent* Glow = Cast<UStaticMeshComponent>(C); Glow && Glow->ComponentHasTag(FName(FBSFonderieKit::NightTag())))
			{
				// Ciel peint et brume du château de La Fonderie : une seule part de jour par matière
				for (int32 i = 0; i < Glow->GetNumMaterials(); ++i)
				{
					UMaterialInterface* Base = Glow->GetMaterial(i);
					float Day = 1.f;
					if (!Base || !Base->GetScalarParameterValue(FHashedMaterialParameterInfo(MatchNightDay), Day)) { continue; }
					UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(Base);
					if (!Mid) { Mid = Glow->CreateAndSetMaterialInstanceDynamic(i); }
					if (Mid)
					{
						Glows.Add(Mid);
						bPainted = true;
					}
				}
			}
			else if (UProceduralMeshComponent* Dome = Cast<UProceduralMeshComponent>(C); Dome && (Dome->GetFName() == FName(TEXT("CielPeint")) || Dome->ComponentHasTag(TEXT("CielPeint"))))
			{
				for (int32 i = 0; i < Dome->GetNumMaterials(); ++i)
				{
					UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(Dome->GetMaterial(i));
					if (!Mid) { Mid = Dome->GetMaterial(i) ? Dome->CreateAndSetMaterialInstanceDynamic(i) : nullptr; }
					if (!Mid) { continue; }
					TArray<FPaint> Colors;
					for (const TCHAR* Name : MatchNightSkyColors) { Colors.Add({FName(Name), Mid->K2_GetVectorParameterValue(FName(Name))}); }
					SkyPaints.Add(Mid);
					SkyColors.Add(Colors);
					Mid->SetScalarParameterValue(TEXT("Stars"), 1.f);
					bPainted = true;
				}
			}
		});
	}
	Captured = bPainted ? Tuning.SkyMult : (bSunFeedsSky ? Tuning.SunMult : 1.f);
	if (Suns.Num() == 0 || Skies.Num() == 0)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Nuit Néon : %d soleil et %d ciel trouvés, l'arène reste claire"), Suns.Num(), Skies.Num());
	}
}

void ABSMatchNight::Dim(float K)
{
	for (const FSun& S : Suns)
	{
		if (UDirectionalLightComponent* Light = S.Light.Get()) { Light->SetIntensity(S.Day * FBSMatchNightTuning::At(Tuning.SunMult, K)); }
	}
	for (const FRebound& R : Rebounds)
	{
		if (UPointLightComponent* Light = R.Light.Get()) { Light->SetIntensity(R.Day * FBSMatchNightTuning::At(Tuning.SunMult, K)); }
	}
	for (const FSky& S : Skies)
	{
		if (USkyLightComponent* Light = S.Light.Get()) { Light->SetIntensity(S.Day * Tuning.SkyLightMult(K, Captured)); }
	}
	const float Darker = FBSMatchNightTuning::At(1.f - Tuning.FogDarken, K);
	for (const FFog& F : Fogs)
	{
		if (UExponentialHeightFogComponent* Fog = F.Fog.Get())
		{
			Fog->SetFogDensity(F.Density * FBSMatchNightTuning::At(Tuning.FogDensityMult, K));
			Fog->SetFogInscatteringColor(F.Color * Darker);
			Fog->SetVolumetricFogAlbedo((F.Albedo * Darker).ToFColor(true));
		}
	}
	for (const FEye& E : Eyes)
	{
		if (UPostProcessComponent* Volume = E.Volume.Get()) { Volume->Settings.AutoExposureBias = E.Day + Tuning.ExposureShift(K); }
	}
	for (UMaterialInstanceDynamic* Mid : Glows)
	{
		if (Mid) { Mid->SetScalarParameterValue(MatchNightDay, FBSMatchNightTuning::At(Tuning.SkyMult, K)); }
	}
	for (int32 i = 0; i < SkyPaints.Num() && i < SkyColors.Num(); ++i)
	{
		for (const FPaint& P : SkyColors[i])
		{
			FLinearColor C = P.Day * FBSMatchNightTuning::At(Tuning.SkyMult, K);
			C.A = P.Day.A;
			SkyPaints[i]->SetVectorParameterValue(P.Name, C);
		}
	}
}

FLinearColor ABSMatchNight::GlowOf(const AActor& Foe)
{
	if (const ABSBossBase* Boss = Cast<ABSBossBase>(&Foe))
	{
		const FLinearColor* Found = BossColors.Find(Boss->BossId);
		return Found ? *Found : FLinearColor::FromSRGBColor(FColor(224, 51, 31));
	}
	const UGameInstance* Game = GetGameInstance();
	const UBSGameDataSubsystem* Data = Game ? Game->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
	const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(&Foe);
	const FLinearColor* Found = Data && Enemy ? Data->GetData().Feedback.TelegraphColors.Find(Enemy->EnemyId) : nullptr;
	return Found ? *Found : FLinearColor::FromSRGBColor(FColor(224, 51, 31));
}

void ABSMatchNight::TickLamps(float Dt)
{
	const ABSMatchDirector* D = Match.Get();
	const AActor* Hero = D && D->GetRig() ? D->GetRig()->GetOwner() : Lone.Get();
	const float K = FMath::Clamp(Age / FadeTime, 0.f, 1.f);
	HeroLamp->SetVisibility(Hero != nullptr);
	if (!Hero)
	{
		return;
	}
	HeroLamp->SetWorldLocation(Hero->GetActorLocation() + FVector(0.f, 0.f, MatchNightHaloZ - 90.f));
	HeroLamp->SetIntensity(Tuning.HeroGlowEnergy * CandelaPerEnergy * K);

	struct FFoe
	{
		const AActor* Actor = nullptr;
		double Gap = 0.0;
	};
	TArray<FFoe> Foes;
	const FVector Here = Hero->GetActorLocation();
	const auto Light = [&Foes, &Here](const ABSBossBase* Boss, const ABSEnemyBase* Enemy)
	{
		if (Boss && !Boss->IsDead()) { Foes.Add({Boss, 0.0}); }
		if (Enemy && !Enemy->IsDead()) { Foes.Add({Enemy, FVector::DistSquared(Enemy->GetActorLocation(), Here)}); }
	};
	if (D)
	{
		for (const TWeakObjectPtr<ABSBossBase>& Boss : D->GetBosses()) { Light(Boss.Get(), nullptr); }
		for (const TWeakObjectPtr<ABSEnemyBase>& Enemy : D->GetEnemies()) { Light(nullptr, Enemy.Get()); }
	}
	else
	{
		for (TActorIterator<ABSBossBase> It(GetWorld()); It; ++It) { Light(*It, nullptr); }
		for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It) { Light(nullptr, *It); }
	}
	Foes.Sort([](const FFoe& A, const FFoe& B) { return A.Gap < B.Gap; });
	TArray<uint32> Nearest;
	for (const FFoe& F : Foes) { Nearest.Add(F.Actor->GetUniqueID()); }
	Pool.Tick(Nearest, Dt);
	for (int32 i = 0; i < Lamps.Num(); ++i)
	{
		const FBSMatchLampPool::FLamp& L = Pool.Get()[i];
		Lamps[i]->SetVisibility(L.Level > 0.f);
		const FFoe* F = Foes.FindByPredicate([&L](const FFoe& Foe) { return L.Id != 0 && Foe.Actor->GetUniqueID() == L.Id; });
		if (!F)
		{
			Lamps[i]->SetIntensity(Lamps[i]->Intensity * FMath::Clamp(1.f - 6.f * Dt, 0.f, 1.f)); // mort : la lueur reste sur place et s'éteint
			continue;
		}
		const ABSBossBase* Boss = Cast<ABSBossBase>(F->Actor);
		const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(F->Actor);
		const float Warn = Boss ? Boss->GetWindupAmount() : (Enemy ? Enemy->GetTelegraphAmount() : 0.f);
		const float Big = Boss ? 2.f : 1.f;
		Lamps[i]->SetWorldLocation(F->Actor->GetActorLocation() + FVector(0.f, 0.f, MatchNightFoeZ - 90.f));
		Lamps[i]->SetLightColor(BSVfxDanger::Seen(GlowOf(*F->Actor)));
		Lamps[i]->SetAttenuationRadius(Tuning.EnemyGlowRangeCm * Big);
		Lamps[i]->SetIntensity(Tuning.EnemyGlow(Warn) * CandelaPerEnergy * L.Level * K * Big);
	}
}

void ABSMatchNight::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (!bSettled)
	{
		bSettled = Age >= FadeTime;
		Dim(FMath::SmoothStep(0.f, 1.f, FMath::Clamp(Age / FadeTime, 0.f, 1.f)));
	}
	TickLamps(DeltaSeconds);
}
