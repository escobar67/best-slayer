#include "Hero/Control/BSHeroPoseAnimInstance.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "BoneContainer.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkinnedAsset.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Hero/Control/BSHeroDress.h"

namespace
{
	FBSPoseBone HeroPoseBoneOf(const FTransform& T)
	{
		FBSPoseBone Out;
		const FQuat Q = T.GetRotation();
		Out.Rot = FBSPoseQuat(Q.X, Q.Y, Q.Z, Q.W);
		Out.Pos = T.GetLocation();
		Out.Scale = T.GetScale3D().X;
		return Out;
	}

	FTransform HeroTransformOf(const FBSPoseBone& B)
	{
		const FQuat Q(B.Rot.X, B.Rot.Y, B.Rot.Z, B.Rot.W);
		return FTransform(Q.GetNormalized(), B.Pos, FVector(B.Scale));
	}

	/** Une pose restée longtemps sans calcul (hors écran) reprend sans à-coup. */
	constexpr float HeroPoseMaxStepS = 0.1f;
	/** Au-delà, le corps n'était pas calculé (hors écran) : l'étoffe doit savoir combien de temps a passé. */
	constexpr double HeroPoseAwayS = 0.3;
}

void FBSHeroPoseProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FBSClipAnimProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (const UBSHeroPoseAnimInstance* Hero = Cast<UBSHeroPoseAnimInstance>(InAnimInstance))
	{
		HeroSetup = Hero->GetSetup();
		HeroStage = Hero->GetStage();
		Wind = Hero->GetWind();
		PendingS += DeltaSeconds;
		// La mise en scène tient tout le corps : ses pieds, son regard et son souffle sont les siens
		Living.Input.Weight = static_cast<double>(1.f - FMath::Clamp(HeroStage.Weight, 0.f, 1.f));
		if (const USkeletalMeshComponent* Mesh = Hero->GetSkelMeshComponent())
		{
			MeshToWorld = Mesh->GetComponentTransform();
			if (const UWorld* World = Mesh->GetWorld())
			{
				const double Now = World->GetTimeSeconds();
				const double Away = SeenAtS >= 0.0 ? Now - SeenAtS : 0.0;
				if (Away > HeroPoseAwayS) { PendingS += static_cast<float>(Away) - DeltaSeconds; }
				SeenAtS = Now;
			}
			// Le sol, c'est le personnage qui le dit : au sommet d'un saut, la vitesse seule tromperait l'ourlet
			const ACharacter* Body = Cast<ACharacter>(Mesh->GetOwner());
			const UCharacterMovementComponent* Feet = Body ? Body->GetCharacterMovement() : nullptr;
			bGrounded = !Feet || Feet->IsMovingOnGround();
		}
		const UAnimSequence* Playing = Hero->GetCurrentClip();
		bWhip = HeroSetup.IsValid() && Playing && HeroSetup->Cloth.WhipClips.Contains(Playing->GetName());
	}
}

void FBSHeroPoseProxy::Rebuild(const FCompactPose& Pose)
{
	const FBoneContainer& Container = Pose.GetBoneContainer();
	const int32 Count = Pose.GetNumBones();
	const int32 Last = Count > 0 ? Container.MakeMeshPoseIndex(FCompactPoseBoneIndex(Count - 1)).GetInt() : -1;
	const double Scale = FMath::Max(MeshToWorld.GetScale3D().X, 0.0001);
	if (BuiltFor == HeroSetup && BuiltBones == Count && BuiltLast == Last && FMath::IsNearlyEqual(BuiltScale, Scale, 0.0001))
	{
		return;
	}
	BuiltFor = HeroSetup;
	BuiltBones = Count;
	BuiltLast = Last;
	BuiltScale = Scale;

	const FReferenceSkeleton& Reference = Container.GetReferenceSkeleton();
	HeroBones = FBSPoseSkeleton();
	for (const FCompactPoseBoneIndex Bone : Pose.ForEachBoneIndex())
	{
		HeroBones.Names.Add(Reference.GetBoneName(Container.MakeMeshPoseIndex(Bone).GetInt()).ToString());
		HeroBones.Parents.Add(Bone.IsRootBone() ? -1 : Container.GetParentBoneIndex(Bone).GetInt());
		HeroBones.Rest.Add(HeroPoseBoneOf(Container.GetRefPoseTransform(Bone)));
	}
	HeroFrame = FBSPoseFrame();
	HeroFrame.UnitsPerM = 100.0 / Scale;
	SequencePose.Reset(HeroBones, HeroFrame);
	CapeArm = FBSHeroCapeArm();
	CapeArm.Bind(HeroBones);
	Cape = FBSHeroCape();
	if (!Cloth.Setup(HeroBones, HeroFrame, HeroSetup->Cloth, HeroSetup->GustPhase))
	{
		Cape.Setup(HeroBones, HeroFrame, HeroSetup->Cape, HeroSetup->GustPhase);
	}
	Shown.Reset();
	Origin.Reset();
}

