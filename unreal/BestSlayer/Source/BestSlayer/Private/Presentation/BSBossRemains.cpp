#include "Presentation/BSBossRemains.h"

#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "CollisionQueryParams.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "Presentation/BSEndShot.h"
#include "Presentation/BSClipAnimInstance.h"
#include "Presentation/BSModelPresenter.h"
#include "Vfx/BSVfxWorld.h"

namespace BSBossRemainsDetail
{
	/** Force laissée à un fracas que la chute n'a pas donné. */
	constexpr float SoftLanding = 0.35f;
	constexpr float MetreCm = 100.f;
	/** Tout ce qui n'est pas la pièce tient dans un point, sur son articulation. */
	constexpr double SpeckScale = 1.0e-3;
	/** Pièces arrachées qui portent une ombre, les plus grosses d'abord. */
	constexpr int32 ShadowPieces = 5;
	/** Énergie de lumière Godot → candelas (BSArenaActor). */
	constexpr float RemainCandela = 30.f;
	const FName GlowParam(TEXT("Glow"));

	FQuat ToQuat(const FBSPoseQuat& Q) { return FQuat(Q.X, Q.Y, Q.Z, Q.W); }
	FBSPoseQuat FromQuat(const FQuat& Q) { return FBSPoseQuat(Q.X, Q.Y, Q.Z, Q.W); }

	FVector2D Range(const FBSVfxSheet& Sheet, const TCHAR* Key, double Low, double High)
	{
		const FString List(Key);
		return FVector2D(static_cast<double>(Sheet.Json.NumberOr(FBSFlatJson::Key(List, 0), static_cast<float>(Low))), static_cast<double>(Sheet.Json.NumberOr(FBSFlatJson::Key(List, 1), static_cast<float>(High))));
	}

	void Ring(ABSBossBase& Boss, const FString& Sound, const FVector& At)
	{
		UBSAudioSubsystem* Audio = Boss.GetWorld()->GetSubsystem<UBSAudioSubsystem>();
		if (Audio && !Sound.IsEmpty())
		{
			Audio->PlayEvent(Sound, At);
		}
	}
}

TArray<FTransform> FBSBossRemains::RestPose(const FReferenceSkeleton& Bones)
{
	TArray<FTransform> Pose;
	for (int32 I = 0; I < Bones.GetNum(); ++I)
	{
		const int32 Parent = Bones.GetParentIndex(I);
		Pose.Add(Parent >= 0 ? Bones.GetRefBonePose()[I] * Pose[Parent] : Bones.GetRefBonePose()[I]);
	}
	return Pose;
}

FName FBSBossRemains::BoneNamed(const ABSBossBase& Boss, const FString& Name)
{
	const USkeletalMeshComponent* Mesh = Boss.GetMesh();
	if (!Mesh || Name.IsEmpty())
	{
		return NAME_None;
	}
	const FName Plain(*Name);
	if (Mesh->GetBoneIndex(Plain) != INDEX_NONE)
	{
		return Plain;
	}
	const FName Colon(*Name.Replace(TEXT("mixamorig_"), TEXT("mixamorig:")));
	return Mesh->GetBoneIndex(Colon) != INDEX_NONE ? Colon : NAME_None;
}

FVector FBSBossRemains::BoneAt(const ABSBossBase& Boss, const FString& Name) const
{
	const FName Bone = BoneNamed(Boss, Name);
	return Bone.IsNone() ? FVector(Boss.GetActorLocation().X, Boss.GetActorLocation().Y, static_cast<double>(FloorZ) + 120.0) : Boss.GetMesh()->GetBoneLocation(Bone);
}

float FBSBossRemains::GoneS() const
{
	return Cfg.N(TEXT("vanish.after_s"), 8.f) + Cfg.N(TEXT("vanish.duration_s"), 5.f);
}

