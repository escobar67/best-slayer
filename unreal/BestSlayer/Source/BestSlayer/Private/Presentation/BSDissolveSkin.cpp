#include "Presentation/BSDissolveSkin.h"

#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Components/LightComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/BSGamePaths.h"
#include "Engine/SkeletalMesh.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Paths.h"
#include "Vfx/BSVfxWorld.h"

namespace BSDissolveSkinDetail
{
	struct FShared
	{
		FBSDissolveLook Look;
		FString Material;
		float EdgeGain = 1.f;

		FShared()
		{
			TArray<FString> Errors;
			FBSFlatJson Feedback, Scene;
			BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Feedback, Errors);
			BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/presentation.json")), Scene, Errors);
			for (const FString& Error : Errors)
			{
				UE_LOG(LogBestSlayer, Warning, TEXT("Dissolution : %s"), *Error);
			}
			Look.Load(Feedback, Scene);
			Material = Scene.TextOr(TEXT("dissolve.material"), FString());
			EdgeGain = Scene.NumberOr(TEXT("dissolve.edge_gain"), 1.f);
		}
	};

	const FShared& DissolveSettings()
	{
		static const FShared Settings;
		return Settings;
	}
}

const FBSDissolveLook& FBSDissolveSkin::SharedLook()
{
	return BSDissolveSkinDetail::DissolveSettings().Look;
}

UMaterialInterface* FBSDissolveSkin::SharedMaterial()
{
	const FString& Path = BSDissolveSkinDetail::DissolveSettings().Material;
	return Path.IsEmpty() ? nullptr : LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
}

FVector FBSDissolveSkin::FrontOf(const USkeletalMeshComponent& Mesh, float Progress) const
{
	const FVector Feet = FeetOf(Mesh);
	return Feet + (HeadOf(Mesh) - Feet) * static_cast<double>(SharedLook().FrontAt(Progress));
}

void FBSDissolveSkin::Lie(const FVector& InFeet, const FVector& InHead)
{
	// Le corps dépasse un peu ses articulations : le front les passe toutes deux
	constexpr double OverCm = 15.0;
	const FVector Along = (InHead - InFeet).GetSafeNormal();
	bLies = true;
	LieFeet = InFeet - Along * OverCm;
	LieHead = InHead + Along * OverCm;
}

FVector FBSDissolveSkin::FeetOf(const USkeletalMeshComponent& Mesh) const
{
	return bLies ? LieFeet : Mesh.GetComponentLocation();
}

FVector FBSDissolveSkin::HeadOf(const USkeletalMeshComponent& Mesh) const
{
	return bLies ? LieHead : TopBone.IsNone() ? FeetOf(Mesh) + FVector(0, 0, 100.0 * FallbackHeightM) : Mesh.GetBoneLocation(TopBone);
}

void FBSDissolveParts::Follow(const AActor& Owner, const USkeletalMeshComponent& Body, const FBSDissolveSkin& Skin, float Progress, float Size)
{
	if (!bKnown)
	{
		bKnown = true;
		const FVector Feet = Skin.FeetOf(Body);
		const FVector Axis = Skin.FrontOf(Body, 0.f) - Feet;
		const auto HeightOf = [&Feet, &Axis](const USceneComponent& Part)
		{
			return static_cast<float>(FVector::DotProduct(Part.GetComponentLocation() - Feet, Axis) / FMath::Max(Axis.SizeSquared(), 1.0));
		};
		Owner.ForEachComponent<USceneComponent>(false, [this, &Body, &HeightOf](USceneComponent* Part)
		{
			ULightComponent* Light = Cast<ULightComponent>(Part);
			UMeshComponent* Piece = Cast<UMeshComponent>(Part); // ni capsule, ni étiquette
			if (!Part->IsVisible() || Part == &Body) { return; }
			if (Light) { Lights.Add({Light, Light->Intensity, HeightOf(*Part)}); }
			else if (Piece) { Pieces.Add({Piece, Part->GetRelativeScale3D(), HeightOf(*Part)}); }
		});
	}
	const FBSDissolveLook& Look = FBSDissolveSkin::SharedLook();
	for (const FLit& One : Lights)
	{
		if (ULightComponent* Light = One.Light.Get()) { Light->SetIntensity(One.Power * Look.PartLeft(Progress, One.Height) * FMath::Clamp(Size, 0.f, 1.f)); }
	}
	for (const FWorn& One : Pieces)
	{
		UPrimitiveComponent* Piece = One.Piece.Get();
		if (!Piece) { continue; }
		const float Left = Look.PartLeft(Progress, One.Height);
		Piece->SetVisibility(Left > 0.02f);
		Piece->SetRelativeScale3D(One.Scale * static_cast<double>(FMath::Max(Left, 0.02f)));
	}
}

