#include "Presentation/BSShaderWarmup.h"

#include "BestSlayer.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DecalComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Presentation/BSPresentationData.h"
#include "ProceduralMeshComponent.h"

namespace BSShaderWarmupDetail
{
	/** Carré unitaire visible des deux côtés, face à la caméra (plan Y-Z), couleurs pleines. */
	void BuildQuad(UProceduralMeshComponent& Mesh)
	{
		const TArray<FVector> Vertices = {FVector(0.0, -0.5, -0.5), FVector(0.0, 0.5, -0.5), FVector(0.0, 0.5, 0.5), FVector(0.0, -0.5, 0.5)};
		const TArray<int32> Triangles = {0, 1, 2, 0, 2, 3, 2, 1, 0, 3, 2, 0};
		TArray<FVector> Normals;
		Normals.Init(FVector(-1.0, 0.0, 0.0), 4);
		const TArray<FVector2D> UV = {FVector2D(0.0, 1.0), FVector2D(1.0, 1.0), FVector2D(1.0, 0.0), FVector2D(0.0, 0.0)};
		TArray<FColor> Colors;
		Colors.Init(FColor::White, 4);
		const TArray<FProcMeshTangent> NoTangents;
		Mesh.CreateMeshSection(0, Vertices, Triangles, Normals, UV, Colors, NoTangents, false);
	}
}

ABSShaderWarmup::ABSShaderWarmup()
{
	PrimaryActorTick.bCanEverTick = true;
	// Après la caméra : les poses sont dans son champ à l'image même
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	// L'accueil met la partie en pause : la préparation continue derrière lui
	PrimaryActorTick.bTickEvenWhenPaused = true;
	Anchor = CreateDefaultSubobject<USceneComponent>(TEXT("Anchor"));
	RootComponent = Anchor;
}

UMaterialInterface* ABSShaderWarmup::Keep(const FString& Path)
{
	UMaterialInterface* Material = Path.IsEmpty() ? nullptr : LoadObject<UMaterialInterface>(nullptr, *Path);
	if (Material)
	{
		Kept.AddUnique(Material);
	}
	else
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Préparation des matières : %s absente (scripts setup_*_materials.py)"), *Path);
	}
	return Material;
}

void ABSShaderWarmup::Pose(USceneComponent* Item, float Scale)
{
	Item->SetupAttachment(Anchor);
	Item->SetRelativeScale3D(FVector(Scale));
	Item->RegisterComponent();
	Poses.Add(Item);
}

void ABSShaderWarmup::BeginPlay()
{
	Super::BeginPlay();
	const FBSWarmupList& List = FBSPresentationData::Get().Warmup;
	if (GetNetMode() == NM_DedicatedServer || List.SeenS <= 0.f)
	{
		SetActorTickEnabled(false);
		return;
	}
	for (const FString& Path : List.Decals)
	{
		if (UMaterialInterface* Material = Keep(Path))
		{
			UDecalComponent* Decal = NewObject<UDecalComponent>(this);
			Decal->DecalSize = FVector(1.0, 1.0, 1.0);
			Decal->SetDecalMaterial(Material);
			Decal->SetFadeScreenSize(0.f);
			Pose(Decal, List.SizeCm);
		}
	}
	for (const FString& Path : List.Surfaces)
	{
		if (UMaterialInterface* Material = Keep(Path))
		{
			UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this);
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->SetCanEverAffectNavigation(false);
			BSShaderWarmupDetail::BuildQuad(*Mesh);
			Mesh->SetMaterial(0, Material);
			Pose(Mesh, List.SizeCm);
		}
	}
	if (List.Screens.Num() > 0)
	{
		UPostProcessComponent* Lens = NewObject<UPostProcessComponent>(this);
		Lens->bUnbound = true;
		Lens->Priority = -10.f;   // sous les vraies vues : un effet lancé tout de suite garde ses réglages
		for (const FString& Path : List.Screens)
		{
			if (UMaterialInterface* Material = Keep(Path))
			{
				Lens->Settings.AddBlendable(Material, 1.f);
			}
		}
		Pose(Lens, 1.f);
	}
	// Un même shader est compilé à part pour un corps animé : chaque matière va sur un vrai modèle du jeu
	for (const FName ModelId : List.SkinnedModels)
	{
		const FBSModelEntry* Model = FBSPresentationData::Get().FindModel(ModelId);
		USkeletalMesh* Asset = Model ? LoadObject<USkeletalMesh>(nullptr, *Model->MeshObjectPath()) : nullptr;
		if (!Asset)
		{
			UE_LOG(LogBestSlayer, Warning, TEXT("Préparation des matières : modèle %s absent"), *ModelId.ToString());
			continue;
		}
		for (int32 I = 0; I < List.Overlays.Num() + List.Skins.Num(); ++I)
		{
			const bool bOverlay = I < List.Overlays.Num();
			UMaterialInterface* Material = Keep(bOverlay ? List.Overlays[I] : List.Skins[I - List.Overlays.Num()]);
			if (!Material)
			{
				continue;
			}
			USkeletalMeshComponent* Body = NewObject<USkeletalMeshComponent>(this);
			Body->SetSkeletalMeshAsset(Asset);
			Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Body->SetCanEverAffectNavigation(false);
			if (bOverlay)
			{
				Body->SetOverlayMaterial(Material);
			}
			else
			{
				for (int32 Slot = 0; Slot < Body->GetNumMaterials(); ++Slot)
				{
					Body->SetMaterial(Slot, Material);
				}
			}
			// Un modèle fait quelques mètres : réduit d'autant, il reste sous le pixel
			Pose(Body, List.SizeCm / FMath::Max(Model->HeightM * 100.f, 1.f));
		}
	}
	Follow();
}

void ABSShaderWarmup::Follow()
{
	const APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!Player || !Player->PlayerCameraManager)
	{
		return;
	}
	const FRotator Look = Player->PlayerCameraManager->GetCameraRotation();
	const FVector Eye = Player->PlayerCameraManager->GetCameraLocation();
	SetActorLocationAndRotation(Eye + Look.Vector() * FBSPresentationData::Get().Warmup.DistanceCm, Look);
	++SeenFrames;
}

void ABSShaderWarmup::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const FBSWarmupList& List = FBSPresentationData::Get().Warmup;
	const int32 Before = SeenFrames;
	Follow();
	SeenS += SeenFrames > Before ? DeltaSeconds : 0.f;
	// Les deux à la fois : une seule longue image de chargement ne suffit pas à tout dessiner
	if (SeenS < List.SeenS || SeenFrames < List.SeenFrames)
	{
		return;
	}
	for (USceneComponent* Item : Poses)
	{
		if (IsValid(Item))
		{
			Item->DestroyComponent();
		}
	}
	Poses.Reset();
	SetActorTickEnabled(false);
	UE_LOG(LogBestSlayer, Log, TEXT("Préparation des matières : %d prêtes"), Kept.Num());
}