void FBSBossRemains::Begin(ABSBossBase& Boss, const FBSFlatJson& BossJson, const FBSFlatJson& Boxes, float InFloorZ)
{
	Id = Boss.BossId.ToString();
	const FString Row = Id + TEXT(".model.shatter");
	Cfg.Take(BossJson, Row, Row);
	FloorZ = InFloorZ;
	bKeepBody = Cfg.Json.BoolOr(TEXT("keep_body"), false);
	Edge = BSVfxMath::HexToLinear(Cfg.Json.TextOr(TEXT("vanish.edge_color"), TEXT("#FFB070")), FLinearColor(1.f, 0.45f, 0.15f));
	SmokeLeft.Init(0.f, Cfg.Json.ArrayNum(TEXT("smoke")));
	if (!Boss.GetMesh() || !Boss.GetMesh()->GetSkeletalMeshAsset())
	{
		return;
	}
	for (int32 I = 0; I < Cfg.Json.ArrayNum(TEXT("pieces")); ++I)
	{
		const FString Name = Cfg.Json.TextOr(FBSFlatJson::Key(TEXT("pieces"), I), FString());
		const FName Bone = BoneNamed(Boss, Name);
		FBSRemainBox Box;
		if (!Bone.IsNone() && Box.Load(Boxes, Id, Name))
		{
			PieceBones.Add(Bone);
			PieceBoxes.Add(Box);
		}
	}
	SetupFall(Boss, BossJson);
	bPieces = PieceBones.Num() > 0;
	FBSRemainBox Trunk;
	if (bPieces && !bKeepBody && Trunk.Load(Boxes, Id, TEXT("corps")))
	{
		const double Scale = Boss.GetMesh()->GetComponentScale().Z;
		Body.bBody = true;
		Body.Half = Trunk.Half * Scale;
		// Milieu du corps par rapport à son os : placé pour de bon à l'éclatement
		Body.Center = (Trunk.Center - Trunk.Joint) * Scale;
	}
}

void FBSBossRemains::SetupFall(const ABSBossBase& Boss, const FBSFlatJson& BossJson)
{
	const USkeletalMeshComponent* Mesh = Boss.GetMesh();
	const FString Row = Id + TEXT(".model.ragdoll");
	if (!bKeepBody || !BossJson.BoolOr(Row + TEXT(".enabled"), true) || !Cast<UBSClipAnimInstance>(Mesh->GetAnimInstance()) ||
		!Fall.Setup(BossJson, Row, Mesh->GetComponentScale().Z * static_cast<double>(BSBossRemainsDetail::MetreCm)))
	{
		return;
	}
	const FReferenceSkeleton& Bones = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const TArray<FTransform> Rest = RestPose(Bones);
	const FString Prefix = BossJson.TextOr(Row + TEXT(".prefix"), FString());
	for (const FString& Joint : Fall.GetJoints())
	{
		const bool bTip = Joint.EndsWith(TEXT("+"));
		const FName Bone = BoneNamed(Boss, Prefix + (bTip ? Joint.LeftChop(1) : Joint));
		const TArray<float> At = BossJson.Numbers(Row + TEXT(".tips.") + Joint);
		if (Bone.IsNone() || (bTip && At.Num() != 3))
		{
			UE_LOG(LogBestSlayer, Warning, TEXT("Chute de %s : %s manque dans le modèle, il garde son clip de mort"), *Id, *Joint);
			return;
		}
		FallBones.Add(Bone);
		FallTips.Add(bTip ? Rest[Mesh->GetBoneIndex(Bone)].InverseTransformPosition(FVector(static_cast<double>(At[0]), static_cast<double>(At[1]), static_cast<double>(At[2])) * static_cast<double>(BSBossRemainsDetail::MetreCm)) : FVector::ZeroVector);
	}
	FallAtS = BossJson.NumberOr(Row + TEXT(".at_s"), 0.9f);
	MaxLandings = FMath::Max(BossJson.ArrayNum(Row + TEXT(".landing_powers")), 1);
	bFalls = true;
}

void FBSBossRemains::StartFall(ABSBossBase& Boss, const TArray<FVector>& Now)
{
	USkeletalMeshComponent* Mesh = Boss.GetMesh();
	// Il tombe loin du point de sa mort : même hors de l'écran, son corps et sa boîte le suivent, sinon il resterait invisible
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Mesh->SetBoundsScale(3.f);
	for (int32 I = 0; I < Fall.NumParts(); ++I)
	{
		const FName Bone = FallBones[Fall.GetJoints().Find(Fall.PartBone(I))];
		LaidBones.Add(Bone);
		LaidFrom.Add(Mesh->GetBoneTransform(Mesh->GetBoneIndex(Bone)));
	}
	// Les murs proches arrêtent sa chute
	TArray<FBSFallWall> Hits;
	const FVector From(Boss.GetActorLocation().X, Boss.GetActorLocation().Y, static_cast<double>(FloorZ) + 140.0);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSBossFallWall), false, &Boss);
	for (int32 I = 0; I < BSFallWalls::Rays; ++I)
	{
		const double Turn = static_cast<double>(I) * 2.0 * PI / BSFallWalls::Rays;
		FHitResult Hit;
		if (Boss.GetWorld()->LineTraceSingleByObjectType(Hit, From, From + FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0.0) * BSFallWalls::RangeCm, FCollisionObjectQueryParams(ECC_WorldStatic), Params) &&
			!Hit.bStartPenetrating && FMath::Abs(Hit.ImpactNormal.Z) < 0.6)
		{
			FBSFallWall Wall;
			Wall.At = Hit.ImpactPoint;
			Wall.Out = FVector(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0.0).GetSafeNormal();
			Hits.Add(Wall);
		}
	}
	const FVector Ahead = Boss.GetActorForwardVector();
	Fall.Start(Now, FallWas, static_cast<double>(FallPaceS), FVector(Ahead.X, Ahead.Y, 0.0), static_cast<double>(FloorZ), BSFallWalls::Merge(From, Hits));
}