void FBSDissolveBreath::Tick(AActor& Owner, const USkeletalMeshComponent& Body, const FBSDissolveLook& Look, const FLinearColor& Tint, float Progress, const FBSDissolveSkin* Skin)
{
	constexpr int32 Puffs = 5;
	if (Sent >= Puffs || Progress * static_cast<float>(Puffs) < static_cast<float>(Sent))
	{
		return;
	}
	const FVector At = Skin ? Skin->FrontOf(Body, Progress) : Body.Bounds.Origin;
	if (Sent == 0 && !Look.Sound.IsEmpty())
	{
		UBSAudioSubsystem::Cue(&Owner, Look.Sound, At);
	}
	++Sent;
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(&Owner))
	{
		// La boîte d'un pantin est élargie pour rester à l'écran : elle ne dit plus sa taille
		const float SizeCm = Skin && Skin->IsLying() ? static_cast<float>((Skin->FrontOf(Body, 0.f) - Skin->FeetOf(Body)).Size()) * 0.25f : static_cast<float>(Body.Bounds.BoxExtent.X + Body.Bounds.BoxExtent.Y) * 0.4f;
		Vfx->Play(At, Look.DurationS, [&](FBSVfxSim& Sim, const FBSVfxConfig& Fx) { BSDissolve::Ash(Sim, Fx, Look, At, SizeCm, Tint, 2.f / static_cast<float>(Puffs)); });
	}
}

void FBSDissolveSkin::Measure(const USkeletalMeshComponent& Mesh)
{
	double Top = -1.0e12;
	const USkeletalMesh* Asset = Mesh.GetSkeletalMeshAsset();
	if (!Asset)
	{
		return;
	}
	const FReferenceSkeleton& Rest = Asset->GetRefSkeleton();
	TArray<FTransform> Pose;
	for (int32 I = 0; I < Rest.GetNum(); ++I)
	{
		const int32 Parent = Rest.GetParentIndex(I);
		Pose.Add(Parent >= 0 ? Rest.GetRefBonePose()[I] * Pose[Parent] : Rest.GetRefBonePose()[I]);
		const FName Bone = Rest.GetBoneName(I);
		const double Height = Pose[I].GetLocation().Z;
		if (Height > Top)
		{
			Top = Height;
			TopBone = Bone;
		}
	}
}

bool FBSDissolveSkin::Wear(USkeletalMeshComponent& Mesh, const FBSDissolveLook& Look, const FLinearColor& Tint)
{
	if (IsWorn())
	{
		return true;
	}
	if (!Look.bEnabled || !Mesh.GetSkeletalMeshAsset() || BSDissolveSkinDetail::DissolveSettings().Material.IsEmpty())
	{
		return false;
	}
	UMaterialInterface* Master = SharedMaterial();
	if (!Master)
	{
		return false;
	}
	if (TopBone.IsNone())
	{
		Measure(Mesh);
	}
	FallbackHeightM = Look.HeightM;
	Cover(Mesh, *Master, Look, Tint);
	// La surbrillance de préparation montrerait encore les morceaux partis
	Mesh.SetOverlayMaterial(nullptr);
	Set(Mesh, 0.f);
	return IsWorn();
}

