#include "Presentation/BSBossChain.h"

#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Bosses/BSContremaitre.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/PackageName.h"
#include "Presentation/BSBossRemains.h"
#include "Presentation/BSClipAnimInstance.h"
#include "Vfx/BSVfxWorld.h"

namespace BSBossChainDetail
{
	constexpr double ModelCm = 100.0;

	UStaticMesh* FindLink(const FString& Boss, const FString& Bone)
	{
		const FString Folder = FString::Printf(TEXT("/Game/BestSlayer/Models/bosses/bos_%s_maillon/"), *Boss);
		const FString Asset = TEXT("SM_") + Bone;
		return FPackageName::DoesPackageExist(Folder + Asset) ? LoadObject<UStaticMesh>(nullptr, *(Folder + Asset + TEXT(".") + Asset)) : nullptr;
	}
}

bool FBSBossChain::Begin(ABSBossBase& Boss, const FBSFlatJson& BossJson)
{
	using namespace BSBossChainDetail;
	const FString Id = Boss.BossId.ToString();
	USkeletalMeshComponent* Body = Boss.GetMesh();
	if (!Body || !Body->GetSkeletalMeshAsset() || !BossJson.BoolOr(Id + TEXT(".chaine_vivante.enabled"), false))
	{
		return false;
	}
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	const TArray<FTransform> Pose = FBSBossRemains::RestPose(Skeleton);
	const double Scale = Body->GetComponentScale().Z;
	const FString LinkName = BossJson.TextOr(Id + TEXT(".grappin_chaine.link_bone"), TEXT("chaine_3"));
	FBSChainShape Shape;
	double Along = 0.0;
	for (const FString& Name : BossJson.Texts(Id + TEXT(".grappin_chaine.bones")))
	{
		const FName Bone = FBSBossRemains::BoneNamed(Boss, Name);
		const int32 Index = Bone.IsNone() ? INDEX_NONE : Body->GetBoneIndex(Bone);
		if (!Pose.IsValidIndex(Index) || Skeleton.GetParentIndex(Index) == INDEX_NONE)
		{
			return false;
		}
		if (Rest.Num() > 0) { Along += (Pose[Index].GetLocation() - Rest.Last().GetLocation()).Size() * Scale; }
		if (Name == LinkName) { LinkBone = Bones.Num(); }
		Bones.Add(Bone);
		Rest.Add(Pose[Index]);
		Shape.Offsets.Add(Along);
	}
	if (!Shape.IsValid())
	{
		return false;
	}
	Shape.EndCm = static_cast<double>(BossJson.NumberOr(Id + TEXT(".chaine_vivante.end_length"), 0.3f)) * ModelCm * Scale;
	Shape.ReachCm = static_cast<double>(BossJson.NumberOr(Id + TEXT(".grappin_chaine.hook_reach"), 0.3f)) * ModelCm * Scale;
	Shape.TailCm = static_cast<double>(BossJson.NumberOr(Id + TEXT(".grappin_chaine.last_link"), 0.f)) * ModelCm * Scale;
	const int32 Hand = Skeleton.GetParentIndex(Body->GetBoneIndex(Bones[0]));
	Grip = Skeleton.GetBoneName(Hand);
	GripAt = Pose[Hand].InverseTransformPosition(Rest[0].GetLocation());
	for (int32 I = 0; I < BossJson.ArrayNum(Id + TEXT(".chaine_vivante.collisions")); ++I)
	{
		const FString Row = FBSFlatJson::Key(Id + TEXT(".chaine_vivante.collisions"), I);
		FLeg Leg;
		Leg.From = FBSBossRemains::BoneNamed(Boss, BossJson.TextOr(Row + TEXT(".bone"), FString()));
		Leg.To = FBSBossRemains::BoneNamed(Boss, BossJson.TextOr(Row + TEXT(".to"), FString()));
		Leg.RadiusCm = static_cast<double>(BossJson.NumberOr(Row + TEXT(".radius"), 0.2f)) * ModelCm * Scale;
		if (!Leg.From.IsNone() && !Leg.To.IsNone()) { Legs.Add(Leg); }
	}
	for (int32 I = 0; I < BossJson.ArrayNum(Id + TEXT(".grappin_chaine.hot_edge")); ++I)
	{
		const TArray<float> P = BossJson.Numbers(FBSFlatJson::Key(Id + TEXT(".grappin_chaine.hot_edge"), I));
		if (P.Num() == 3) { HotEdge.Add(FVector(static_cast<double>(P[0]), static_cast<double>(P[1]), static_cast<double>(P[2])) * (ModelCm * Scale)); }
	}
	SparkCm = BossJson.NumberOr(Id + TEXT(".chaine_vivante.sparks_ms"), 0.f) * static_cast<float>(ModelCm);
	Sim.Setup(Shape, BossJson, Id);
	Mesh = Body;
	if (BossJson.BoolOr(Id + TEXT(".grappin_chaine.enabled"), true) && Boss.IsA<ABSContremaitre>())
	{
		Link.Reset(FindLink(Id, LinkName));
		if (!Link.IsValid())
		{
			UE_LOG(LogBestSlayer, Warning, TEXT("Chaîne de %s : bos_%s_maillon/SM_%s absent, le lancer garde la chaîne dessinée (relancer matin.ps1 -Retour)"), *Id, *Id, *LinkName);
		}
	}
	return true;
}

