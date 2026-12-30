#include "Arena/BSArenaStage.h"

#include "Arena/BSArenaActor.h"
#include "Arena/Cour/BSCourArenaActor.h"
#include "Arena/Radome/BSRadomeArenaActor.h"
#include "BestSlayer.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Presentation/BSCharacterRimActor.h"
#include "Presentation/BSPresentationData.h"

namespace
{
	const TCHAR* const StageDoorTag = TEXT("PorteBoss");
	const TCHAR* const StageFonderie = TEXT("fonderie");
	const TCHAR* const StageRadome = TEXT("radome");
	const TCHAR* const StageCour = TEXT("cour");
	const TCHAR* const StageCourJour = TEXT("cour_jour");
	const TCHAR* const StageAstres = TEXT("astres_morts");

	AActor* SpawnStageArena(UWorld& World, const FString& MapId, int32 MatchSeed)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (MapId == StageRadome)
		{
			return World.SpawnActor<ABSRadomeArenaActor>(ABSRadomeArenaActor::StaticClass(), FTransform::Identity, Params);
		}
		if (MapId == StageCour || MapId == StageCourJour || MapId == StageAstres)
		{
			// carte et graine connues avant la construction : un seul décor bâti
			ABSCourArenaActor* Court = World.SpawnActorDeferred<ABSCourArenaActor>(ABSCourArenaActor::StaticClass(), FTransform::Identity, nullptr,
				nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (Court)
			{
				Court->MapId = FName(*MapId);
				Court->MatchSeed = MatchSeed;
				Court->FinishSpawning(FTransform::Identity);
			}
			return Court;
		}
		return World.SpawnActor<ABSArenaActor>(ABSArenaActor::StaticClass(), FTransform::Identity, Params);
	}

	AActor* FindStageDoor(UWorld& World)
	{
		for (TActorIterator<AActor> It(&World); It; ++It)
		{
			if (It->ActorHasTag(StageDoorTag))
			{
				return *It;
			}
		}
		return nullptr;
	}
}

const TArray<FString>& BSArenaStage::Known()
{
	static const TArray<FString> Ids = {FString(StageCour), FString(StageCourJour), FString(StageRadome), FString(StageFonderie)};
	return Ids;
}

bool BSArenaStage::CanBuild(const FString& MapId)
{
	return Known().Contains(MapId) || MapId == StageAstres;
}

FString BSArenaStage::LevelOf(const FString& MapId)
{
	if (MapId == StageFonderie) { return FString(TEXT("/Game/BestSlayer/Maps/L_Fonderie")); }
	if (MapId == StageRadome) { return FString(TEXT("/Game/BestSlayer/Maps/L_Radome")); }
	if (MapId == StageCour) { return FString(TEXT("/Game/BestSlayer/Maps/L_Cour")); }
	if (MapId == StageCourJour) { return FString(TEXT("/Game/BestSlayer/Maps/L_CourJour")); }
	if (MapId == StageAstres) { return FString(TEXT("/Game/BestSlayer/Maps/L_AstresMorts")); }
	return FString();
}

bool BSArenaStage::Describe(AActor* Actor, FBSArenaStage& Out)
{
	float FillLux = -1.f, KeyLux = 0.f;
	if (const ABSArenaActor* Forge = Cast<ABSArenaActor>(Actor))
	{
		Out.MapId = Forge->MapId.ToString();
		Out.HeroStart = Forge->GetHeroStart();
		Out.BossDoor = Forge->GetBossDoor();
		FillLux = Forge->GetCharacterFillLux();
		KeyLux = Forge->GetCharacterKeyLux();
	}
	else if (const ABSRadomeArenaActor* Dome = Cast<ABSRadomeArenaActor>(Actor))
	{
		Out.MapId = StageRadome;
		Out.HeroStart = Dome->GetHeroStart();
		Out.BossDoor = Dome->GetBossDoor();
	}
	else if (const ABSCourArenaActor* Court = Cast<ABSCourArenaActor>(Actor))
	{
		Out.MapId = Court->MapId.ToString();
		Out.HeroStart = Court->GetHeroStart();
		Out.BossDoor = Court->GetBossDoor();
		Out.BossExitM = Court->GetBossExitM();
		FillLux = Court->GetCharacterFillLux();
		Out.PlayHalfM = Court->GetLayout().IsObservatory() ? Court->GetPlayHalfCm() / 100.f : 0.f; // la Cour garde son bord de 30 m
		Out.ViewHalfM = Court->GetPlayHalfCm() / 100.f;
	}
	else
	{
		return false;
	}
	Out.Actor = Actor;
	Out.CharacterFillLux = FillLux;
	Out.CharacterKeyLux = KeyLux;
	Out.Center = Actor->GetActorLocation();
	Out.Center.Z = Out.HeroStart.GetLocation().Z;
	return true;
}

