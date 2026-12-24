#include "PvP/BSPvpTeamOutline.h"

#include "BestSlayer.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace BSPvpTeamOutlineImpl
{
	const TCHAR* const TeamLensPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_AaaTeamOutline.M_AaaTeamOutline");
}

UBSPvpTeamOutline::UBSPvpTeamOutline()
{
	PrimaryComponentTick.bCanEverTick = false; // le directeur donne le pas
}

void UBSPvpTeamOutline::Prepare(const FLinearColor& Ally, const FLinearColor& Enemy)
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
	FBSFlatJson Fx;
	TArray<FString> Errors;
	BSFlatJsonLoader::LoadDataFile(TEXT("vfx_aaa.json"), Fx, Errors);
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("PvP : contour d'équipe, %s"), *Error); }
	AllyStencil = Fx.IntOr(TEXT("team_outline.ally_stencil"), AllyStencil);
	EnemyStencil = Fx.IntOr(TEXT("team_outline.enemy_stencil"), EnemyStencil);
	RescanS = Fx.NumberOr(TEXT("team_outline.rescan_s"), RescanS);
	// La profondeur propre doit porter l'étiquette (3 = activée avec étiquettes)
	if (IConsoleVariable* Depth = IConsoleManager::Get().FindConsoleVariable(TEXT("r.CustomDepth")); Depth && Depth->GetInt() < 3)
	{
		Depth->Set(3, ECVF_SetByCode);
	}
	LensMaterial = UMaterialInstanceDynamic::Create(Master, this);
	LensMaterial->SetVectorParameterValue(TEXT("AllyColor"), Ally);
	LensMaterial->SetVectorParameterValue(TEXT("FoeColor"), Enemy);
	LensMaterial->SetScalarParameterValue(TEXT("Ally"), static_cast<float>(AllyStencil));
	LensMaterial->SetScalarParameterValue(TEXT("Foe"), static_cast<float>(EnemyStencil));
	LensMaterial->SetScalarParameterValue(TEXT("AllyAlpha"), Fx.NumberOr(TEXT("team_outline.ally_alpha"), 0.6f));
	LensMaterial->SetScalarParameterValue(TEXT("FoeAlpha"), Fx.NumberOr(TEXT("team_outline.enemy_alpha"), 0.9f));
	LensMaterial->SetScalarParameterValue(TEXT("Bias"), Fx.NumberOr(TEXT("team_outline.bias_m"), 0.12f) * 100.f);
	LensMaterial->SetScalarParameterValue(TEXT("Energy"), Fx.NumberOr(TEXT("team_outline.energy"), 1.f));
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
	W.Stencil = bAlly ? AllyStencil : EnemyStencil;
	Lens->bEnabled = true;
	RescanIn = 0.f;
}

void UBSPvpTeamOutline::Step(float Dt)
{
	RescanIn -= Dt;
	if (!Lens || RescanIn > 0.f)
	{
		return;
	}
	RescanIn = RescanS;
	for (FWorn& W : Heroes)
	{
		AActor* Hero = W.Hero.Get();
		if (!Hero) { continue; }
		TArray<UMeshComponent*> Found;
		Hero->GetComponents<UMeshComponent>(Found);
		if (Found.Num() == W.Known) { continue; }
		W.Known = Found.Num();
		for (UMeshComponent* Mesh : Found)
		{
			// Corps et armes seulement : un effet accroché au héros ne se cerne pas
			if (!Mesh->IsA<USkeletalMeshComponent>() && !Mesh->IsA<UStaticMeshComponent>()) { continue; }
			Mesh->SetRenderCustomDepth(true);
			Mesh->SetCustomDepthStencilValue(W.Stencil);
			W.Meshes.AddUnique(Mesh);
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