void FBSBossRemains::TickFall(ABSBossBase& Boss, float Dt)
{
	USkeletalMeshComponent* Mesh = Boss.GetMesh();
	UBSClipAnimInstance* Anim = Mesh ? Cast<UBSClipAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
	if (!Anim)
	{
		bFalls = false;
		return;
	}
	if (!Fall.IsStarted())
	{
		TArray<FVector> Now;
		for (int32 I = 0; I < FallBones.Num(); ++I) { Now.Add(Mesh->GetBoneTransform(Mesh->GetBoneIndex(FallBones[I])).TransformPosition(FallTips[I])); }
		if (Age < FallAtS || FallWas.Num() == 0)
		{
			FallWas = Now;
			FallPaceS = Dt;
			return;
		}
		StartFall(Boss, Now);
	}
	if (Fall.Step(Dt) > 0.f)
	{
		LandedAt.Add(Fall.GetCrash());
		LandedShare.Add(1.f);
	}
	while (Fall.IsSpent() && NumLandings() < MaxLandings)
	{
		// Retenu par un mur, il ne frappe qu'une fois : le dernier fracas n'est plus que son poids qui s'affaisse
		LandedAt.Add(Fall.PartAt(0));
		LandedAt.Last().Z = static_cast<double>(FloorZ);
		LandedShare.Add(BSBossRemainsDetail::SoftLanding);
	}
	Anim->SetRate(0.f); // les os que la chute ne tient pas (doigts, mâchoire) restent où la mort les a pris
	const FTransform Space = Mesh->GetComponentTransform();
	FBSBoneLay Lay;
	Lay.Bones = LaidBones;
	for (int32 I = 0; I < LaidBones.Num(); ++I)
	{
		const FQuat Turn = BSBossRemainsDetail::ToQuat(Fall.PartTurn(I)) * LaidFrom[I].GetRotation();
		Lay.Places.Add(FTransform(Turn.GetNormalized(), Fall.PartAt(I), LaidFrom[I].GetScale3D()).GetRelativeTransform(Space));
	}
	Anim->SetLay(Lay);
}

void FBSBossRemains::LoadNextPiece()
{
	if (!PieceBones.IsValidIndex(PieceMeshes.Num()))
	{
		return;
	}
	const FString Asset = TEXT("SM_") + PieceBones[PieceMeshes.Num()].ToString();
	const FString Package = FString::Printf(TEXT("/Game/BestSlayer/Models/bosses/bos_%s_pieces/%s"), *Id, *Asset);
	UStaticMesh* Mesh = FPackageName::DoesPackageExist(Package) ? LoadObject<UStaticMesh>(nullptr, *(Package + TEXT(".") + Asset)) : nullptr;
	PieceMeshes.Add(TStrongObjectPtr<UStaticMesh>(Mesh));
}

UPoseableMeshComponent* FBSBossRemains::CopyOnly(ABSBossBase& Boss, int32 Bone, const TArray<FTransform>& Rest) const
{
	using namespace BSBossRemainsDetail;
	USkeletalMeshComponent* Mesh = Boss.GetMesh();
	const FReferenceSkeleton& Bones = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	UPoseableMeshComponent* Copy = NewObject<UPoseableMeshComponent>(&Boss);
	Copy->SetSkinnedAssetAndUpdate(Mesh->GetSkeletalMeshAsset());
	Copy->SetBoundsScale(3.f); // sa boîte reste celle du boss entier, posée sur l'articulation
	Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Copy->SetLightingChannels(true, true, false); // éclairé comme les corps
	Copy->RegisterComponent();
	Copy->CopyPoseFromSkeletalComponent(Mesh);
	TArray<FTransform>& Pose = Copy->BoneSpaceTransforms;
	if (Pose.Num() < Bones.GetNum())
	{
		Copy->DestroyComponent();
		return nullptr;
	}
	// La racine se réduit à un point posé sur l'articulation ; seule la pièce y reprend sa taille, tournée comme au repos
	TArray<bool> Above;
	Above.Init(false, Bones.GetNum());
	for (int32 Up = Bones.GetParentIndex(Bone); Up >= 0; Up = Bones.GetParentIndex(Up))
	{
		Above[Up] = true;
		Pose[Up] = FTransform(FQuat::Identity, FVector::ZeroVector, FVector(Up == 0 ? SpeckScale : 1.0));
	}
	const FVector BoneScale = Rest[Bone].GetScale3D();
	Pose[Bone] = FTransform(Rest[Bone].GetRotation(), FVector::ZeroVector, BoneScale / SpeckScale);
	for (const FName& Other : PieceBones)
	{
		const int32 Gone = Mesh->GetBoneIndex(Other);
		if (Gone != Bone && Pose.IsValidIndex(Gone) && !Above[Gone])
		{
			Pose[Gone].SetScale3D(FVector(SpeckScale));
		}
	}
	return Copy;
}