void FBSDissolveSkin::WearAlso(UMeshComponent& Rider, const FBSDissolveLook& Look, const FLinearColor& Tint)
{
	UMaterialInterface* Master = IsWorn() ? SharedMaterial() : nullptr;
	if (Master)
	{
		Cover(Rider, *Master, Look, Tint);
	}
}

void FBSDissolveSkin::Cover(UMeshComponent& Mesh, UMaterialInterface& Master, const FBSDissolveLook& Look, const FLinearColor& Tint)
{
	const BSDissolveSkinDetail::FShared& Shared = BSDissolveSkinDetail::DissolveSettings();
	const float Seed = static_cast<float>(Mesh.GetUniqueID() % 997) * 0.731f;
	for (int32 Slot = 0; Slot < Mesh.GetNumMaterials(); ++Slot)
	{
		UMaterialInterface* Worn = Mesh.GetMaterial(Slot);
		UMaterialInstanceDynamic* Skin = UMaterialInstanceDynamic::Create(&Master, &Mesh);
		if (!Skin)
		{
			continue;
		}
		if (Worn)
		{
			// Mêmes noms de réglages que les autres maîtres : à 0, le corps ne change pas d'aspect
			Skin->K2_CopyMaterialInstanceParameters(Worn);
		}
		Skin->SetVectorParameterValue(TEXT("DissolveEdge"), Tint);
		Skin->SetVectorParameterValue(TEXT("DissolveHot"), Look.HotOf(Tint));
		Skin->SetVectorParameterValue(TEXT("DissolveChar"), Look.Char);
		Skin->SetScalarParameterValue(TEXT("DissolveEnergy"), Look.EdgeEnergy * Shared.EdgeGain);
		Skin->SetScalarParameterValue(TEXT("DissolveEdgeWidth"), Look.EdgeWidth);
		Skin->SetScalarParameterValue(TEXT("DissolveCharWidth"), Look.CharWidth);
		Skin->SetScalarParameterValue(TEXT("DissolveCharStrength"), Look.CharStrength);
		Skin->SetScalarParameterValue(TEXT("DissolveNoise"), Look.NoiseScale);
		Skin->SetScalarParameterValue(TEXT("DissolveHeightBias"), Look.HeightBias);
		Skin->SetScalarParameterValue(TEXT("DissolveInside"), Look.InsideDim);
		Skin->SetScalarParameterValue(TEXT("DissolveSeed"), Seed);
		Mesh.SetMaterial(Slot, Skin);
		Skins.Add(Skin);
	}
}

void FBSDissolveSkin::Set(const USkeletalMeshComponent& Mesh, float Progress)
{
	const FVector Feet = FeetOf(Mesh);
	FVector Axis = TopBone.IsNone() && !bLies ? FVector::ZeroVector : HeadOf(Mesh) - Feet;
	const double Reach = Axis.Size();
	const float HeightM = Reach > 5.0 ? static_cast<float>(Reach / 100.0) : FallbackHeightM;
	Axis = Reach > 5.0 ? Axis / Reach : FVector(0, 0, 1);
	for (const TWeakObjectPtr<UMaterialInstanceDynamic>& Worn : Skins)
	{
		if (UMaterialInstanceDynamic* Skin = Worn.Get())
		{
			Skin->SetScalarParameterValue(TEXT("DissolveProgress"), FMath::Clamp(Progress, 0.f, 1.f));
			Skin->SetVectorParameterValue(TEXT("DissolveOrigin"), FLinearColor(static_cast<float>(Feet.X), static_cast<float>(Feet.Y), static_cast<float>(Feet.Z), 0.f));
			Skin->SetVectorParameterValue(TEXT("DissolveUp"), FLinearColor(static_cast<float>(Axis.X), static_cast<float>(Axis.Y), static_cast<float>(Axis.Z), 0.f));
			Skin->SetScalarParameterValue(TEXT("DissolveHeight"), HeightM);
		}
	}
}
