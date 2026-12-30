#include "Presentation/BSBladePresenter.h"

#include "BestSlayer.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Presentation/BSModelPresenter.h"
#include "Presentation/BSPresentationData.h"
#include "Vfx/BSVfxRecipes.h"
#include "Vfx/BSVfxWorld.h"

void UBSBladePresenter::Start(UBSModelPresenter& InPresenter)
{
	Presenter = &InPresenter;
	const AActor* Body = InPresenter.GetOwner();
	Combat = Body ? Body->FindComponentByClass<UBSHeroCombatComponent>() : nullptr;
	const FBSPresentationData& P = FBSPresentationData::Get();
	const FBSModelEntry* Model = P.FindModel(InPresenter.ModelId);
	const FName* PropId = Model ? Model->Props.Find(TEXT("lames")) : nullptr;
	const FBSModelEntry* Prop = PropId ? P.FindModel(*PropId) : nullptr;
	if (!Combat.IsValid() || !Prop || Prop->Parts.Num() == 0)
	{
		return;
	}
	MeshPath = Prop->PartObjectPath(Prop->Parts[0]);
	MeshScale = Prop->Scale;
	const UStaticMeshComponent* First = AddBlade();
	if (!First)
	{
		return; // pas encore importé : la croix d'énergie la remplace
	}
	const FVector Extent = FVector(First->GetStaticMesh()->GetBounds().BoxExtent);
	ThinAxis = Extent.X <= Extent.Y && Extent.X <= Extent.Z ? FVector::ForwardVector
		: (Extent.Y <= Extent.Z ? FVector::RightVector : FVector::UpVector);
	if (const USkeletalMeshComponent* Mesh = BodyMesh())
	{
		const TArray<FName> SlotNames = Mesh->GetMaterialSlotNames();
		for (int32 I = 0; I < SlotNames.Num(); ++I)
		{
			// « M20F_ARMES » : matière de la croix dans le GLB du Fantassin (maillage « Lames »)
			if (const FString Slot = SlotNames[I].ToString(); Slot.Contains(TEXT("lames")) || Slot.Contains(TEXT("ARMES")))
			{
				BackSlots.Add(I);
			}
		}
	}
	if (BackSlots.Num() == 0)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("%s : aucune matière « lames », la croix reste dans le dos pendant le lancer"), *GetNameSafe(Body));
	}
}

void UBSBladePresenter::Stop()
{
	ShowBack(true);
	for (UStaticMeshComponent* Blade : Blades)
	{
		if (IsValid(Blade))
		{
			Blade->DestroyComponent();
		}
	}
	Blades.Reset();
	Combat.Reset();
}

USkeletalMeshComponent* UBSBladePresenter::BodyMesh() const
{
	const ACharacter* Body = Presenter.IsValid() ? Cast<ACharacter>(Presenter->GetOwner()) : nullptr;
	return Body ? Body->GetMesh() : nullptr;
}

UStaticMeshComponent* UBSBladePresenter::AddBlade()
{
	AActor* Body = Presenter.IsValid() ? Presenter->GetOwner() : nullptr;
	UStaticMesh* Asset = LoadObject<UStaticMesh>(nullptr, *MeshPath);
	if (!Body || !Asset)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Accessoire %s non importé (unreal/tools/import_models.py)"), *MeshPath);
		return nullptr;
	}
	UStaticMeshComponent* Blade = NewObject<UStaticMeshComponent>(Body);
	Blade->SetMobility(EComponentMobility::Movable);
	Blade->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Blade->SetCanEverAffectNavigation(false);
	Blade->SetReceivesDecals(false);
	Blade->SetLightingChannels(true, true, false);
	Blade->SetStaticMesh(Asset);
	Blade->SetupAttachment(Body->GetRootComponent());
	Blade->SetUsingAbsoluteLocation(true);
	Blade->SetUsingAbsoluteRotation(true);
	Blade->SetUsingAbsoluteScale(true);
	Blade->SetVisibility(false);
	Blade->RegisterComponent();
	Blades.Add(Blade);
	return Blade;
}

void UBSBladePresenter::ShowBack(bool bShow)
{
	USkeletalMeshComponent* Mesh = BodyMesh();
	if (!Mesh || bBackHidden != bShow)
	{
		return; // déjà dans cet état
	}
	bBackHidden = !bShow;
	for (const int32 Slot : BackSlots)
	{
		for (int32 Lod = 0; Lod < Mesh->GetNumLODs(); ++Lod)
		{
			Mesh->ShowMaterialSection(Slot, Slot, bShow, Lod);
		}
	}
}

void UBSBladePresenter::Advance()
{
	const UBSHeroCombatComponent* Hero = Combat.Get();
	if (!Hero || Blades.Num() == 0)
	{
		return;
	}
	ShowBack(!Hero->GetKit().HasBladeOut());
	TArray<FBSBladeView> Views;
	Hero->GetBladeViews(Views);
	Views.RemoveAll([](const FBSBladeView& View) { return View.bEnergy; });
	while (Blades.Num() < Views.Num() && AddBlade())
	{
	}
	const ABSVfxWorld* Vfx = ABSVfxWorld::Find(Hero);
	const float NowS = static_cast<float>(Hero->GetWorld()->GetTimeSeconds());
	for (int32 I = 0; I < Blades.Num(); ++I)
	{
		UStaticMeshComponent* Blade = Blades[I];
		Blade->SetVisibility(Views.IsValidIndex(I));
		if (!Views.IsValidIndex(I))
		{
			continue;
		}
		const FBSBladeView& View = Views[I];
		const FVector Axis = Vfx ? BSVfxRecipes::FantassinBladeAxis(Vfx->GetConfig(), View.Course) : FVector::UpVector;
		const FQuat Turn = FQuat(Axis, BSVfxRecipes::FantassinBladeSpin(View.Id, NowS)) * FQuat::FindBetweenNormals(ThinAxis, Axis);
		// Elle tourne autour de son milieu : dans le GLB, elle est à sa place dans le dos
		const FVector Middle = FVector(Blade->GetStaticMesh()->GetBounds().Origin);
		Blade->SetWorldScale3D(FVector(MeshScale));
		Blade->SetWorldLocationAndRotation(View.Location - Turn.RotateVector(Middle * MeshScale), Turn.Rotator());
	}
}
