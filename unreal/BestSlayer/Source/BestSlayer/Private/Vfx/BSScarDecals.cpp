#include "Vfx/BSScarDecals.h"

#include "Components/DecalComponent.h"
#include "Core/BSSettingsSubsystem.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Vfx/BSAaaWorld.h"
#include "Vfx/BSAaaZoneDecal.h"
#include "Vfx/BSVfxWorld.h"

namespace BSScarDecalsDetail
{
	const TCHAR* const ScarPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_AaaScar.M_AaaScar");
	const TCHAR* const FallbackPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_VfxCrater.M_VfxCrater");
	/** Sous toutes les autres marques du sol : une trace ne couvre jamais une annonce. */
	constexpr int32 UnderDangers = -10;
	/** Demi-profondeur de projection, et marge autour de l'entaille pour la suie et les éclats (cm). */
	constexpr float HalfDepthCm = 12.f;
	constexpr float EdgeCm = 25.f;

	FLinearColor V3(const FVector& P)
	{
		return FLinearColor(static_cast<float>(P.X), static_cast<float>(P.Y), static_cast<float>(P.Z), 0.f);
	}
}

UBSScarDecals::UBSScarDecals()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

UBSScarDecals* UBSScarDecals::Ready(ABSVfxWorld& Host)
{
	UBSScarDecals* Mine = Host.FindComponentByClass<UBSScarDecals>();
	if (!Mine)
	{
		Mine = NewObject<UBSScarDecals>(&Host);
		Mine->RegisterComponent();
		Mine->Scars.Config = Host.GetConfig().Scars;
		Mine->Open();
	}
	return Mine;
}

void UBSScarDecals::Cut(const UObject* Context, const FString& Kind, const FVector& Start, const FVector& Dir, float LengthCm)
{
	ABSVfxWorld* Host = ABSVfxWorld::Find(Context);
	if (!Host || Host->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UBSScarDecals* Mine = Ready(*Host);
	if (Mine->Decals.Num() == 0)
	{
		return;
	}
	const FBSGameSettings& S = UBSSettingsSubsystem::Current();
	const bool bLow = S.Effects == 0 || (S.Effects < 0 && S.Quality == 0);
	const FBSScarConfig& C = Mine->Scars.Config;
	Mine->Scars.Cut(Kind, Start, Dir, LengthCm, bLow ? C.MaxLow : C.Max,
		[Mine](const FVector& At, FVector& Point, FVector& Normal) { return Mine->Floor(At, Point, Normal); });
}

void UBSScarDecals::Open()
{
	using namespace BSScarDecalsDetail;
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, ScarPath);
	bFallback = Material == nullptr;
	if (bFallback) { Material = LoadObject<UMaterialInterface>(nullptr, FallbackPath); }
	AActor* Host = GetOwner();
	for (int32 I = 0; Material && Scars.Config.bEnabled && I < Scars.Config.Max + FBSCombatScars::Leaving; ++I)
	{
		UMaterialInstanceDynamic* ScarMaterial = UMaterialInstanceDynamic::Create(Material, this);
		UDecalComponent* Decal = NewObject<UDecalComponent>(Host);
		Decal->SetUsingAbsoluteLocation(true);
		Decal->SetUsingAbsoluteRotation(true);
		Decal->SetupAttachment(Host->GetRootComponent());
		Decal->SetSortOrder(UnderDangers);
		Decal->SetFadeScreenSize(0.f);
		Decal->SetDecalMaterial(ScarMaterial);
		Decal->SetVisibility(false);
		Decal->RegisterComponent();
		Decals.Add(Decal);
		Materials.Add(ScarMaterial);
		Slots.AddDefaulted();
	}
}

bool UBSScarDecals::Floor(const FVector& At, FVector& OutPoint, FVector& OutNormal) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSScarFloor), false, GetOwner());
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0, 0, 80), At - FVector(0, 0, 90), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return false;
	}
	OutPoint = Hit.ImpactPoint;
	OutNormal = Hit.ImpactNormal;
	return true;
}

