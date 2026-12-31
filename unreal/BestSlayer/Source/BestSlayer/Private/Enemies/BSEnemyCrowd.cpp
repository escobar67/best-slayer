#include "Enemies/BSEnemyCrowd.h"

#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/BSQualityLevel.h"
#include "Data/BSGamePaths.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSSeparation.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Enemies/Elites/BSEliteComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Presentation/BSDissolveSkin.h"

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
	FBSFlatJson Light;
	if (BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/contour_personnages.json")), Light, Errors)) { Rank.Load(Light); }
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("Ennemis lointains : %s"), *Error); }
	for (TActorIterator<ABSEnemyBase> It(&InWorld); It; ++It) { Enter(**It); }
	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UBSEnemyCrowd::HandleSpawned));
}

void UBSEnemyCrowd::Deinitialize()
{
	if (UWorld* World = GetWorld()) { World->RemoveOnActorSpawnedHandler(SpawnHandle); }
	// Un corps effacé à cet instant tient ses matières : sans ceci, elles gardaient tout l'ancien niveau en mémoire
	for (FMember& Member : Members) { DropVeil(Member); }
	Members.Empty();
	Ids.Empty();
	Bosses.Empty();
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
	Far.Reach = BSQualityLevel::FoeReach();   // le joueur peut changer de qualité en pleine partie
	for (auto It = Ids.CreateIterator(); It; ++It)
	{
		const int32 Id = It->Value;
		ABSEnemyBase* Enemy = Members[Id].Body.Get();
		if (Enemy == nullptr)
		{
			Grid.Remove(Id);
			DropVeil(Members[Id]);
			Members[Id] = FMember();
			It.RemoveCurrent();
			continue;
		}
		if (Camera != nullptr) { ShowFar(Members[Id], *Enemy, Camera->GetCameraLocation(), Camera->GetFOVAngle()); }
	}
	if (Camera != nullptr && Rank.IsOn() && GetWorld()->GetNetMode() != NM_DedicatedServer)
	{
		ShowRanks(Camera->GetCameraLocation(), Camera->GetCameraRotation().Vector(), Camera->GetFOVAngle(), DeltaTime);
	}
}

