#include "Presentation/BSClipAnimInstance.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/BSBossGesture.h"
#include "BoneContainer.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Presentation/BSClipRules.h"

void FBSClipAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (UBSClipAnimInstance* Player = Cast<UBSClipAnimInstance>(InAnimInstance))
	{
		// Avant la copie : la place du corps et sa vitesse sont celles de cette image, sinon les pieds tenus traînent d'une image
		FBSBodyDriver& Body = Player->Body();
		Body.SetRefused(Living.IsRefused());
		Body.Tick(Player->GetSkelMeshComponent(), DeltaSeconds);
		Living.bActive = Body.IsWanted();
		if (Living.bActive)
		{
			Living.Setup = Body.Setup;
			Living.Gait = Body.Gait;
			Living.Input = Body.Input;
			Living.PendingS += DeltaSeconds;
			Body.Feet = Living.Pose.GetFeet(); // la pose précédente est finie : rien ne tourne sur le fil d'animation ici
		}
		Clips = Player->GetClips();
		Living.Input.TrackS = Clips.Num() > 0 ? static_cast<double>(Clips.Last().Time + Clips.Last().Over) : 0.0;
		Fades = Player->GetFades();
		FlinchAxis = Player->GetFlinchAxis();
		FlinchAngle = Player->GetFlinchAngle();
		Spins = Player->GetSpins();
		Gesture = Player->GetGesture();
		Rope = Player->GetRope();
		Lay = Player->GetLay();
		if (ArmPairs.Num() != Player->GetArmPairs().Num())
		{
			ArmPairs = Player->GetArmPairs();
		}
		if (FlinchBones.Num() != Player->GetFlinchBones().Num())
		{
			FlinchBones = Player->GetFlinchBones();
		}
	}
}

namespace
{
	/** Pose de Clip à son temps courant dans Output ; faux s'il n'y a pas de séquence. */
	bool ExtractPose(const FBSClipPlayback& Clip, FPoseContext& Output)
	{
		const UAnimSequence* Sequence = Clip.Sequence;
		if (!Sequence)
		{
			return false;
		}
		FAnimExtractContext Context;
		Context.CurrentTime = static_cast<double>(Clip.Time);
		Context.bExtractRootMotion = false;
		Context.bLooping = Clip.bLoop;
		FAnimationPoseData PoseData(Output);
		Sequence->GetAnimationPose(PoseData, Context);
		return true;
	}

	/** Penche chaque os de sa part d'Angle autour d'Axis (repère du maillage) ; les parts s'ajoutent le long du buste. */
	void TiltBones(FCompactPose& Pose, const TArray<TPair<FName, float>>& Shares, const FVector& Axis, float Angle)
	{
		FCSPose<FCompactPose> Original;
		Original.InitPose(Pose);
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		for (const TPair<FName, float>& Share : Shares)
		{
			const int32 PoseIndex = Bones.GetPoseBoneIndexForBoneName(Share.Key);
			if (PoseIndex == INDEX_NONE)
			{
				continue;
			}
			const FCompactPoseBoneIndex Bone = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(PoseIndex));
			if (!Bone.IsValid() || Bone.IsRootBone())
			{
				continue;
			}
			// Rotation du maillage ramenée dans le repère du parent : Pg⁻¹ · Tilt · Pg · Local
			const FQuat Parent = Original.GetComponentSpaceTransform(Bones.GetParentBoneIndex(Bone)).GetRotation();
			const FQuat Tilt(Axis, static_cast<double>(Angle * Share.Value));
			Pose[Bone].SetRotation((Parent.Inverse() * Tilt * Parent * Pose[Bone].GetRotation()).GetNormalized());
		}
	}
}

namespace
{
	/** Tourne chaque os sur lui-même, autour de son axe et de son centre propres. */
	void SpinBones(FCompactPose& Pose, const TArray<FBSBoneSpin>& Spins)
	{
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		for (const FBSBoneSpin& Spin : Spins)
		{
			const int32 PoseIndex = Bones.GetPoseBoneIndexForBoneName(Spin.Bone);
			if (PoseIndex == INDEX_NONE)
			{
				continue;
			}
			const FCompactPoseBoneIndex Bone = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(PoseIndex));
			if (Bone.IsValid())
			{
				const FTransform Turn = FTransform(Spin.Center * -1.0) * FTransform(FQuat(Spin.Axis, static_cast<double>(Spin.Angle))) * FTransform(Spin.Center);
				Pose[Bone] = Turn * Pose[Bone];
			}
		}
	}
}

