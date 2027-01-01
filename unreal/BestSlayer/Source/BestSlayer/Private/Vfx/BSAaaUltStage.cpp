#include "Vfx/BSAaaUltStage.h"

#include "Components/PoseableMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "Hero/Common/BSFlatJson.h"
#include "Materials/MaterialInstanceDynamic.h"

void UBSAaaUltStage::Load(const FBSFlatJson& Aaa)
{
	const auto Read = [&Aaa](const TCHAR* Key, float& Out) { Out = Aaa.NumberOr(FString(TEXT("ult_stage.")) + Key, Out); };
	Read(TEXT("hold_s"), Hush.HoldS);
	Read(TEXT("fade_s"), Hush.FadeS);
	Read(TEXT("dark"), Dark);
	Read(TEXT("grey"), Grey);
	Read(TEXT("vignette"), Frame);
	Read(TEXT("image_s"), ImageS);
	Read(TEXT("image_rim"), ImageRim);
	Read(TEXT("image_core"), ImageCore);
	if (Dusk || !GetOwner()) { return; }
	Dusk = NewObject<UPostProcessComponent>(GetOwner());
	Dusk->SetupAttachment(GetOwner()->GetRootComponent());
	Dusk->bUnbound = true;
	Dusk->bEnabled = false;
	Dusk->Priority = 15.f;
	Dusk->BlendWeight = 0.f;
	// Ombres et tons moyens seulement : les hautes lumières, donc l'ultime et les annonces de danger, gardent leur éclat
	FPostProcessSettings& S = Dusk->Settings;
	const double Left = 1.0 - static_cast<double>(FMath::Clamp(Dark, 0.f, 0.9f));
	const double Hue = 1.0 - static_cast<double>(FMath::Clamp(Grey, 0.f, 1.f));
	S.bOverride_ColorGainShadows = S.bOverride_ColorGainMidtones = true;
	S.ColorGainShadows = S.ColorGainMidtones = FVector4(Left, Left, Left * 1.12, 1.0);
	S.bOverride_ColorSaturationShadows = S.bOverride_ColorSaturationMidtones = true;
	S.ColorSaturationShadows = S.ColorSaturationMidtones = FVector4(Hue, Hue, Hue, 1.0);
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = Frame;
	Dusk->RegisterComponent();
}

void UBSAaaUltStage::LeaveImage(const ACharacter& Hero, const FLinearColor& Color)
{
	USkeletalMeshComponent* Body = Hero.GetMesh();
	USkeletalMesh* Asset = Body ? Body->GetSkeletalMeshAsset() : nullptr;
	if (!GhostMaster || !Asset || !GetOwner()) { return; }
	if (Images.Num() < MaxImages)
	{
		UPoseableMeshComponent* Made = NewObject<UPoseableMeshComponent>(GetOwner());
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCastShadow(false);
		Made->SetUsingAbsoluteLocation(true);
		Made->SetUsingAbsoluteRotation(true);
		Made->SetUsingAbsoluteScale(true);
		Made->SetSkinnedAssetAndUpdate(Asset);
		Made->RegisterComponent();
		Images.Add(Made);
		Skins.Add(UMaterialInstanceDynamic::Create(GhostMaster, this));
		Ages.Add(0.f);
		Next = Images.Num() - 1;
	}
	UPoseableMeshComponent* Image = Images[Next];
	UMaterialInstanceDynamic* Skin = Skins[Next];
	Ages[Next] = 0.f;
	Next = (Next + 1) % MaxImages;
	if (!Image || !Skin) { return; }
	if (Image->GetSkinnedAsset() != Asset) { Image->SetSkinnedAssetAndUpdate(Asset); }
	Image->SetWorldTransform(Body->GetComponentTransform());
	Image->CopyPoseFromSkeletalComponent(Body);
	for (int32 Slot = 0; Slot < Image->GetNumMaterials(); ++Slot) { Image->SetMaterial(Slot, Skin); }
	Skin->SetVectorParameterValue(TEXT("Color"), Color);
	Skin->SetScalarParameterValue(TEXT("Sharpness"), 3.f); // un contour : plein, le double cachait l'héroïne et les ennemis
	Skin->SetScalarParameterValue(TEXT("Reach"), 0.f);
	Skin->SetScalarParameterValue(TEXT("Far"), 1.f);
	Skin->SetScalarParameterValue(TEXT("Strength"), ImageRim);
	Skin->SetScalarParameterValue(TEXT("Core"), ImageCore);
	Image->SetVisibility(true);
}

void UBSAaaUltStage::Step(float Dt, bool bCalm)
{
	Hush.Step(Dt);
	if (Dusk)
	{
		Dusk->BlendWeight = Hush.Level() * (bCalm ? 0.5f : 1.f);
		Dusk->bEnabled = Dusk->BlendWeight > 0.001f;
	}
	for (int32 I = 0; I < Images.Num(); ++I)
	{
		UPoseableMeshComponent* Image = Images[I];
		UMaterialInstanceDynamic* Skin = Skins[I];
		if (!Image || !Skin || !Image->IsVisible()) { continue; }
		Ages[I] += Dt;
		const float K = Ages[I] / FMath::Max(ImageS, 0.05f);
		if (K >= 1.f)
		{
			Image->SetVisibility(false);
			continue;
		}
		// Un éclat à la frappe, une silhouette qui tient, puis plus rien
		const float Left = (1.f + 1.2f * FMath::Exp(-K * 14.f)) * (1.f - FMath::SmoothStep(0.55f, 1.f, K));
		Skin->SetScalarParameterValue(TEXT("Strength"), ImageRim * Left * (bCalm ? 0.6f : 1.f));
		Skin->SetScalarParameterValue(TEXT("Core"), ImageCore * Left * (bCalm ? 0.6f : 1.f));
	}
}

void UBSAaaUltStage::Clear()
{
	Hush.Cancel();
	for (UPoseableMeshComponent* Image : Images)
	{
		if (Image) { Image->SetVisibility(false); }
	}
}