void UBSEnemyCrowd::ShowRanks(const FVector& Eye, const FVector& Ahead, float FovDeg, float DeltaTime)
{
	TArray<FBSCrowdFoe> Foes;
	TArray<int32> Owners;
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = Player != nullptr ? Player->GetPawn() : nullptr;
	const FVector Hero = Pawn != nullptr ? Pawn->GetActorLocation() : Eye;
	for (const auto& Pair : Ids)
	{
		FMember& Member = Members[Pair.Value];
		const ABSEnemyBase* Enemy = Member.Body.Get();
		if (Enemy == nullptr) { continue; }
		if (Enemy->IsDead())
		{
			// Il meurt plein et dans sa matière : la dissolution découpe un corps entier
			if (Member.SentVeil > 0.f) { Send(*Member.Body.Get(), FBSCrowdRank::VeilSlot, Member.SentVeil = 0.f); }
			DropVeil(Member);
			continue;
		}
		const EBSEnemyPhase Phase = Enemy->GetPhase();
		const bool bStrikes = Phase == EBSEnemyPhase::Windup || Phase == EBSEnemyPhase::Active;
		Member.ReadyLeftS = bStrikes ? Rank.HoldS : FMath::Max(Member.ReadyLeftS - DeltaTime, 0.f);
		const float Life = Enemy->GetHealth();
		Member.StruckAgoS = Member.Health >= 0.f && Life < Member.Health ? 0.f : Member.StruckAgoS + DeltaTime;
		Member.Health = Life;
		FBSCrowdFoe Foe;
		Foe.Id = Pair.Value;
		Foe.HeightCm = FMath::Max(2.f * Enemy->GetSimpleCollisionHalfHeight(), Enemy->GetModelTopCm() * static_cast<float>(Enemy->GetActorScale3D().Z));
		Foe.At = Enemy->GetFeet() + FVector(0.0, 0.0, 0.5 * Foe.HeightCm);
		Foe.Wide = Rank.WideOf(Enemy->EnemyId);
		Foe.bElite = Enemy->IsElite();
		Foe.bReady = Member.ReadyLeftS > 0.f;
		Foe.bFought = Member.StruckAgoS < Rank.VeilStruckS;
		Foe.bNear = FVector::Dist2D(Hero, Enemy->GetActorLocation()) < Rank.VeilNearCm;
		Foes.Add(Foe);
		Owners.Add(Pair.Value);
	}
	const float Spaced = Rank.Force(Foes.Num());
	for (TActorIterator<ABSBossBase> It(GetWorld()); It; ++It)
	{
		LightBoss(**It, It->IsDead() ? 0.f : Spaced, DeltaTime);
		if (It->IsDead()) { continue; }
		FBSCrowdFoe Foe;
		Foe.At = It->GetActorLocation();
		Foe.HeightCm = 2.f * It->GetSimpleCollisionHalfHeight();
		Foe.Wide = Rank.WideOf(It->BossId);
		Foe.bBoss = true;
		Foes.Add(Foe);
	}
	TArray<float> Wanted;
	Rank.Aim(Foes, Eye, Ahead, FMath::Tan(FMath::DegreesToRadians(51.f)) / FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(FovDeg, 5.f, 170.f) * 0.5f)), Wanted);
	Lift = FMath::FInterpConstantTo(Lift, Rank.Force(Foes.Num()), DeltaTime, 1.f / FMath::Max(Rank.FallS, 0.01f));
	const float Covered = Rank.CoveredBy(Foes, Eye, Ahead);
	for (int32 I = 0; I < Owners.Num(); ++I)
	{
		FMember& Member = Members[Owners[I]];
		ABSEnemyBase& Enemy = *Member.Body.Get();
		Wanted[I] = Rank.VeiledRank(Wanted[I], Member.Veil, Foes[I].bReady || Foes[I].bNear);
		Member.Rank = Rank.Ease(Member.Rank, Wanted[I], DeltaTime);
		// Un cinquantième de cran ne se voit pas : la foule immobile n'envoie rien à la carte graphique
		if (FMath::Abs(Member.Rank - Member.SentRank) >= 0.02f || (Member.Rank != Member.SentRank && Member.Rank == Wanted[I]))
		{
			Member.SentRank = Member.Rank;
			Send(Enemy, FBSCrowdRank::RankSlot, Member.Rank);
		}
		if (FMath::Abs(Lift - Member.SentLift) >= 0.02f)
		{
			Member.SentLift = Lift;
			Send(Enemy, FBSCrowdRank::LiftSlot, Lift);
		}
		if (Foes[I].bElite) { SendTrophy(Member, Enemy, Rank.TrophyLight(Enemy.EnemyId, Member.Rank, Lift)); }
		FBSCrowdWindow Window = Member.Window;
		Rank.StepVeil(Member.Veil, Rank.Hides(Foes[I], Foes, Eye, Ahead, &Window, Covered), Foes[I], DeltaTime);
		if (Member.Veil.Shown > 0.f) { SendWindow(Member, Enemy, Window); }
		if (Member.Veil.Shown != Member.SentVeil)
		{
			if (!Member.Worn.IsLent()) { WearVeil(Member, Enemy); }
			Member.SentVeil = Member.Veil.Shown;
			Send(Enemy, FBSCrowdRank::VeilSlot, Member.SentVeil);
			if (Member.SentVeil <= 0.f) { DropVeil(Member); }
		}
	}
}

void UBSEnemyCrowd::Send(ABSEnemyBase& Enemy, int32 Slot, float Value)
{
	if (USkeletalMeshComponent* Mesh = Enemy.GetMesh()) { Mesh->SetCustomPrimitiveDataFloat(Slot, Value); }
	if (!Enemy.IsElite()) { return; }
	Enemy.ForEachComponent<UMeshComponent>(false, [Slot, Value](UMeshComponent* Part)
	{
		if (Part->ComponentHasTag(UBSEliteComponent::TrophyTag)) { Part->SetCustomPrimitiveDataFloat(Slot, Value); }
	});
}

void UBSEnemyCrowd::SendTrophy(FMember& Member, ABSEnemyBase& Enemy, float Light)
{
	// Pendant l'effacement il porte une matière prêtée, déjà assombrie par le rang : on attend qu'elle soit rendue
	if (Member.Worn.IsLent() || FMath::Abs(Light - Member.SentTrophy) < (Light >= 1.f ? 1.0e-4f : 0.02f)) { return; }
	Enemy.ForEachComponent<UMeshComponent>(false, [&Member, Light](UMeshComponent* Part)
	{
		if (!Part->ComponentHasTag(UBSEliteComponent::TrophyTag)) { return; }
		for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
		{
			UMaterialInstanceDynamic* Skin = Part->GetMaterial(Slot) != nullptr ? Part->CreateDynamicMaterialInstance(Slot) : nullptr;
			if (Skin != nullptr) { Skin->SetScalarParameterValue(TEXT("Brightness"), Light); }
		}
		Member.SentTrophy = Light;
	});
}

