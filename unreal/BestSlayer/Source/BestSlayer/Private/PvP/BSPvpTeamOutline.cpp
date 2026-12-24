#include "PvP/BSPvpTeamOutline.h"

#include "BestSlayer.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BSGamePaths.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
#include "PvP/BSPvpEffects.h"
#include "PvP/BSPvpJsonNumbers.h"

namespace BSPvpTeamOutlineImpl
{
	const TCHAR* const TeamLensPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_AaaTeamOutline.M_AaaTeamOutline");
}

UBSPvpTeamOutline::UBSPvpTeamOutline()
{
	PrimaryComponentTick.bCanEverTick = false; // le directeur donne le pas
}

void UBSPvpTeamOutline::Prepare(const FLinearColor& Ally)
{
	if (LensMaterial || !GetOwner() || !GetOwner()->GetRootComponent() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UMaterialInterface* Master = LoadObject<UMaterialInterface>(nullptr, BSPvpTeamOutlineImpl::TeamLensPath);
	if (!Master)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("PvP : contour d'équipe absent, %s (unreal/tools/setup_aaa_materials.py)"), BSPvpTeamOutlineImpl::TeamLensPath);
		return;
	}
	TArray<FString> Errors;
	Look = FBSPvpOutlineLook::Load(FBSPvpJsonNumbers::FromFile(BSGamePaths::Project(FBSPvpOutlineLook::File), Errors));
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("PvP : contour d'équipe, %s"), *Error); }
	if (Look.Read < FBSPvpOutlineLook::Keys) { UE_LOG(LogBestSlayer, Warning, TEXT("PvP : contour d'équipe, %d réglages lus sur %d"), Look.Read, FBSPvpOutlineLook::Keys); }
	// La profondeur propre doit porter l'étiquette (3 = activée avec étiquettes)
	if (IConsoleVariable* Depth = IConsoleManager::Get().FindConsoleVariable(TEXT("r.CustomDepth")); Depth && Depth->GetInt() < 3)
	{
		Depth->Set(3, ECVF_SetByCode);
	}
	LensMaterial = UMaterialInstanceDynamic::Create(Master, this);
	LensMaterial->SetVectorParameterValue(TEXT("AllyColor"), Ally);
	LensMaterial->SetVectorParameterValue(TEXT("FoeColor"), ABSPvpEffects::Tint(Look.EnemyTint));
	LensMaterial->SetScalarParameterValue(TEXT("Ally"), static_cast<float>(Look.AllyStencil));
	LensMaterial->SetScalarParameterValue(TEXT("Foe"), static_cast<float>(Look.EnemyStencil));
	LensMaterial->SetScalarParameterValue(TEXT("Bias"), Look.BiasM * 100.f);
	LensMaterial->SetScalarParameterValue(TEXT("Energy"), Look.Energy);
	Fade(1.f);
	Lens = NewObject<UPostProcessComponent>(GetOwner());
	Lens->SetupAttachment(GetOwner()->GetRootComponent());
	Lens->bUnbound = true;
	Lens->bEnabled = false;
	Lens->Priority = 11.f;
	Lens->Settings.AddBlendable(LensMaterial.Get(), 1.f);
	Lens->RegisterComponent();
}

void UBSPvpTeamOutline::Follow(AActor& Hero, bool bAlly)
{
	if (!Lens || Heroes.ContainsByPredicate([&Hero](const FWorn& W) { return W.Hero.Get() == &Hero; }))
	{
		return;
	}
	FWorn& W = Heroes.AddDefaulted_GetRef();
	W.Hero = &Hero;
	W.Stencil = bAlly ? Look.AllyStencil : Look.EnemyStencil;
	Lens->bEnabled = true;
	RescanIn = 0.f;
}

void UBSPvpTeamOutline::SetDown(const AActor& Hero, bool bDown)
{
	FWorn* W = Heroes.FindByPredicate([&Hero](const FWorn& X) { return X.Hero.Get() == &Hero; });
	if (!W || W->bDown == bDown)
	{
		return;
	}
	W->bDown = bDown;
	for (const TWeakObjectPtr<UMeshComponent>& Mesh : W->Meshes)
	{
		if (Mesh.IsValid()) { Mesh->SetRenderCustomDepth(!bDown); }
	}
}

void UBSPvpTeamOutline::Fade(float NewShare)
{
	Share = NewShare;
	LensMaterial->SetScalarParameterValue(TEXT("AllyAlpha"), Look.AllyAlpha * Share);
	LensMaterial->SetScalarParameterValue(TEXT("FoeAlpha"), Look.EnemyAlpha * Share);
}

void UBSPvpTeamOutline::Step(float Dt, bool bFog)
{
	if (!Lens)
	{
		return;
	}
	const float Want = bFog ? Look.FogShare : 1.f;
	if (Share != Want) { Fade(FMath::FInterpConstantTo(Share, Want, Dt, 1.f)); } // la Brume monte en une seconde
	RescanIn -= Dt;
	if (RescanIn > 0.f)
	{
		return;
	}
	RescanIn = Look.RescanS;
	for (FWorn& W : Heroes)
	{
		AActor* Hero = W.Hero.Get();
		if (!Hero) { continue; }
		TArray<UMeshComponent*> Found;
		Hero->GetComponents<UMeshComponent>(Found);
		for (UMeshComponent* Mesh : Found)
		{
			// Corps et armes seulement : un effet accroché au héros ne se cerne pas
			if (W.Meshes.Contains(Mesh) || (!Mesh->IsA<USkeletalMeshComponent>() && !Mesh->IsA<UStaticMeshComponent>())) { continue; }
			Mesh->SetRenderCustomDepth(!W.bDown);
			Mesh->SetCustomDepthStencilValue(W.Stencil);
			W.Meshes.Add(Mesh);
		}
	}
}

void UBSPvpTeamOutline::Clear()
{
	for (const FWorn& W : Heroes)
	{
		for (const TWeakObjectPtr<UMeshComponent>& Mesh : W.Meshes)
		{
			if (Mesh.IsValid()) { Mesh->SetRenderCustomDepth(false); }
		}
	}
	Heroes.Reset();
	if (Lens) { Lens->bEnabled = false; }
}

void UBSPvpTeamOutline::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Clear();
	Super::EndPlay(EndPlayReason);
}
