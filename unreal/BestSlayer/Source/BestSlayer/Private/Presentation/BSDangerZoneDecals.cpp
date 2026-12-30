#include "Presentation/BSDangerZoneDecals.h"

#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Components/DecalComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Presentation/BSPresentationData.h"

UBSDangerZoneDecals::UBSDangerZoneDecals()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UBSDangerZoneDecals::BeginPlay()
{
	Super::BeginPlay();
	const FString& Path = FBSPresentationData::Get().ZoneMaterial;
	ZoneMaterial = Path.IsEmpty() ? nullptr : LoadObject<UMaterialInterface>(nullptr, *Path);
	if (!ZoneMaterial)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("%s : matériau des zones %s absent (unreal/tools/setup_play_materials.py)"),
			*GetNameSafe(GetOwner()), *Path);
		SetComponentTickEnabled(false);
	}
}

void UBSDangerZoneDecals::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (TPair<int32, FShown>& Pair : Shown)
	{
		Release(Pair.Value);
	}
	Shown.Reset();
	Super::EndPlay(EndPlayReason);
}

void UBSDangerZoneDecals::Release(FShown& Item)
{
	if (UDecalComponent* Decal = Item.Decal.Get())
	{
		Decal->DestroyComponent();
	}
	Item = FShown();
}

void UBSDangerZoneDecals::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const ABSBossBase* Boss = Cast<ABSBossBase>(GetOwner());
	if (!Boss || !ZoneMaterial)
	{
		return;
	}
	const float DepthCm = FBSPresentationData::Get().DecalDepthM * 100.f;

	TSet<int32> Alive;
	for (const FBSBossZone& Zone : Boss->Zones)
	{
		Alive.Add(Zone.Id);
		FShown* Item = Shown.Find(Zone.Id);
		if (!Item || !Item->Decal.IsValid())
		{
			// Décalque indépendant du boss (il reste au sol quand le boss bouge) : composant de l'acteur, en repère monde
			UDecalComponent* Decal = NewObject<UDecalComponent>(GetOwner());
			Decal->SetUsingAbsoluteLocation(true);
			Decal->SetUsingAbsoluteRotation(true);
			Decal->SetUsingAbsoluteScale(true);
			Decal->SetFadeScreenSize(0.f);
			Decal->RegisterComponent();
			UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(ZoneMaterial, Decal);
			Decal->SetDecalMaterial(Mid);
			Mid->SetScalarParameterValue(TEXT("Seed"), static_cast<float>(Zone.EdgeSeed % 1000) / 1000.f);
			Mid->SetScalarParameterValue(TEXT("Shape"), static_cast<float>(static_cast<int32>(Zone.Shape)));
			Item = &Shown.Add(Zone.Id, FShown{Decal, Mid});
		}
		UDecalComponent* Decal = Item->Decal.Get();
		UMaterialInstanceDynamic* Mid = Item->Material.Get();

		// Repère du décalque : X projette vers le bas, Z suit la direction de la zone, Y la traverse
		const FVector Dir = Zone.Direction.GetSafeNormal2D().IsNearlyZero() ? FVector::ForwardVector : Zone.Direction.GetSafeNormal2D();
		const float Yaw = Dir.Rotation().Yaw;
		FVector Center = Zone.Center;
		FVector Extent(DepthCm * 0.5f, Zone.SizeA, Zone.SizeA);
		switch (Zone.Shape)
		{
		case EBSBossZoneShape::Corridor:
			Center += Dir * (Zone.SizeA * 0.5f);
			Extent = FVector(DepthCm * 0.5f, Zone.SizeB * 0.5f, Zone.SizeA * 0.5f);
			break;
		case EBSBossZoneShape::Annulus:
			Extent = FVector(DepthCm * 0.5f, Zone.SizeB, Zone.SizeB);
			if (Mid)
			{
				Mid->SetScalarParameterValue(TEXT("Inner"), Zone.SizeB > 0.f ? Zone.SizeA / Zone.SizeB : 0.f);
			}
			break;
		default:
			break;
		}
		if (!Decal->DecalSize.Equals(Extent, 0.5))
		{
			Decal->DecalSize = Extent;
			Decal->MarkRenderStateDirty();
		}
		Decal->SetWorldLocationAndRotation(Center, FRotator(-90.f, Yaw, 0.f));
		if (Mid)
		{
			Mid->SetVectorParameterValue(TEXT("Color"), Zone.Color);
			Mid->SetScalarParameterValue(TEXT("Progress"), Zone.Progress);
		}
	}
	for (auto It = Shown.CreateIterator(); It; ++It)
	{
		if (!Alive.Contains(It.Key()))
		{
			Release(It.Value());
			It.RemoveCurrent();
		}
	}
}