bool FBSBossRemains::AddPart(ABSBossBase& Boss, int32 Index, const FVector& Heart)
{
	using namespace BSBossRemainsDetail;
	USkeletalMeshComponent* Mesh = Boss.GetMesh();
	const FName Name = PieceBones[Index];
	const int32 Bone = Mesh->GetBoneIndex(Name);
	const TArray<FTransform> Rest = RestPose(Mesh->GetSkeletalMeshAsset()->GetRefSkeleton());
	if (!Rest.IsValidIndex(Bone) || Bone == 0)
	{
		return false;
	}
	// Le morceau préparé a son articulation à l'origine et garde la pose de repos : même place, même tour que la copie
	UPoseableMeshComponent* Copy = nullptr;
	UMeshComponent* Shown = nullptr;
	if (UStaticMesh* Solid = PieceMeshes.IsValidIndex(Index) ? PieceMeshes[Index].Get() : nullptr)
	{
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(&Boss);
		Piece->SetMobility(EComponentMobility::Movable);
		Piece->SetStaticMesh(Solid);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetLightingChannels(true, true, false); // éclairé comme les corps
		Piece->RegisterComponent();
		Shown = Piece;
	}
	else
	{
		Copy = CopyOnly(Boss, Bone, Rest);
		Shown = Copy;
	}
	if (!Shown)
	{
		return false;
	}
	for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
	{
		Shown->SetMaterial(Slot, Mesh->GetMaterial(Slot));
	}

	FPart Part;
	Part.Mesh = Shown;
	Part.Scale = Mesh->GetComponentScale();
	const FBSRemainBox& Box = PieceBoxes[Index];
	const double Scale = Part.Scale.Z;
	const bool bTrusted = (Rest[Bone].GetLocation() - Box.Joint).Size() < 12.0;
	if (!bTrusted)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Dépouille de %s : %s n'est plus à sa place de repos, relancer glb_piece_boxes.py"), *Id, *Name.ToString());
	}
	Part.Offset = bTrusted ? (Box.Center - Box.Joint) * Scale : FVector::ZeroVector;
	Part.Move.Half = bTrusted ? Box.Half * Scale : FVector(25.0, 25.0, 25.0);
	Part.SizeCm = static_cast<float>(Part.Move.Half.Size() * 2.0);
	const FTransform Joint = Mesh->GetBoneTransform(Bone);
	const FQuat Turn = (Joint.GetRotation() * Rest[Bone].GetRotation().Inverse()).GetNormalized();
	Part.Move.Turn = FromQuat(Turn);
	Part.Move.Center = Joint.GetLocation() + Turn.RotateVector(Part.Offset);
	const int32 Seed = 31 + (Index + 1) * 7;
	const float Boost = Cfg.Json.NumberOr(TEXT("piece_boost.") + Name.ToString(), 1.f);
	Part.Move.Velocity = BSRemains::LaunchVelocity(Part.Move.Center - Heart, Seed, Range(Cfg, TEXT("piece_speed"), 3.0, 7.0), Range(Cfg, TEXT("piece_up"), 3.0, 7.5)) * static_cast<double>(Boost);
	const FVector2D Spin = Range(Cfg, TEXT("piece_spin_deg"), 200.0, 720.0);
	Part.Move.Spin = FMath::DegreesToRadians(static_cast<float>(FMath::Lerp(Spin.X, Spin.Y, static_cast<double>(BSVfxMath::Hash(Seed, 5)))));
	Part.Move.Axis = FVector(static_cast<double>(BSVfxMath::Hash(Seed, 6) - 0.5f), static_cast<double>(BSVfxMath::Hash(Seed, 7) - 0.5f), static_cast<double>(BSVfxMath::Hash(Seed, 8) - 0.5f)).GetSafeNormal();
	Shown->SetWorldTransform(FTransform(Turn, Joint.GetLocation(), Part.Scale));
	if (Copy)
	{
		Copy->RefreshBoneTransforms(nullptr);
	}
	Parts.Add(Part);
	return true;
}