FBSArenaStage BSArenaStage::FindOrSpawn(UWorld& World, const FString& WantedMap, int32 MatchSeed)
{
	FString Wanted = WantedMap;
	if (!Wanted.IsEmpty() && !CanBuild(Wanted))
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Arène « %s » pas encore dans Unreal : celle du niveau est gardée"), *Wanted);
		Wanted.Reset();
	}
	FBSArenaStage Stage;
	for (TActorIterator<AActor> It(&World); It; ++It)
	{
		if (Describe(*It, Stage))
		{
			break;
		}
	}
	if (Stage.IsValid() && (Wanted.IsEmpty() || Wanted == Stage.MapId))
	{
		if (ABSCourArenaActor* Court = Cast<ABSCourArenaActor>(Stage.Actor.Get()))
		{
			Court->SetMatchSeed(MatchSeed);
			Describe(Court, Stage);   // le relief a pu changer sous les points de jeu
		}
		return Stage;
	}
	if (Stage.IsValid())
	{
		// Le repère de la porte appartient à l'arène retirée
		if (AActor* Door = FindStageDoor(World))
		{
			Door->Destroy();
		}
		Stage.Actor->Destroy();
		Stage = FBSArenaStage();
	}
	const FString MapId = Wanted.IsEmpty() ? FString(StageFonderie) : Wanted;
	UE_LOG(LogBestSlayer, Log, TEXT("Arène « %s » posée à l'origine du niveau"), *MapId);
	Describe(SpawnStageArena(World, MapId, MatchSeed), Stage);
	return Stage;
}

AActor* BSArenaStage::FindOrSpawnBossDoor(UWorld& World, const FBSArenaStage& Stage)
{
	if (AActor* Placed = FindStageDoor(World))
	{
		return Placed;
	}
	if (!Stage.IsValid())
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATargetPoint* Door = World.SpawnActor<ATargetPoint>(ATargetPoint::StaticClass(), Stage.BossDoor, Params);
	if (Door)
	{
		Door->Tags.Add(StageDoorTag);
	}
	return Door;
}

void BSArenaStage::SpawnCharacterFill(UWorld& World, const FBSArenaStage& Stage)
{
	const bool bRim = Stage.IsValid() && ABSCharacterRim::Raise(World, Stage.MapId);
	const FBSPresentationData& P = FBSPresentationData::Get();
	const float FillLux = Stage.ResolveCharacterFillLux(P.CharacterFillLux);
	// Première lumière directionnelle de l'arène : la lune de La Fonderie, le soleil du Radôme
	UDirectionalLightComponent* Star = Stage.IsValid() ? Stage.Actor->FindComponentByClass<UDirectionalLightComponent>() : nullptr;
	if (!Star || (!bRim && FillLux <= 0.f && Stage.CharacterKeyLux <= 0.f))
	{
		return;
	}
	// Une seule lumière directionnelle sert au brouillard et aux translucides : l'astre (sinon message du moteur à l'écran)
	Star->ForwardShadingPriority = 1;
	Star->MarkRenderStateDirty();
	if (bRim)
	{
		return; // le contour qui suit la caméra remplace l'appoint fixe
	}
	// Contre-lumière à l'opposé de l'astre, puis appoint dans son sens : dos à l'astre, la caméra voyait des ennemis éteints
	const auto Spawn = [&World, &P](float Yaw, float Lux)
	{
		if (Lux <= 0.f)
		{
			return;
		}
		const FTransform At(FRotator(P.CharacterFillPitchDeg, Yaw, 0.f));
		ADirectionalLight* Fill = World.SpawnActorDeferred<ADirectionalLight>(ADirectionalLight::StaticClass(), At);
		if (!Fill)
		{
			return;
		}
		if (UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(Fill->GetLightComponent()))
		{
			L->SetMobility(EComponentMobility::Movable);
			L->SetAtmosphereSunLight(false); // l'astre de l'arène reste le seul du ciel
			L->SetCastShadows(false);
			L->SetVolumetricScatteringIntensity(0.f);
			L->SetIndirectLightingIntensity(0.f);
			L->SetLightingChannels(false, true, false);
			L->SetIntensity(Lux);
			L->SetLightColor(FLinearColor(FColor::FromHex(P.CharacterFillColor)), true);
		}
		Fill->FinishSpawning(At);
	};
	const float StarYaw = Star->GetComponentRotation().Yaw;
	Spawn(StarYaw + 180.f, FillLux);
	Spawn(StarYaw, Stage.CharacterKeyLux);
}