namespace
{
	/**
	 * Échange les poses des deux bras, vues dans un miroir en travers du corps. On reflète l'écart de chaque os à la pose
	 * de repos (bras en T, symétrique), dans le repère du maillage : l'orientation propre des os ne compte pas.
	 */
	void MirrorArms(FCompactPose& Pose, const TArray<TPair<FName, FName>>& Pairs)
	{
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		FCompactPose Rest;
		Rest.SetBoneContainer(&Bones);
		Rest.ResetToRefPose();
		FCSPose<FCompactPose> RestSpace;
		RestSpace.InitPose(Rest);
		FCSPose<FCompactPose> PoseSpace;
		PoseSpace.InitPose(Pose);
		const auto Find = [&Bones](const FName& Name)
		{
			const int32 PoseIndex = Bones.GetPoseBoneIndexForBoneName(Name);
			return PoseIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(PoseIndex));
		};
		FVector Side = FVector::ZeroVector;
		TMap<int32, FQuat> Turned;
		for (const TPair<FName, FName>& Pair : Pairs)
		{
			const FCompactPoseBoneIndex Bone = Find(Pair.Key);
			const FCompactPoseBoneIndex Other = Find(Pair.Value);
			if (!Bone.IsValid() || !Other.IsValid() || Bone.IsRootBone())
			{
				continue;
			}
			if (Side.IsNearlyZero())
			{
				Side = (RestSpace.GetComponentSpaceTransform(Bone).GetLocation() - RestSpace.GetComponentSpaceTransform(Other).GetLocation()).GetSafeNormal();
			}
			const FQuat Turn = PoseSpace.GetComponentSpaceTransform(Other).GetRotation() * RestSpace.GetComponentSpaceTransform(Other).GetRotation().Inverse();
			const FVector Axis = BSClipRules::MirrorAxis(FVector(Turn.X, Turn.Y, Turn.Z), Side);
			const FQuat Wanted = (FQuat(Axis.X, Axis.Y, Axis.Z, Turn.W) * RestSpace.GetComponentSpaceTransform(Bone).GetRotation()).GetNormalized();
			const FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(Bone);
			const FQuat* ParentTurned = Turned.Find(Parent.GetInt());
			const FQuat ParentTurn = ParentTurned ? *ParentTurned : PoseSpace.GetComponentSpaceTransform(Parent).GetRotation();
			Pose[Bone].SetRotation((ParentTurn.Inverse() * Wanted).GetNormalized());
			Turned.Add(Bone.GetInt(), Wanted);
		}
	}
}

namespace
{
	/** Tourne chaque maillon vers le suivant ; les maillons gardent leur longueur, donnée par la corde. */
	void LayRope(FCompactPose& Pose, const FBSBoneRope& Rope)
	{
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		FCSPose<FCompactPose> Space;
		Space.InitPose(Pose);
		TArray<FCompactPoseBoneIndex> Links;
		for (const FName& Name : Rope.Bones)
		{
			const int32 PoseIndex = Bones.GetPoseBoneIndexForBoneName(Name);
			const FCompactPoseBoneIndex Bone = PoseIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(PoseIndex));
			if (!Bone.IsValid() || Bone.IsRootBone())
			{
				return;
			}
			Links.Add(Bone);
		}
		if (Links.Num() < 2 || Rope.Points.Num() != Links.Num() + 1)
		{
			return;
		}
		TArray<FTransform> Now;
		for (const FCompactPoseBoneIndex& Bone : Links)
		{
			Now.Add(Space.GetComponentSpaceTransform(Bone));
		}
		// Le premier maillon reste dans la main animée : la corde, elle, a une image de retard
		TArray<FVector> Points = Rope.Points;
		Points[0] = Now[0].GetLocation();
		TArray<FTransform> Laid;
		for (int32 I = 0; I < Links.Num(); ++I)
		{
			const int32 From = FMath::Min(I, Links.Num() - 2);
			const FVector Old = (Now[From + 1].GetLocation() - Now[From].GetLocation()).GetSafeNormal();
			const FVector New = (Points[I + 1] - Points[I]).GetSafeNormal();
			const FQuat Turn = Old.IsNearlyZero() || New.IsNearlyZero() ? FQuat::Identity : FQuat::FindBetweenNormals(Old, New);
			Laid.Add(FTransform((Turn * Now[I].GetRotation()).GetNormalized(), Points[I], Now[I].GetScale3D()));
		}
		if (Rope.ProngShare > 0.0)
		{
			// Le crochet roule sur la chaîne pour mordre du bon côté
			FTransform& Hook = Laid.Last();
			const FVector Axis = (Points.Last() - Points[Points.Num() - 2]).GetSafeNormal();
			const auto Across = [&Axis](const FVector& V) { return (V - Axis * FVector::DotProduct(V, Axis)).GetSafeNormal(); };
			const FVector Has = Across(Hook.GetRotation().RotateVector(Rope.Prong));
			const FVector Wants = Across(Rope.ProngTo);
			if (!Has.IsNearlyZero() && !Wants.IsNearlyZero())
			{
				const double Angle = FMath::Atan2(FVector::DotProduct(FVector::CrossProduct(Has, Wants), Axis), FVector::DotProduct(Has, Wants));
				Hook.SetRotation((FQuat(Axis, Angle * Rope.ProngShare) * Hook.GetRotation()).GetNormalized());
			}
		}
		for (int32 I = 0; I < Links.Num(); ++I)
		{
			const FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(Links[I]);
			const FTransform Holder = I > 0 && Parent == Links[I - 1] ? Laid[I - 1] : Space.GetComponentSpaceTransform(Parent);
			Pose[Links[I]] = Laid[I].GetRelativeTransform(Holder);
		}
	}
}