void UBSEnemyCrowd::SendWindow(FMember& Member, ABSEnemyBase& Enemy, const FBSCrowdWindow& Now)
{
	const float Next[] = {Now.X, Now.Y, Now.HalfWide, Now.HalfTall}, Last[] = {Member.Window.X, Member.Window.Y, Member.Window.HalfWide, Member.Window.HalfTall};
	for (int32 I = 0; I < 4; ++I)
	{
		// Un millième de champ : moins d'un pixel
		if (FMath::Abs(Next[I] - Last[I]) < 0.001f && Member.SentVeil > 0.f) { continue; }
		Send(Enemy, FBSCrowdRank::WindowSlot + I, Next[I]);
		(I == 0 ? Member.Window.X : I == 1 ? Member.Window.Y : I == 2 ? Member.Window.HalfWide : Member.Window.HalfTall) = Next[I];
	}
}

void UBSEnemyCrowd::WearVeil(FMember& Member, ABSEnemyBase& Enemy)
{
	UMaterialInterface* Cut = FBSDissolveSkin::SharedMaterial();
	if (Cut == nullptr) { return; }
	const USkeletalMeshComponent* Body = Enemy.GetMesh();
	Enemy.ForEachComponent<UMeshComponent>(false, [&Member, Cut, Body](UMeshComponent* Part)
	{
		if (Part != Body && !Part->ComponentHasTag(UBSEliteComponent::TrophyTag)) { return; }
		for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
		{
			UMaterialInterface* Own = Part->GetMaterial(Slot);
			if (UMaterialInstanceDynamic* Skin = Own != nullptr ? UMaterialInstanceDynamic::Create(Cut, Part) : nullptr)
			{
				Skin->K2_CopyMaterialInstanceParameters(Own);
				Member.Worn.Lend(Part, Slot, TStrongObjectPtr<UMaterialInterface>(Own), static_cast<UMaterialInterface*>(Skin));
				Part->SetMaterial(Slot, Skin);
			}
		}
	});
}

void UBSEnemyCrowd::DropVeil(FMember& Member)
{
	Member.Worn.GiveBack(
		[](const TWeakObjectPtr<UMeshComponent>& Mesh, int32 Slot) -> const void* { return Mesh.IsValid() ? Mesh->GetMaterial(Slot) : nullptr; },
		[](const TWeakObjectPtr<UMeshComponent>& Mesh, int32 Slot, const TStrongObjectPtr<UMaterialInterface>& Own) { Mesh->SetMaterial(Slot, Own.Get()); });
}

void UBSEnemyCrowd::LightBoss(ABSBossBase& Boss, float Wanted, float DeltaTime)
{
	USkeletalMeshComponent* Mesh = Boss.GetMesh();
	const float Gain = Rank.BossGainOf(Boss.BossId);
	if (Gain <= 1.f || Mesh == nullptr) { return; }
	FLitBoss* Lit = Bosses.FindByPredicate([&Boss](const FLitBoss& One) { return One.Body.Get() == &Boss; });
	if (Lit == nullptr)
	{
		if (Wanted <= 0.f) { return; }
		Bosses.RemoveAll([](const FLitBoss& One) { return !One.Body.IsValid(); });
		Lit = &Bosses.AddDefaulted_GetRef();
		Lit->Body = &Boss;
	}
	Lit->Shown = Rank.Ease(Lit->Shown, Wanted, DeltaTime);
	if (FMath::Abs(Lit->Shown - Lit->Sent) < 0.02f && (Lit->Shown == Lit->Sent || Lit->Shown != Wanted)) { return; }
	Lit->Sent = Lit->Shown;
	for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
	{
		// Rend l'instance déjà en place s'il y en a une (arrivée du Recycleur, impacts)
		UMaterialInstanceDynamic* Skin = Mesh->GetMaterial(Slot) != nullptr ? Mesh->CreateDynamicMaterialInstance(Slot) : nullptr;
		if (Lit->Own.Num() <= Slot) { Lit->Own.Add(Skin != nullptr ? Skin->K2_GetScalarParameterValue(TEXT("Brightness")) : 1.f); }
		if (Skin != nullptr) { Skin->SetScalarParameterValue(TEXT("Brightness"), Lit->Own[Slot] * (1.f + (Gain - 1.f) * Lit->Shown)); }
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