void UBSScarDecals::Show(int32 Slot, const FBSScar& Scar)
{
	using namespace BSScarDecalsDetail;
	Slots[Slot].Id = Scar.Id;
	UDecalComponent* Decal = Decals[Slot];
	UMaterialInstanceDynamic* ScarMaterial = Materials[Slot];
	// Repère du décalque : X projette vers le sol, Z suit l'entaille, Y la traverse
	Decal->DecalSize = FVector(HalfDepthCm, Scar.CutCm + EdgeCm * (bFallback ? 0.25f : 1.f), Scar.LengthCm * 0.5f);
	Decal->SetWorldLocationAndRotation(Scar.Start + Scar.Along * static_cast<double>(Scar.LengthCm * 0.5f), FRotationMatrix::MakeFromXZ(Scar.Up * -1.0, Scar.Along).Rotator());
	Decal->MarkRenderStateDirty();
	Decal->SetVisibility(true);
	const FLinearColor Stone = CastChecked<ABSVfxWorld>(GetOwner())->GetConfig().GroundStone(BSAaaZoneDecal::PlaceOf(GetWorld())).Stone;
	const FBSScarConfig& C = Scars.Config;
	if (bFallback)
	{
		ScarMaterial->SetVectorParameterValue(TEXT("Color"), Stone * C.Deep);
		ScarMaterial->SetScalarParameterValue(TEXT("Heat"), 0.f);
		ScarMaterial->SetScalarParameterValue(TEXT("Seed"), Scar.Seed);
		return;
	}
	ScarMaterial->SetVectorParameterValue(TEXT("ScarFrom"), V3(Scar.Start));
	ScarMaterial->SetVectorParameterValue(TEXT("ScarAxis"), V3(Scar.Along));
	ScarMaterial->SetVectorParameterValue(TEXT("ScarUp"), V3(Scar.Up));
	ScarMaterial->SetVectorParameterValue(TEXT("Fresh"), Stone * C.Fresh);
	ScarMaterial->SetVectorParameterValue(TEXT("Deep"), Stone * C.Deep);
	ScarMaterial->SetScalarParameterValue(TEXT("Long"), Scar.LengthCm * 0.01f);
	ScarMaterial->SetScalarParameterValue(TEXT("CutW"), Scar.CutCm * 0.01f);
	ScarMaterial->SetScalarParameterValue(TEXT("Soot"), Scar.Char);
	ScarMaterial->SetScalarParameterValue(TEXT("Seed"), Scar.Seed);
}

void UBSScarDecals::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!ABSAaaWorld::IsHitstop(this)) { Scars.Step(DeltaTime); }
	const TArray<FBSScar>& Live = Scars.Get();
	for (int32 I = 0; I < Slots.Num(); ++I)
	{
		const int32 Id = Slots[I].Id;
		if (Id != 0 && !Live.ContainsByPredicate([Id](const FBSScar& S) { return S.Id == Id; }))
		{
			Slots[I].Id = 0;
			Decals[I]->SetVisibility(false);
		}
	}
	for (const FBSScar& Scar : Live)
	{
		int32 Slot = Slots.IndexOfByPredicate([&Scar](const FSlot& S) { return S.Id == Scar.Id; });
		if (Slot == INDEX_NONE)
		{
			Slot = Slots.IndexOfByPredicate([](const FSlot& S) { return S.Id == 0; });
			if (Slot == INDEX_NONE) { continue; }
			Show(Slot, Scar);
		}
		UMaterialInstanceDynamic* ScarMaterial = Materials[Slot];
		if (bFallback) { ScarMaterial->SetScalarParameterValue(TEXT("Opacity"), Scar.Now() * FMath::Min(Scar.Reach(), 1.f)); continue; }
		ScarMaterial->SetScalarParameterValue(TEXT("Fade"), Scar.Now());
		ScarMaterial->SetScalarParameterValue(TEXT("Reach"), Scar.Reach());
	}
}