void FBSHeroPoseProxy::MixSequence(FPoseContext& Output, TArray<FBSPoseBone>& Locals)
{
	if (HeroStage.Serial != SeenSerial)
	{
		SeenSerial = HeroStage.Serial;
		Origin = Shown; // vide hors séquence : le fondu part des clips du jeu
	}
	if (HeroStage.Weight <= 0.f || HeroStage.Phase == EBSHeroPhase::None)
	{
		Shown.Reset();
		return;
	}
	const auto Sample = [this, &Output](const FString& Name, float At01, TArray<FBSPoseBone>& Out) -> bool
	{
		const UAnimSequence* const* Found = HeroSetup->Clips.Find(Name);
		const UAnimSequence* Clip = Found ? *Found : nullptr;
		if (!Clip)
		{
			return false;
		}
		FPoseContext Read(Output);
		FAnimExtractContext Context;
		Context.CurrentTime = static_cast<double>(FMath::Clamp(At01, 0.f, 1.f) * Clip->GetPlayLength());
		Context.bExtractRootMotion = false;
		FAnimationPoseData Data(Read);
		Clip->GetAnimationPose(Data, Context);
		Out.Reset();
		for (const FCompactPoseBoneIndex Bone : Read.Pose.ForEachBoneIndex())
		{
			Out.Add(HeroPoseBoneOf(Read.Pose[Bone]));
		}
		return true;
	};
	TArray<FBSPoseBone> Pose = SequencePose.At(HeroSetup->Entrance, HeroStage.Phase, HeroStage.TimeS, Sample);
	if (Pose.Num() != Locals.Num())
	{
		return;
	}
	const TArray<FBSPoseBone>& Before = Origin.Num() == Pose.Num() ? Origin : Locals;
	const double In = static_cast<double>(FMath::Clamp(HeroStage.In, 0.f, 1.f));
	if (In < 1.0)
	{
		for (int32 I = 0; I < Pose.Num(); ++I) { Pose[I] = FBSPoseBone::Mix(Before[I], Pose[I], In); }
	}
	const double Weight = static_cast<double>(FMath::Clamp(HeroStage.Weight, 0.f, 1.f));
	for (int32 I = 0; I < Pose.Num(); ++I)
	{
		Locals[I] = Weight >= 1.0 ? Pose[I] : FBSPoseBone::Mix(Locals[I], Pose[I], Weight);
	}
	Shown = Locals; // ce qui est vraiment à l'écran, fondu de sortie compris
}