void FBSBossRemains::Burst(ABSBossBase& Boss)
{
	using namespace BSBossRemainsDetail;
	bBurst = true;
	if (!bPieces)
	{
		return;
	}
	USkeletalMeshComponent* Mesh = Boss.GetMesh();
	const FVector Heart = BoneAt(Boss, Cfg.Json.TextOr(TEXT("body_bone"), FString()));
	// Toutes les copies lisent la pose entière, avant que le corps ne perde un seul os
	TArray<FName> Torn;
	for (int32 I = 0; I < PieceBones.Num(); ++I)
	{
		if (AddPart(Boss, I, Heart))
		{
			Torn.Add(PieceBones[I]);
		}
	}
	// Une copie coûte le boss entier : seules les plus grosses portent une ombre. Les morceaux préparés la portent tous
	TArray<float> Sizes;
	for (const FPart& Part : Parts) { Sizes.Add(Part.SizeCm); }
	Sizes.Sort([](float A, float B) { return A > B; });
	const float Shade = Sizes.Num() > ShadowPieces ? Sizes[ShadowPieces - 1] : 0.f;
	for (const FPart& Part : Parts)
	{
		if (UPoseableMeshComponent* Copy = Cast<UPoseableMeshComponent>(Part.Mesh.Get()); Copy && Part.SizeCm < Shade) { Copy->SetCastShadow(false); }
	}
	for (const FName& Bone : Torn)
	{
		Mesh->HideBoneByName(Bone, PBO_None);
	}
	if (!bKeepBody)
	{
		// Le corps garde sa dernière pose et tombe d'un bloc
		Mesh->GlobalAnimRateScale = 0.f;
		if (UBSModelPresenter* Presenter = Boss.FindComponentByClass<UBSModelPresenter>())
		{
			Presenter->SetComponentTickEnabled(false);
		}
		Body.Center = Heart + Body.Center;
		Body.Velocity = FVector(0, 0, static_cast<double>(Cfg.N(TEXT("body_up"), 1.5f) * MetreCm));
		BodyFromZ = Body.Center.Z - Mesh->GetComponentLocation().Z;
	}
	else
	{
		// Un boss qui se brise tout entier (Astrarique) joue lui-même son éclat, son cri et sa secousse
		Ring(Boss, Cfg.Json.TextOr(TEXT("sound"), FString()), Heart);
		if (const float Trauma = Cfg.N(TEXT("shake"), 0.f); Trauma > 0.f)
		{
			Boss.OnShake.Broadcast(Trauma);
		}
	}
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(&Boss))
	{
		Vfx->Play(Heart, 2.f, [this](FBSVfxSim& Sim, const FBSVfxConfig& Fx)
		{
			for (const FPart& Part : Parts)
			{
				BSRemains::Tear(Sim, Fx, Fx.SignatureOf(Id), Part.Move.Center, Part.Move.Velocity.GetSafeNormal());
			}
		});
	}
}

bool FBSBossRemains::ClearSight(const FVector& Hero, const FVector& Eye)
{
	bool bAny = false;
	for (FPart& Part : Parts)
	{
		UMeshComponent* Mesh = Part.Mesh.Get();
		if (!Mesh || !Mesh->IsVisible()) { continue; }
		const FVector& Half = Part.Move.Half;
		const float Radius = static_cast<float>(FMath::Max(FMath::Max(Half.X, Half.Y), Half.Z)) * 0.8f;
		const bool bOnHero = FVector::Dist2D(Part.Move.Center, Hero) < static_cast<double>(Radius) + 40.0;
		const bool bAcross = FBSEndShot::FreePast(Hero, Eye, Part.Move.Center, Radius + 25.f) < 1.f;
		if (!bOnHero && !bAcross) { continue; }
		Mesh->SetVisibility(false, true);
		bAny = true;
	}
	return bAny;
}

