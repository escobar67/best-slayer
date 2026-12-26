#include "Presentation/BSDangerZoneDecals.h"

#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Components/DecalComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Presentation/BSPresentationData.h"
#include "Vfx/BSAaaWorld.h"
#include "Vfx/BSAaaZoneDecal.h"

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
	if (!Boss)
	{
		return;
	}
	const float DepthCm = FBSPresentationData::Get().DecalDepthM * 100.f;

	TSet<int32> Alive;
	for (const FBSBossZone& Zone : Boss->Zones)
	{
		Alive.Add(Zone.Id);
		FShown* Item = Shown.Find(Zone.Id);
		if (ZoneMaterial && (!Item || !Item->Decal.IsValid()))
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
			Item = &Shown.Add(Zone.Id, FShown{Decal, Mid});
		}
		FBSAaaZoneMark Mark;
		Mark.Shape = static_cast<int32>(Zone.Shape);
		Mark.Dir = Zone.Direction.GetSafeNormal2D().IsNearlyZero() ? FVector::ForwardVector : Zone.Direction.GetSafeNormal2D();
		Mark.Center = Zone.Center;
		Mark.HalfAcross = Mark.HalfAlong = Zone.SizeA;
		if (Zone.Shape == EBSBossZoneShape::Corridor)
		{
			Mark.Center += Mark.Dir * (Zone.SizeA * 0.5f);
			Mark.HalfAcross = Zone.SizeB * 0.5f;
			Mark.HalfAlong = Zone.SizeA * 0.5f;
		}
		else if (Zone.Shape == EBSBossZoneShape::Sweep)
		{
			Mark.Center += Mark.Dir * (Zone.SizeA * 0.5f);
			Mark.HalfAcross = Zone.SizeB * 0.5f;
			Mark.HalfAlong = (Zone.SizeA + Zone.SizeB) * 0.5f;
		}
		else if (Zone.Shape == EBSBossZoneShape::Annulus)
		{
			Mark.HalfAcross = Mark.HalfAlong = Zone.SizeB;
			Mark.InnerCm = Zone.SizeA;
		}
		Mark.Color = Zone.Color;
		Mark.Progress = Zone.Progress;
		Mark.Seed = Zone.EdgeSeed;
		if (UDecalComponent* Decal = Item ? Item->Decal.Get() : nullptr) // sans matière, les dalles montrent quand même la zone
		{
			BSAaaZoneDecal::Apply(*Decal, Item->Material.Get(), Mark, DepthCm * 0.5f, GetWorld()->GetTimeSeconds());
		}
		ABSAaaWorld::FeedZone(Boss, Zone.Id, Mark); // boss caché ou non : son coup tombera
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