void FBSHeroPoseProxy::MoveBody(TArray<FBSPoseBone>& Locals) const
{
	const FVector2D Lean = HeroStage.LeanDeg;
	const FBSPoseQuat Tilt = FBSPoseQuat::AroundAxis(HeroFrame.Right, FMath::DegreesToRadians(Lean.X))
		* FBSPoseQuat::AroundAxis(HeroFrame.Forward * -1.0, FMath::DegreesToRadians(Lean.Y));
	const FVector Shift = HeroFrame.Metres(FVector(0.0, HeroStage.OffsetM.Y, -HeroStage.OffsetM.X));
	for (int32 I = 0; I < Locals.Num(); ++I)
	{
		if (HeroBones.Parents[I] < 0)
		{
			Locals[I].Pos = Tilt.Rotate(Locals[I].Pos) + Shift;
			Locals[I].Rot = (Tilt * Locals[I].Rot).Normalized();
		}
	}
}

bool FBSHeroPoseProxy::Evaluate(FPoseContext& Output)
{
	EvaluateClips(Output);
	const float StepS = FMath::Min(PendingS, HeroPoseMaxStepS);
	const float ElapsedS = PendingS;
	PendingS = 0.f;
	if (!HeroSetup.IsValid() || !Output.Pose.IsValid() || Output.Pose.GetNumBones() == 0)
	{
		Living.Plant(Output);
		return true;
	}
	Rebuild(Output.Pose);
	TArray<FBSPoseBone> Locals;
	Locals.Reserve(Output.Pose.GetNumBones());
	for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
	{
		Locals.Add(HeroPoseBoneOf(Output.Pose[Bone]));
	}
	MixSequence(Output, Locals);
	if (HeroSetup->bCapeArm) { CapeArm.Apply(HeroBones, Locals); }
	MoveBody(Locals);
	Living.Plant(Locals); // après le penché : les pieds restent au sol, le bassin suit
	if (Cape.IsActive())
	{
		FBSPoseBone World = HeroPoseBoneOf(MeshToWorld);
		World.Pos = World.Pos * 0.01;
		World.Scale *= 0.01;
		Cape.Tick(StepS, World, Locals);
	}
	// En tout dernier : l'étoffe suit et contourne le corps tel qu'il sera affiché
	if (Cloth.IsActive())
	{
		FBSPoseBone World = HeroPoseBoneOf(MeshToWorld);
		World.Pos = World.Pos * 0.01;
		World.Scale *= 0.01;
		Cloth.Tick(ElapsedS, World, Wind, bWhip, bGrounded, Locals);
	}
	for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
	{
		Output.Pose[Bone] = HeroTransformOf(Locals[Bone.GetInt()]);
	}
	return true;
}

void UBSHeroPoseAnimInstance::Configure(const TSharedPtr<const FBSHeroPoseSetup>& InSetup, const TArray<UAnimSequence*>& InClips)
{
	EntranceClips.Reset();
	for (UAnimSequence* Clip : InClips) { EntranceClips.Add(Clip); }
	Setup = InSetup;
}

void UBSHeroPoseAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (Setup.IsValid() && Setup->Cloth.bEnabled && WindWatch.Due(DeltaSeconds)) { ReadWind(); }
}

void UBSHeroPoseAnimInstance::ReadWind()
{
	if (BSHeroDress::ReadWind(GetSkelMeshComponent() ? GetSkelMeshComponent()->GetWorld() : nullptr, Wind)) { WindWatch.Found(); }
}

void UBSHeroPoseAnimInstance::TakeOver(const UBSClipAnimInstance& Other)
{
	if (Other.GetClips().Num() > 0)
	{
		const FBSClipPlayback Now = Other.GetClips().Last();
		PlayClip(Now.Sequence, Now.bLoop, 0.f, Now.Rate, Now.Time, true);
		if (Now.bMirrorArms) { SetMirrorArms(true); }
	}
	const FBSBodyDriver& Was = Other.Body();
	Body().Configure(Was.Setup, Was.Gait, Was.Base, Was.bHero);
	Body().Named(Was.GetClipName(), !Was.OwnsClip());
	SetFlinchBones(Other.GetFlinchBones());
	SetSpins(Other.GetSpins());
}

FAnimInstanceProxy* UBSHeroPoseAnimInstance::CreateAnimInstanceProxy()
{
	return new FBSHeroPoseProxy(this);
}

void UBSHeroPoseAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}