namespace
{
	/** Pose chaque os de la chute à sa place dans le maillage ; ceux qu'elle ne tient pas gardent leur angle sur leur parent. */
	void LayBody(FCompactPose& Pose, const FBSBoneLay& Lay)
	{
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		TMap<int32, int32> Held;
		for (int32 I = 0; I < Lay.Bones.Num() && I < Lay.Places.Num(); ++I)
		{
			const int32 PoseIndex = Bones.GetPoseBoneIndexForBoneName(Lay.Bones[I]);
			const FCompactPoseBoneIndex Bone = PoseIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(PoseIndex));
			if (Bone.IsValid()) { Held.Add(Bone.GetInt(), I); }
		}
		TArray<FTransform> Placed; // les parents passent toujours avant leurs enfants
		for (const FCompactPoseBoneIndex Bone : Pose.ForEachBoneIndex())
		{
			const FTransform Holder = Bone.IsRootBone() ? FTransform::Identity : Placed[Bones.GetParentBoneIndex(Bone).GetInt()];
			if (const int32* At = Held.Find(Bone.GetInt()))
			{
				Placed.Add(Lay.Places[*At]);
				Pose[Bone] = Lay.Places[*At].GetRelativeTransform(Holder);
			}
			else
			{
				Placed.Add(Pose[Bone] * Holder);
			}
		}
	}
}

namespace
{
	void PoseGesture(FCompactPose& Pose, const FBSBodyGesture& Gesture)
	{
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		TArray<int32> Parents;
		for (const FCompactPoseBoneIndex Bone : Pose.ForEachBoneIndex()) { Parents.Add(Bone.IsRootBone() ? -1 : Bones.GetParentBoneIndex(Bone).GetInt()); }
		TArray<int32> Turned;
		for (const FName& Name : Gesture.Bones)
		{
			const int32 PoseIndex = Bones.GetPoseBoneIndexForBoneName(Name);
			Turned.Add(PoseIndex == INDEX_NONE ? -1 : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(PoseIndex)).GetInt());
		}
		TArray<FBSPoseBone> Locals;
		FBSBodyRunner::Read(Pose, Locals);
		BSBossGesturePose::Apply(Parents, Turned, Gesture.Turns, Gesture.Lift, Locals, Gesture.Moves, Gesture.Grows);
		FBSBodyRunner::Write(Locals, Pose);
	}
}

bool FBSClipAnimProxy::Evaluate(FPoseContext& Output)
{
	EvaluateClips(Output);
	if (Lay.Bones.Num() > 0)
	{
		LayBody(Output.Pose, Lay);
	}
	else
	{
		Living.Plant(Output);
	}
	EvaluateRope(Output);
	return true;
}

void FBSClipAnimProxy::EvaluateClips(FPoseContext& Output)
{
	bool bLiving = false;
	if (Living.bActive && Clips.Num() > 0 && ExtractPose(Clips.Last(), Output))
	{
		// Le clip en cours seul : le fondu se fait par inertie, depuis la pose affichée
		if (Clips.Last().bMirrorArms) { MirrorArms(Output.Pose, ArmPairs); }
		bLiving = Living.Blend(Output);
	}
	if (!bLiving)
	{
		if (Clips.Num() == 0 || !ExtractPose(Clips[0], Output))
		{
			Output.ResetToRefPose();
			return;
		}
		if (Clips[0].bMirrorArms) { MirrorArms(Output.Pose, ArmPairs); }
	}
	for (int32 I = 1; !bLiving && I < Clips.Num() && I < Fades.Num(); ++I)
	{
		// Fondus empilés : chaque clip recouvre la pose calculée en dessous, os par os (rotations normalisées)
		FPoseContext Next(Output);
		if (!ExtractPose(Clips[I], Next))
		{
			continue;
		}
		if (Clips[I].bMirrorArms)
		{
			MirrorArms(Next.Pose, ArmPairs);
		}
		for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
		{
			Output.Pose[Bone].BlendWith(Next.Pose[Bone], Fades[I].Alpha);
		}
	}
	if (FlinchAngle > KINDA_SMALL_NUMBER && FlinchBones.Num() > 0)
	{
		TiltBones(Output.Pose, FlinchBones, FlinchAxis, FlinchAngle);
	}
	if (Spins.Num() > 0)
	{
		SpinBones(Output.Pose, Spins);
	}
	if (Gesture.Bones.Num() > 0)
	{
		PoseGesture(Output.Pose, Gesture);
	}
}