void FBSBossRemains::TickParts(ABSBossBase& Boss, float Dt)
{
	using namespace BSBossRemainsDetail;
	const float Gravity = Cfg.N(TEXT("gravity"), 16.f) * MetreCm;
	const float Bounce = Cfg.N(TEXT("bounce"), 0.32f);
	const float Friction = Cfg.N(TEXT("friction"), 0.55f);
	UWorld* World = Boss.GetWorld();
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(&Boss);
	const auto Land = [&](const FVector& Middle, float SizeCm)
	{
		if (Vfx)
		{
			const FVector Ground(Middle.X, Middle.Y, static_cast<double>(FloorZ));
			Vfx->Play(Ground, 1.8f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Fx) { BSRemains::Thud(Sim, Fx, Fx.SignatureOf(Id), Ground, SizeCm); });
		}
	};
	for (FPart& Part : Parts)
	{
		UMeshComponent* Mesh = Part.Mesh.Get();
		if (!Mesh || Part.Move.bRest)
		{
			continue;
		}
		// Les murs de l'arène le renvoient
		const FVector Ahead(Part.Move.Velocity.X * static_cast<double>(Dt), Part.Move.Velocity.Y * static_cast<double>(Dt), 0.0);
		FHitResult Wall;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(BSBossRemainsWall), false, &Boss);
		if (Ahead.Size() > 1.0 && World->LineTraceSingleByObjectType(Wall, Part.Move.Center, Part.Move.Center + Ahead + Ahead.GetSafeNormal() * (static_cast<double>(Part.SizeCm) * 0.3),
				FCollisionObjectQueryParams(ECC_WorldStatic), Params) && FMath::Abs(Wall.ImpactNormal.Z) < 0.6)
		{
			const FVector Out = FVector(Wall.ImpactNormal.X, Wall.ImpactNormal.Y, 0.0).GetSafeNormal();
			const double Into = FVector::DotProduct(Part.Move.Velocity, Out);
			if (Into < 0.0)
			{
				Part.Move.Velocity = Part.Move.Velocity - Out * (Into * 1.35);
			}
		}
		if (Part.Move.Step(Dt, Gravity, static_cast<double>(FloorZ), Bounce, Friction))
		{
			Land(Part.Move.Center, Part.SizeCm);
		}
		const FQuat Turn = ToQuat(Part.Move.Turn);
		Mesh->SetWorldTransform(FTransform(Turn, Part.Move.Center - Turn.RotateVector(Part.Offset), Part.Scale));
	}
	if (bPieces && !bKeepBody && !Body.bRest)
	{
		const bool bHit = Body.Step(Dt, Gravity, static_cast<double>(FloorZ), 0.12f, Friction);
		USkeletalMeshComponent* Mesh = Boss.GetMesh();
		const FVector At = Mesh->GetComponentLocation();
		Mesh->SetWorldLocation(FVector(At.X, At.Y, Body.Center.Z - BodyFromZ));
		if (bHit)
		{
			Land(Body.Center, 320.f);
			Boss.OnShake.Broadcast(Cfg.N(TEXT("land_shake"), 0.6f));
			Ring(Boss, Cfg.Json.TextOr(TEXT("land_sound"), FString()), Body.Center);
			UPointLightComponent* Lamp = NewObject<UPointLightComponent>(&Boss);
			Lamp->SetIntensityUnits(ELightUnits::Candelas);
			Lamp->SetLightColor(Cfg.Color(TEXT("color")));
			Lamp->SetAttenuationRadius(Cfg.N(TEXT("residue_range"), 5.f) * MetreCm);
			Lamp->SetCastShadows(false);
			Lamp->SetIntensity(0.f);
			Lamp->RegisterComponent();
			Lamp->SetWorldLocation(FVector(Body.Center.X, Body.Center.Y, static_cast<double>(FloorZ) + 90.0));
			Residue = Lamp;
		}
	}
	if (UPointLightComponent* Lamp = Residue.Get())
	{
		ResidueAge += Dt;
		const float Fade = 1.f - FMath::Clamp((Age - Cfg.N(TEXT("vanish.after_s"), 8.f)) / FMath::Max(Cfg.N(TEXT("vanish.duration_s"), 5.f), 0.1f), 0.f, 1.f);
		Lamp->SetIntensity(Cfg.N(TEXT("residue_energy"), 0.6f) * RemainCandela * FMath::Clamp(ResidueAge / FMath::Max(Cfg.N(TEXT("residue_fade_s"), 2.f), 0.01f), 0.f, 1.f) * (Boss.bFinalBoss ? 1.f : Fade));
	}
}

void FBSBossRemains::TickSmoke(ABSBossBase& Boss, float Dt)
{
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(&Boss);
	for (int32 I = 0; I < SmokeLeft.Num(); ++I)
	{
		const FString Row = FBSFlatJson::Key(TEXT("smoke"), I);
		const float From = Cfg.N(Row + TEXT(".from_s"), 0.f);
		const float For = FMath::Max(Cfg.N(Row + TEXT(".for_s"), 6.f), 0.1f);
		if (!Vfx || Age < From || Age > From + For)
		{
			continue;
		}
		SmokeLeft[I] -= Dt;
		if (SmokeLeft[I] > 0.f)
		{
			continue;
		}
		SmokeLeft[I] = Cfg.N(Row + TEXT(".every_s"), 0.3f);
		// Un os arraché reste, réduit à rien, sur son articulation : la fumée sort bien du moignon
		const FVector At = BoneAt(Boss, Cfg.Json.TextOr(Row + TEXT(".bone"), FString())) + FVector(0, 0, 10);
		const float K = (Age - From) / For;
		Vfx->Play(At, 3.f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Fx) { BSRemains::Puff(Sim, Fx, Cfg, Row, At, K); });
	}
}

