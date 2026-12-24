#include "Enemies/BSEnemyCrowd.h"

#include "BestSlayer.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/BSGamePaths.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSSeparation.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Common/BSFlatJsonLoader.h"

namespace BSEnemyCrowdDetail
{
	/** Les voisins par le parcours complet : monde sans sous-système, et référence du contrôle au vol. */
	void SenseAll(const ABSEnemyBase& Self, FBSSeparation& Out, double MinDistCm, double Lookahead)
	{
		TArray<FVector> Places;
		for (TActorIterator<ABSEnemyBase> It(Self.GetWorld()); It; ++It)
		{
			if (*It != &Self && !It->IsDead() && It->IsFlying() == Self.IsFlying()) { Places.Add(It->GetActorLocation()); }
		}
		Out.Sense(Self.GetActorLocation(), Places, MinDistCm, Lookahead);
	}
}

void UBSEnemyCrowd::Sense(const ABSEnemyBase& Self, FBSSeparation& Out, double MinDistCm, double Lookahead)
{
	const UWorld* World = Self.GetWorld();
	UBSEnemyCrowd* Crowd = World != nullptr ? World->GetSubsystem<UBSEnemyCrowd>() : nullptr;
	TArray<FVector> Places;
	TArray<int32> Ranks;
	if (Crowd == nullptr || !Crowd->Gather(Self, MinDistCm * FMath::Max(Lookahead, 1.0), Places, Ranks))
	{
		BSEnemyCrowdDetail::SenseAll(Self, Out, MinDistCm, Lookahead);
		return;
	}
	Out.Sense(Self.GetActorLocation(), Places, MinDistCm, Lookahead, &Ranks);
#if !UE_BUILD_SHIPPING
	if (++Crowd->Checks % 100 == 0 && !Crowd->bMissSaid)
	{
		FBSSeparation Whole;
		BSEnemyCrowdDetail::SenseAll(Self, Whole, MinDistCm, Lookahead);
		if (Whole.Aways.Num() != Out.Aways.Num())
		{
			Crowd->bMissSaid = true;
			UE_LOG(LogBestSlayer, Warning, TEXT("Grille des ennemis : %d voisins trouvés au lieu de %d autour de %s"), Out.Aways.Num(), Whole.Aways.Num(), *Self.GetName());
		}
	}
#endif
}

bool UBSEnemyCrowd::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UBSEnemyCrowd::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBSEnemyCrowd, STATGROUP_Tickables);
}

void UBSEnemyCrowd::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	FBSFlatJson Json;
	TArray<FString> Errors;
	if (BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/foule_lointaine.json")), Json, Errors)) { Far.Load(Json); }
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("Ennemis lointains : %s"), *Error); }
	for (TActorIterator<ABSEnemyBase> It(&InWorld); It; ++It) { Enter(**It); }
	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UBSEnemyCrowd::HandleSpawned));
}

void UBSEnemyCrowd::Deinitialize()
{
	if (UWorld* World = GetWorld()) { World->RemoveOnActorSpawnedHandler(SpawnHandle); }
	Super::Deinitialize();
}

void UBSEnemyCrowd::HandleSpawned(AActor* Spawned)
{
	if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Spawned)) { Enter(*Enemy); }
}

int32 UBSEnemyCrowd::Enter(ABSEnemyBase& Enemy)
{
	if (const int32* Known = Ids.Find(&Enemy)) { return *Known; }
	USceneComponent* Root = Enemy.GetRootComponent();
	if (Root == nullptr) { return -1; }
	const int32 Id = Grid.Add(Enemy.GetActorLocation());
	if (Members.Num() <= Id) { Members.SetNum(Id + 1); }
	Members[Id] = FMember();
	Members[Id].Body = &Enemy;
	Ids.Add(&Enemy, Id);
	Root->TransformUpdated.AddUObject(this, &UBSEnemyCrowd::HandleMoved, Id);
	return Id;
}

void UBSEnemyCrowd::HandleMoved(USceneComponent* Component, EUpdateTransformFlags /*Flags*/, ETeleportType /*Teleport*/, int32 Id)
{
	// La place a pu être rendue puis reprise : seul son occupant la déplace
	const ABSEnemyBase* Enemy = Members.IsValidIndex(Id) ? Members[Id].Body.Get() : nullptr;
	if (Enemy != nullptr && Component != nullptr && Component->GetOwner() == Enemy) { Grid.Move(Id, Component->GetComponentLocation()); }
}

bool UBSEnemyCrowd::Gather(const ABSEnemyBase& Self, double RadiusCm, TArray<FVector>& OutPlaces, TArray<int32>& OutRanks)
{
	const int32* Mine = Ids.Find(&Self);
	if (Mine == nullptr) { return false; }
	const bool bFlying = Self.IsFlying();
	const auto Counts = [this, bFlying](int32 Id)
	{
		const ABSEnemyBase* Other = Members[Id].Body.Get();
		return Other != nullptr && !Other->IsDead() && Other->IsFlying() == bFlying;
	};
	const FVector Here = Self.GetActorLocation();
	TArray<int32> Near;
	Grid.Around(*Mine, Here, RadiusCm, Near);
	for (const int32 Id : Near)
	{
		if (!Counts(Id)) { continue; }
		const FVector There = Members[Id].Body->GetActorLocation();
		OutPlaces.Add(There);
		OutRanks.Add(FBSSeparation::IsSameSpot(Here, There) ? Grid.RankOf(Id, *Mine, Counts) : 0);
	}
	return true;
}

void UBSEnemyCrowd::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const APlayerCameraManager* Camera = Player != nullptr ? Player->PlayerCameraManager.Get() : nullptr;
	for (auto It = Ids.CreateIterator(); It; ++It)
	{
		const int32 Id = It->Value;
		ABSEnemyBase* Enemy = Members[Id].Body.Get();
		if (Enemy == nullptr)
		{
			Grid.Remove(Id);
			Members[Id] = FMember();
			It.RemoveCurrent();
			continue;
		}
		if (Camera != nullptr) { ShowFar(Members[Id], *Enemy, Camera->GetCameraLocation(), Camera->GetFOVAngle()); }
	}
}

void UBSEnemyCrowd::ShowFar(FMember& Member, ABSEnemyBase& Enemy, const FVector& Eye, float FovDeg) const
{
	USkeletalMeshComponent* Mesh = Enemy.GetMesh();
	if (Mesh == nullptr || Mesh->GetSkeletalMeshAsset() == nullptr) { return; }
	const float Seen = FBSFarCrowd::SeenM(FVector::Dist(Eye, Enemy.GetActorLocation()), FovDeg);
	const EBSEnemyPhase Phase = Enemy.GetPhase();
	const int32 Level = Far.LevelOf(Seen, Member.Level, Mesh->GetNumLODs());
	if (Level != Member.Level)
	{
		// Le niveau est imposé même de près : la règle par défaut d'Unreal réduisait ces modèles dès 3 à 5 m (R23)
		Member.Level = Level;
		Mesh->SetForcedLOD(Level + 1);
	}
	const bool bSpaced = Far.IsSpaced(Seen, Member.bSpaced, Phase != EBSEnemyPhase::Move && Phase != EBSEnemyPhase::Spawn);
	if (bSpaced != Member.bSpaced)
	{
		Member.bSpaced = bSpaced;
		Mesh->bEnableUpdateRateOptimizations = bSpaced;
	}
}
