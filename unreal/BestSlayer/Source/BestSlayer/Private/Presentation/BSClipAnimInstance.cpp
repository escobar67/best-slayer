#include "Presentation/BSClipAnimInstance.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimNodeBase.h"
#include "BoneContainer.h"
#include "BonePose.h"
#include "Presentation/BSClipRules.h"

void FBSClipAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (const UBSClipAnimInstance* Clips = Cast<UBSClipAnimInstance>(InAnimInstance))
	{
		From = Clips->GetFrom();
		To = Clips->GetTo();
		Alpha = Clips->GetAlpha();
		FlinchAxis = Clips->GetFlinchAxis();
		FlinchAngle = Clips->GetFlinchAngle();
		Spins = Clips->GetSpins();
		if (FlinchBones.Num() != Clips->GetFlinchBones().Num())
		{
			FlinchBones = Clips->GetFlinchBones();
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

bool FBSClipAnimProxy::Evaluate(FPoseContext& Output)
{
	if (!ExtractPose(To, Output))
	{
		Output.ResetToRefPose();
		return true;
	}
	if (Alpha < 1.f && From.Sequence)
	{
		// Fondu : la pose précédente cède la place à la nouvelle, os par os (rotations normalisées)
		FPoseContext Previous(Output);
		if (ExtractPose(From, Previous))
		{
			for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
			{
				FTransform Blended = Previous.Pose[Bone];
				Blended.BlendWith(Output.Pose[Bone], Alpha);
				Output.Pose[Bone] = Blended;
			}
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
	return true;
}

void UBSClipAnimInstance::PlayClip(UAnimSequence* Sequence, bool bLoop, float BlendS, float Rate, float StartTime, bool bRestart)
{
	if (!Sequence)
	{
		return;
	}
	if (Sequence == To.Sequence && !bRestart)
	{
		To.Rate = Rate;
		To.bLoop = bLoop;
		return;
	}
	// Fondu depuis la pose affichée : si un fondu était en cours, on repart du clip qui dominait
	From = (Alpha >= 0.5f || !From.Sequence) ? To : From;
	FromRef = From.Sequence;
	To.Sequence = Sequence;
	To.Time = FMath::Clamp(StartTime, 0.f, Sequence->GetPlayLength());
	To.Rate = Rate;
	To.bLoop = bLoop;
	ToRef = Sequence;
	BlendTime = From.Sequence ? FMath::Max(BlendS, 0.f) : 0.f;
	BlendElapsed = 0.f;
	Alpha = BSClipRules::BlendAlpha(0.f, BlendTime);
}

void UBSClipAnimInstance::SetCurrentTime(float Time)
{
	if (To.Sequence)
	{
		To.Time = FMath::Clamp(Time, 0.f, To.Sequence->GetPlayLength());
	}
}

bool UBSClipAnimInstance::IsCurrentFinished() const
{
	return To.Sequence && !To.bLoop && To.Time >= To.Sequence->GetPlayLength() - KINDA_SMALL_NUMBER;
}

void UBSClipAnimInstance::Advance(FBSClipPlayback& Clip, float Dt)
{
	if (!Clip.Sequence)
	{
		return;
	}
	const float Length = FMath::Max(Clip.Sequence->GetPlayLength(), KINDA_SMALL_NUMBER);
	Clip.Time += Dt * Clip.Rate;
	if (Clip.bLoop)
	{
		Clip.Time = FMath::Fmod(Clip.Time, Length);
		if (Clip.Time < 0.f)
		{
			Clip.Time += Length;
		}
	}
	else
	{
		Clip.Time = FMath::Clamp(Clip.Time, 0.f, Length);
	}
}

void UBSClipAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	Advance(To, DeltaSeconds);
	if (Alpha < 1.f)
	{
		Advance(From, DeltaSeconds);
		BlendElapsed += DeltaSeconds;
		Alpha = BSClipRules::BlendAlpha(BlendElapsed, BlendTime);
		if (Alpha >= 1.f)
		{
			From = FBSClipPlayback();
			FromRef = nullptr;
		}
	}
}

FAnimInstanceProxy* UBSClipAnimInstance::CreateAnimInstanceProxy()
{
	return new FBSClipAnimProxy(this);
}

void UBSClipAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}