void FBSClipAnimProxy::EvaluateRope(FPoseContext& Output) const
{
	if (Rope.Bones.Num() > 0)
	{
		LayRope(Output.Pose, Rope);
	}
}

void UBSClipAnimInstance::PlayClip(UAnimSequence* Sequence, bool bLoop, float BlendS, float Rate, float StartTime, bool bRestart)
{
	if (!Sequence)
	{
		return;
	}
	if (Sequence == GetCurrentClip() && !bRestart)
	{
		Clips.Last().Rate = Rate;
		Clips.Last().bLoop = bLoop;
		return;
	}
	FBSClipPlayback Clip;
	Clip.Sequence = Sequence;
	Clip.Time = FMath::Clamp(StartTime, 0.f, Sequence->GetPlayLength());
	Clip.Rate = Rate;
	Clip.bLoop = bLoop;
	Clips.Add(Clip);
	ClipRefs.Add(Sequence);
	Living.ClipChanged(Sequence->GetName(), BlendS);
	DropOldest(BSClipRules::PushFade(Fades, BlendS));
}

void UBSClipAnimInstance::SetGesture(const FBSBodyGesture& InGesture)
{
	Gesture = InGesture;
	Living.SetGesturing(Gesture.Bones.Num() > 0);
}

void UBSClipAnimInstance::SetRate(float Rate)
{
	if (Clips.Num() > 0)
	{
		Clips.Last().Rate = Rate;
	}
}

void UBSClipAnimInstance::DropOldest(int32 Count)
{
	for (int32 I = 0; I < Count; ++I)
	{
		Clips.RemoveAt(0);
		ClipRefs.RemoveAt(0);
	}
}

void UBSClipAnimInstance::SetMirrorArms(bool bOn)
{
	if (Clips.Num() == 0)
	{
		return;
	}
	Clips.Last().bMirrorArms = bOn;
	const USkeletalMeshComponent* Body = GetSkelMeshComponent();
	const USkeletalMesh* Asset = Body ? Body->GetSkeletalMeshAsset() : nullptr;
	if (!bOn || ArmPairs.Num() > 0 || !Asset)
	{
		return;
	}
	const FReferenceSkeleton& Skeleton = Asset->GetRefSkeleton(); // parents avant enfants
	for (int32 I = 0; I < Skeleton.GetNum(); ++I)
	{
		const FString Other = BSClipRules::OtherArmBone(Skeleton.GetBoneName(I).ToString());
		if (!Other.IsEmpty())
		{
			ArmPairs.Emplace(Skeleton.GetBoneName(I), FName(*Other));
		}
	}
}

void UBSClipAnimInstance::SetCurrentTime(float Time)
{
	if (Clips.Num() > 0)
	{
		Clips.Last().Time = FMath::Clamp(Time, 0.f, Clips.Last().Sequence->GetPlayLength());
		Clips.Last().Over = 0.f;
	}
}

bool UBSClipAnimInstance::IsCurrentFinished() const
{
	if (Clips.Num() == 0)
	{
		return false;
	}
	const FBSClipPlayback& Clip = Clips.Last();
	return !Clip.bLoop && Clip.Time >= Clip.Sequence->GetPlayLength() - KINDA_SMALL_NUMBER;
}

void UBSClipAnimInstance::Advance(FBSClipPlayback& Clip, float Dt) const
{
	if (!Clip.Sequence)
	{
		return;
	}
	const float Length = FMath::Max(Clip.Sequence->GetPlayLength(), KINDA_SMALL_NUMBER);
	BSClipRules::Advance(Clip.Time, Clip.Over, Dt * Clip.Rate * (Clip.bLoop ? Living.GetClipSign() : 1.f), Length, Clip.bLoop);
}

void UBSClipAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	for (FBSClipPlayback& Clip : Clips)
	{
		Advance(Clip, DeltaSeconds);
	}
	DropOldest(BSClipRules::AdvanceFades(Fades, DeltaSeconds));
}

FAnimInstanceProxy* UBSClipAnimInstance::CreateAnimInstanceProxy()
{
	return new FBSClipAnimProxy(this);
}

void UBSClipAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}