void FBSBossRemains::TickLights(ABSBossBase& Boss)
{
	const float U = Age - Cfg.N(TEXT("lights_off.at_s"), 0.3f);
	if (U < 0.f)
	{
		return;
	}
	if (!bGlowsFound)
	{
		bGlowsFound = true;
		if (USkeletalMeshComponent* Mesh = Boss.GetMesh())
		{
			for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
			{
				if (UMaterialInstanceDynamic* Mid = Mesh->GetMaterial(Slot) ? Mesh->CreateDynamicMaterialInstance(Slot) : nullptr)
				{
					FGlow Glow;
					Glow.Look = Mid;
					Glow.Full = Mid->K2_GetScalarParameterValue(BSBossRemainsDetail::GlowParam);
					Glows.Add(Glow);
				}
			}
		}
		TArray<ULightComponent*> Lamps;
		Boss.GetComponents(Lamps);
		for (ULightComponent* Lamp : Lamps)
		{
			FGlow Glow;
			Glow.Lamp = Lamp;
			Glow.Full = Lamp->Intensity;
			Glows.Add(Glow);
		}
	}
	const float FlickerS = Cfg.N(TEXT("lights_off.flicker_s"), 0.7f);
	const float FadeS = Cfg.N(TEXT("lights_off.fade_s"), 0.5f);
	const float Level = BSRemains::LightLevel(U, Cfg.I(TEXT("lights_off.flicker"), 3), FlickerS, FadeS);
	for (const FGlow& Glow : Glows)
	{
		if (UMaterialInstanceDynamic* Mid = Glow.Look.Get())
		{
			Mid->SetScalarParameterValue(BSBossRemainsDetail::GlowParam, Glow.Full * Level);
		}
		if (ULightComponent* Lamp = Glow.Lamp.Get())
		{
			Lamp->SetIntensity(Glow.Full * Level);
		}
	}
	bDark = U >= FlickerS + FadeS;
}

void FBSBossRemains::TickRope(ABSBossBase& Boss, float Dt)
{
	USkeletalMeshComponent* Mesh = Boss.GetMesh();
	UBSClipAnimInstance* Anim = Mesh ? Cast<UBSClipAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
	if (!Anim)
	{
		return;
	}
	const auto Holder = [this, Mesh]()
	{
		const FTransform Hand = Mesh->GetBoneTransform(GripBone);
		FBSRopeGrip::FHolder Out;
		Out.At = Hand.GetLocation();
		Out.X = Hand.GetRotation().RotateVector(FVector(1, 0, 0));
		Out.Y = Hand.GetRotation().RotateVector(FVector(0, 1, 0));
		Out.Z = Hand.GetRotation().RotateVector(FVector(0, 0, 1));
		return Out;
	};
	if (!bRopeTried)
	{
		bRopeTried = true;
		FBSVfxSheet Chain;
		Chain.Take(Cfg.Json, TEXT("chain_ground"), TEXT("chain_ground"));
		TArray<FVector> Joints;
		for (const TCHAR* Link : {TEXT("chaine_1"), TEXT("chaine_2"), TEXT("chaine_3"), TEXT("chaine_4"), TEXT("crochet")})
		{
			const FName Bone = BoneNamed(Boss, Link);
			if (Bone.IsNone())
			{
				return;
			}
			RopeBones.Add(Bone);
			Joints.Add(Mesh->GetBoneLocation(Bone));
		}
		GripBone = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().GetParentIndex(Mesh->GetBoneIndex(RopeBones[0]));
		if (GripBone == INDEX_NONE)
		{
			return;
		}
		Grip.Take(Holder(), Joints[0]);
		// Bout du crochet, dans le prolongement du dernier maillon
		Joints.Add(Joints.Last() + (Joints.Last() - Joints[Joints.Num() - 2]).GetSafeNormal() * static_cast<double>(Chain.N(TEXT("end_length"), 0.3f) * BSBossRemainsDetail::MetreCm));
		Rope.Start(Joints, Chain);
	}
	if (!Rope.IsRunning())
	{
		return;
	}
	Rope.Step(Grip.Where(Holder()), Dt, static_cast<double>(FloorZ));
	FBSBoneRope Laid;
	Laid.Bones = RopeBones;
	const FTransform Space = Mesh->GetComponentTransform();
	for (const FVector& Point : Rope.Points)
	{
		Laid.Points.Add(Space.InverseTransformPosition(Point));
	}
	Anim->SetRope(Laid);
}