FQuat FBSBossChain::TurnOf(int32 Bone) const
{
	const USkeletalMeshComponent* Body = Mesh.Get();
	const FTransform Now = Body->GetBoneTransform(Body->GetBoneIndex(Bones[Bone]));
	return (Now.GetRotation() * Rest[Bone].GetRotation().Inverse()).GetNormalized();
}

void FBSBossChain::Tick(ABSBossBase& Boss, float Dt)
{
	USkeletalMeshComponent* Body = Mesh.Get();
	UBSClipAnimInstance* Anim = Body ? Cast<UBSClipAnimInstance>(Body->GetAnimInstance()) : nullptr;
	if (!Anim || Boss.IsHidden())
	{
		return;
	}
	const FTransform Space = Body->GetComponentTransform();
	ShowCopies(Boss);

	FBSChainInput In;
	In.Hand = Body->GetBoneTransform(Body->GetBoneIndex(Grip)).TransformPosition(GripAt);
	In.FloorZ = Boss.GetActorLocation().Z - static_cast<double>(Boss.GetSimpleCollisionHalfHeight());
	if (const ABSVfxWorld* Vfx = ABSVfxWorld::Find(&Boss))
	{
		In.FloorZ = FMath::Min(In.FloorZ, Vfx->GroundUnder(In.Hand).Z); // en plein saut, le sol reste en bas
	}
	for (const FLeg& Leg : Legs)
	{
		FBSChainPost Post;
		Post.A = Body->GetBoneLocation(Leg.From);
		Post.B = Body->GetBoneLocation(Leg.To);
		Post.RadiusCm = Leg.RadiusCm;
		In.Posts.Add(Post);
	}
	const ABSContremaitre* Foreman = ShowsThrow() && !Boss.IsDead() ? Cast<ABSContremaitre>(&Boss) : nullptr;
	if (Foreman && Foreman->GetHookStep() != EBSHookStep::None)
	{
		const EBSHookStep Step = Foreman->GetHookStep();
		In.bThrown = true;
		In.Hook = Foreman->GetHookPoint();
		In.bFlying = Step == EBSHookStep::Fly;
		In.bTaut = Step == EBSHookStep::Pull;
		In.bPlanted = Step == EBSHookStep::Anchored;
	}
	else if (Foreman && Foreman->IsWhirling())
	{
		In.bThrown = In.bTaut = true;
		In.Hook = Foreman->GetWhirlPoint();
	}
	In.bCalm = Boss.IsDead() || Boss.GetBossState() == EBSBossState::Stunned;
	Sim.Tick(In, Dt);

	FBSBoneRope Rope;
	Rope.Bones = Bones;
	for (const FVector& Joint : Sim.GetJoints()) { Rope.Points.Add(Space.InverseTransformPosition(Joint)); }
	BiteShare = FMath::Clamp(BiteShare + static_cast<double>(Dt) * (Sim.IsOut() ? 8.0 : -4.0), 0.0, 1.0);
	if (HotEdge.Num() > 0 && BiteShare > 0.0)
	{
		// La pointe mord vers le sol ; au moulinet elle va devant
		const FVector Course = Sim.GetJoints().Last() - HookWas;
		const bool bWhirls = Foreman && Foreman->IsWhirling() && Course.Size() > 1.0;
		Rope.Prong = Rest.Last().GetRotation().Inverse().RotateVector(HotEdge[0].GetSafeNormal());
		Rope.ProngTo = Space.GetRotation().Inverse().RotateVector(bWhirls ? Course.GetSafeNormal() : FVector(0, 0, -1));
		Rope.ProngShare = BiteShare;
	}
	HookWas = Sim.GetJoints().Last();
	Anim->SetRope(Rope);
	// Le corps montrera cette chaîne à la prochaine image : ses copies et sa lueur l'attendent
	LaidLinks.Reset();
	for (const FBSChainLink& One : Sim.GetLinks())
	{
		FBSChainLink Local;
		Local.At = Space.InverseTransformPosition(One.At);
		Local.Dir = Space.GetRotation().Inverse().RotateVector(One.Dir);
		LaidLinks.Add(Local);
	}
	LaidPath.Reset();
	for (const FVector& Point : Sim.GetPath()) { LaidPath.Add(Space.InverseTransformPosition(Point)); }
	Scrape(Boss, static_cast<float>(In.FloorZ), Dt);
}

void FBSBossChain::ShowCopies(ABSBossBase& Boss)
{
	USkeletalMeshComponent* Body = Mesh.Get();
	UStaticMesh* Solid = Link.Get();
	const int32 Wanted = Solid ? LaidLinks.Num() : 0;
	const FTransform Space = Body->GetComponentTransform();
	const FQuat Now = TurnOf(LinkBone);
	const FVector Along = Now.RotateVector((Rest[LinkBone + 1].GetLocation() - Rest[LinkBone].GetLocation()).GetSafeNormal());
	for (int32 I = 0; I < FMath::Max(Wanted, Copies.Num()); ++I)
	{
		if (I >= Copies.Num())
		{
			UStaticMeshComponent* Fresh = NewObject<UStaticMeshComponent>(&Boss);
			Fresh->SetMobility(EComponentMobility::Movable);
			Fresh->SetStaticMesh(Solid);
			Fresh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Fresh->SetLightingChannels(true, true, Body->LightingChannels.bChannel2); // éclairé comme son corps
			Fresh->RegisterComponent();
			Copies.Add(Fresh);
		}
		UStaticMeshComponent* Copy = Copies[I].Get();
		if (!Copy)
		{
			continue;
		}
		Copy->SetVisibility(I < Wanted);
		if (I < Wanted)
		{
			// Même roulis que les maillons du corps : la chaîne reste une seule chaîne d'un bout à l'autre
			const FVector Dir = Space.GetRotation().RotateVector(LaidLinks[I].Dir).GetSafeNormal();
			const FQuat Turn = (FQuat::FindBetweenNormals(Along, Dir) * Now).GetNormalized();
			Copy->SetMaterial(0, Body->GetMaterial(0));
			Copy->SetWorldTransform(FTransform(Turn, Space.TransformPosition(LaidLinks[I].At), Body->GetComponentScale()));
		}
	}
}

void FBSBossChain::Shown(TArray<FVector>& OutPath, TArray<FVector>& OutEdge) const
{
	OutPath.Reset();
	OutEdge.Reset();
	const USkeletalMeshComponent* Body = Mesh.Get();
	if (!Body || LaidPath.Num() == 0)
	{
		return;
	}
	const FTransform Space = Body->GetComponentTransform();
	for (const FVector& Point : LaidPath) { OutPath.Add(Space.TransformPosition(Point)); }
	const FQuat Turn = TurnOf(Bones.Num() - 1);
	const FVector Ring = Body->GetBoneLocation(Bones.Last());
	for (const FVector& Point : HotEdge) { OutEdge.Add(Ring + Turn.RotateVector(Point)); }
}

void FBSBossChain::Scrape(ABSBossBase& Boss, float FloorZ, float Dt)
{
	SparkIn -= Dt;
	const float Speed = static_cast<float>(Sim.GetScrape());
	ABSVfxWorld* Vfx = SparkCm > 0.f && Speed > SparkCm && SparkIn <= 0.f ? ABSVfxWorld::Find(&Boss) : nullptr;
	if (!Vfx)
	{
		return;
	}
	SparkIn = 0.05f;
	const FVector At(Sim.GetJoints().Last().X, Sim.GetJoints().Last().Y, static_cast<double>(FloorZ) + 6.0);
	const float K = FMath::Clamp(Speed / SparkCm - 1.f, 0.f, 1.f);
	Vfx->Sustain(FloorZ, [&](FBSVfxSim& Fx, const FBSVfxConfig& Cfg)
	{
		// Peu et bas : le fer traîne, il ne menace pas (aucune lueur de danger)
		FBSVfxEmit E;
		E.Count = 1 + FMath::RoundToInt(2.f * K);
		E.Speed = 0.35f + 0.35f * K;
		E.Size = 0.6f;
		E.Life = 0.5f;
		Fx.Burst(Cfg.Bursts.Sparks, E, At, FVector(0, 0, 1), Cfg.Metal);
	});
}

void FBSBossChain::End()
{
	for (const TWeakObjectPtr<UStaticMeshComponent>& Copy : Copies)
	{
		if (Copy.IsValid()) { Copy->DestroyComponent(); }
	}
	Copies.Reset();
	LaidLinks.Reset();
	LaidPath.Reset();
}