void FBSBossRemains::HitGround(ABSBossBase& Boss)
{
	const bool bCrater = Cfg.Json.Has(TEXT("crater.at_s"));
	const FString Block = bCrater ? TEXT("crater") : TEXT("puddle");
	if (!Cfg.Json.Has(Block + TEXT(".at_s")))
	{
		bGround = true;
		return;
	}
	// Un corps qui tombe de son poids creuse le sol quand il le touche pour de bon
	if (bFalls ? NumLandings() < MaxLandings : Age < Cfg.N(Block + TEXT(".at_s"), 1.5f))
	{
		return;
	}
	bGround = true;
	const FVector Middle = BoneAt(Boss, Cfg.Json.TextOr(Block + TEXT(".bone"), FString()));
	const FVector Ground(Middle.X, Middle.Y, static_cast<double>(FloorZ));
	const float LifeS = (GoneS() - Age) * (Boss.bFinalBoss ? 3.f : 1.f);
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(&Boss))
	{
		Vfx->Play(Ground, LifeS, [&](FBSVfxSim& Sim, const FBSVfxConfig& Fx)
		{
			if (bCrater)
			{
				BSRemains::Crash(Sim, Fx, Cfg, Ground, LifeS);
			}
			else
			{
				BSRemains::Splash(Sim, Fx, Cfg, Middle, Ground, LifeS);
			}
		});
	}
	if (bCrater)
	{
		Boss.OnShake.Broadcast(Cfg.N(TEXT("crater.shake"), 1.f));
	}
	BSBossRemainsDetail::Ring(Boss, Cfg.Json.TextOr(Block + TEXT(".sound"), FString()), Ground);
}

bool FBSBossRemains::TickVanish(ABSBossBase& Boss)
{
	const float After = Cfg.N(TEXT("vanish.after_s"), 8.f);
	const float DurationS = FMath::Max(Cfg.N(TEXT("vanish.duration_s"), 5.f), 0.1f);
	if (Boss.bFinalBoss || !Cfg.Json.Has(TEXT("vanish.after_s")) || Age < After)
	{
		return false; // le dernier plan de la partie montre la dépouille du boss final
	}
	USkeletalMeshComponent* Mesh = Boss.GetMesh();
	const float K = (Age - After) / DurationS;
	if (!Skin.IsWorn() && Mesh)
	{
		Look = FBSDissolveSkin::SharedLook();
		Look.DurationS = DurationS;
		Look.HeightM = Cfg.N(TEXT("vanish.height_m"), 3.f);
		// Un boss s'éteint à sa couleur : le blanc chaud commun aux ennemis ordinaires l'effaçait sur un si grand liseré
		Look.HotTint = 0.f; // un boss dose la sienne
		Look.Hot = BSVfxMath::Mix(Look.Hot, Edge, FMath::Clamp(Cfg.N(TEXT("vanish.hot_tint"), 0.f), 0.f, 1.f));
		Look.EdgeEnergy = Cfg.N(TEXT("vanish.edge_energy"), Look.EdgeEnergy);
		if (Skin.Wear(*Mesh, Look, Edge))
		{
			for (const FPart& Part : Parts)
			{
				UMeshComponent* Copy = Part.Mesh.Get();
				for (int32 Slot = 0; Copy && Slot < Mesh->GetNumMaterials(); ++Slot)
				{
					Copy->SetMaterial(Slot, Mesh->GetMaterial(Slot));
				}
			}
		}
	}
	if (Skin.IsWorn())
	{
		Skin.Set(*Mesh, K);
		Breath.Tick(Boss, *Mesh, Look, Edge, K, &Skin);
	}
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(&Boss); Vfx && K < 0.95f && (Age - After) >= static_cast<float>(Veils) * Cfg.N(TEXT("vanish.smoke_every_s"), 0.18f))
	{
		++Veils;
		const FVector Feet(Boss.GetActorLocation().X, Boss.GetActorLocation().Y, static_cast<double>(FloorZ));
		Vfx->Play(Feet, 3.f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Fx) { BSRemains::Veil(Sim, Fx, Cfg, Feet, Veils); });
	}
	return K >= 1.f;
}

bool FBSBossRemains::Tick(ABSBossBase& Boss, float Dt)
{
	Age += Dt;
	LoadNextPiece();
	if (!bBurst && Age >= Cfg.N(TEXT("at_s"), 1.3f))
	{
		Burst(Boss);
	}
	if (bBurst)
	{
		TickParts(Boss, Dt);
	}
	if (bFalls)
	{
		TickFall(Boss, Dt);
	}
	TickSmoke(Boss, Dt);
	if (!bDark && Cfg.Json.Has(TEXT("lights_off.at_s")))
	{
		TickLights(Boss);
	}
	if (Cfg.Json.Has(TEXT("chain_ground.at_s")) && Age >= Cfg.N(TEXT("chain_ground.at_s"), 0.3f))
	{
		TickRope(Boss, Dt);
	}
	if (!bGround)
	{
		HitGround(Boss);
	}
	return TickVanish(Boss);
}
