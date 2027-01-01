#include "Animation/BSBodyDriver.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/BSAnimationData.h"
#include "BestSlayer.h"
#include "BoneContainer.h"
#include "CollisionQueryParams.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/BSGamePaths.h"
#include "Engine/HitResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Misc/Paths.h"

namespace
{
	TAutoConsoleVariable<int32> CVarBSBody(TEXT("bs.Anim.Body"),
		1,
		TEXT("1 (défaut) : jambes, pieds, regard et souffle calculés (animation.json > body_motion). 0 : ancien lecteur, un clip pour tout le corps."),
		ECVF_Default);

	/** Images d'un cycle gardées en mémoire. */
	constexpr int32 BodyGaitFrames = 24;
	/** Au-delà (cm), le relief sous les pieds ne se voit plus : pas de rayon. */
	constexpr double BodyProbeRangeCm = 3500.0;
	/** Un ennemi sonde le sol dix fois par seconde, un joueur à chaque image. */
	constexpr float BodyFoeProbeS = 0.1f;
	/** Maillage écarté de ses pieds de plus que ça (cm) : sous terre, en vol ou en plein bond. */
	constexpr double BodyDetachedCm = 30.0;

	/** Fichiers lus une fois par partie, comme les réglages des animateurs. */
	struct FBodyFiles
	{
		TWeakObjectPtr<const UWorld> World;
		bool bRead = false;
		FBSFlatJson Motion;
		FBSFlatJson Gestures;
		TArray<FString> HeavyTags;
		TMap<FName, TSharedPtr<const FBSBodySetup>> Known;
	};

	TSharedPtr<const FBSBodySetup> LoadBodySetup(const FBodyFiles& Files, FName Id)
	{
		const TSharedPtr<FBSBodySetup> Out = MakeShared<FBSBodySetup>();
		const bool bBody = FBSBodyConfig::Load(Files.Motion, TEXT("body_motion"), Id.ToString(), Out->Config);
		const bool bGlow = FBSStrikeGlow::Load(Files.Motion, TEXT("strike_glow"), Id.ToString(), Out->Glow);
		if (!bBody && !bGlow)
		{
			return nullptr;
		}
		Out->HeavyTags = Files.HeavyTags;
		TArray<FString> Problems;
		Out->Config.Tracks = FBSGestureTrack::LoadAll(Files.Gestures, Id.ToString(), Out->Config.Legs.Num(), &Problems);
		for (const FString& Problem : Problems) { UE_LOG(LogBestSlayer, Warning, TEXT("gestes.json : %s"), *Problem); }
		Out->Config.ArmMaxDegS = FBSGestureTrack::LoadArmMax(Files.Gestures, Id.ToString());
		Out->Config.NeckMaxDeg = FBSGestureTrack::LoadNeckMax(Files.Gestures, Id.ToString());
		Out->Config.BladeAxis = FBSGestureTrack::LoadBlade(Files.Gestures, Id.ToString());
		TArray<FString> Errors;
		if (!Out->Config.GaitData.IsEmpty())
		{
			FBSFlatJson File;
			const FString Path = BSGamePaths::Project(TEXT("Data/gaits/") + Out->Config.GaitData + TEXT(".json"));
			if (BSFlatJsonLoader::LoadFile(Path, File, Errors)) { Out->GaitFile = FBSBodyGaitFile::Read(File); }
		}
		for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("Corps vivant de %s : %s"), *Id.ToString(), *Error); }
		return Out;
	}
}

TSharedPtr<const FBSBodySetup> FBSBodySetup::Find(FName Id, const UWorld* World)
{
	static FBodyFiles Files; // fil du jeu seulement
	if (!Files.bRead || Files.World.Get() != World)
	{
		Files = FBodyFiles();
		Files.bRead = true;
		Files.World = World;
		TArray<FString> Errors;
		BSFlatJsonLoader::LoadFile(BSAnimationData::DefaultPath(), Files.Motion, Errors);
		const FString Written = BSGamePaths::Project(TEXT("Data/gestes.json"));
		if (FPaths::FileExists(Written)) { BSFlatJsonLoader::LoadFile(Written, Files.Gestures, Errors); }
		FBSFlatJson Feel;
		if (BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Feel, Errors)) { Files.HeavyTags = Feel.Texts(TEXT("impact.heavy_tags")); }
		for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("Corps vivant : %s"), *Error); }
	}
	if (const TSharedPtr<const FBSBodySetup>* Found = Files.Known.Find(Id)) { return *Found; }
	const TSharedPtr<const FBSBodySetup> Made = LoadBodySetup(Files, Id);
	Files.Known.Add(Id, Made);
	return Made;
}

// --- Fil du jeu -----------------------------------------------------------------------------------------------------------

void FBSBodyDriver::Configure(const TSharedPtr<const FBSBodySetup>& InSetup, UAnimSequence* InGait, const FTransform& InBase, bool bInHero)
{
	bHero = bInHero;
	Setup = InSetup;
	Gait = InGait;
	Base = InBase;
	Named(Clip, !bOwnClip);
}

bool FBSBodyDriver::IsWanted() const
{
	return Setup.IsValid() && Setup->Config.bEnabled && CVarBSBody.GetValueOnGameThread() > 0;
}

void FBSBodyDriver::ClipChanged(const FString& Name, float BlendS)
{
	++Input.ClipSerial;
	Input.BlendS = static_cast<double>(BlendS);
	Input.bCut = false;
	Named(Name);
}

void FBSBodyDriver::Named(const FString& Name, bool bBorrowed)
{
	Clip = Name;
	bOwnClip = !bBorrowed;
	if (Setup.IsValid()) { Input.Kind = Setup->Config.Classify(Clip); }
	Input.Track = Setup.IsValid() && bOwnClip ? FBSGestureTrack::Find(Setup->Config.Tracks, Clip) : INDEX_NONE;
}

void FBSBodyDriver::Strike(const FVector& PushWorld, bool bHeavy)
{
	if (!Setup.IsValid()) { return; }
	++Input.HitSerial;
	Input.HitPush = PushWorld;
	Input.HitPower = bHeavy ? static_cast<double>(Setup->Config.HitHeavy) : 1.0;
}

void FBSBodyDriver::SetMood(const FBSFoeMood& Mood, const FVector& Walk)
{
	Mood.Shares(Input.Postures);
	bLooks = Mood.bLooks;
	if (Mood.Push.Size() > 1e-3) { Input.FlinchPush = Mood.Push; } // gardé pendant le retour : la tenue finit dans le sens où elle est partie
	else if (Mood.bFlinch) { Input.FlinchPush = FVector::ZeroVector; }
	bWalkKnown = true;
	OwnWalk = Mood.bWalks ? FVector(Walk.X, Walk.Y, 0.0) : FVector::ZeroVector;
}

void FBSBodyDriver::SetFreeFeet(const TArray<FString>& Names)
{
	Input.LooseLegs = 0;
	for (int32 I = 0; Setup.IsValid() && I < Setup->Config.Legs.Num(); ++I)
	{
		if (Names.Contains(Setup->Config.Legs[I].Foot)) { Input.LooseLegs |= 1 << I; }
	}
}

void FBSBodyDriver::TellLostBones(const USkeletalMeshComponent& Mesh) const
{
	static TSet<const FBSBodySetup*> Told; // fil du jeu ; une fois par personnage, sur le squelette entier (un niveau de détail en cache)
	if (Setup->Config.Tracks.Num() == 0 || !Mesh.GetSkeletalMeshAsset() || Told.Contains(Setup.Get())) { return; }
	Told.Add(Setup.Get());
	const FReferenceSkeleton& Reference = Mesh.GetSkeletalMeshAsset()->GetRefSkeleton();
	FBSPoseSkeleton Bones;
	for (int32 I = 0; I < Reference.GetNum(); ++I) { Bones.Names.Add(Reference.GetBoneName(I).ToString()); }
	for (const FString& Lost : FBSGestureTrack::LostBones(Setup->Config.Tracks, Bones))
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("gestes.json : os absent de %s, %s"), *Mesh.GetSkeletalMeshAsset()->GetName(), *Lost);
	}
}

void FBSBodyDriver::Tick(USkeletalMeshComponent* Mesh, float Dt)
{
	const ACharacter* Owner = Mesh ? Cast<ACharacter>(Mesh->GetOwner()) : nullptr;
	bReverse = bReverse && IsActive();
	if (!Owner || !IsWanted())
	{
		return;
	}
	TellLostBones(*Mesh);
	Input.Kind = Setup->Config.Classify(Clip);
	if (Input.bStance && Input.Kind == EBSBodyClip::Loco) { Input.Kind = EBSBodyClip::Layered; }
	const FTransform Now = Mesh->GetComponentTransform();
	const USceneComponent* Parent = Mesh->GetAttachParent();
	FTransform Flat = Now;
	if (Parent)
	{
		// Pieds de l'acteur, sans le penché, le recul ni l'accroupi que le présentateur donne au maillage. Un héros tourne
		// son maillage pour de vrai (moulinet) et le réseau le lisse : le sien est pris tel quel.
		Flat = bHero ? Now : Base * Parent->GetComponentTransform();
		Flat.SetScale3D(Now.GetScale3D());
	}
	Input.Flat = FBSBodyRunner::ToBone(Flat);
	Input.Mesh = FBSBodyRunner::ToBone(Now);
	Input.Velocity = bWalkKnown ? OwnWalk : FVector(Owner->GetVelocity().X, Owner->GetVelocity().Y, 0.0);
	Input.Seed = static_cast<double>(Owner->GetUniqueID() % 997);
	const UCharacterMovementComponent* Move = Owner->GetCharacterMovement();
	const double Reach = BodyDetachedCm * FMath::Max(Now.GetScale3D().Z, 1.0);
	Input.bGround = !(Move && Move->IsFalling()) && FMath::Abs(Now.GetLocation().Z - Flat.GetLocation().Z) < Reach;

	const FVector Local = Flat.InverseTransformVectorNoScale(Input.Velocity);
	const bool bMoving = Input.Kind == EBSBodyClip::Loco && Local.Size() > 40.0;
	bReverse = bMoving && Setup->Config.Legs.Num() == 0 && Setup->Config.Paws.Num() == 0 && !Setup->Config.Gait.bHover && BSBodyMath::Backward(bReverse, FMath::Atan2(-Local.X, Local.Y));

	Aim(*Owner);
	ProbeIn -= Dt;
	if (Setup->Config.bFeet && ProbeIn <= 0.f)
	{
		ProbeIn = bHero ? 0.f : BodyFoeProbeS;
		Probe(*Mesh, *Owner);
	}
}

void FBSBodyDriver::Aim(const AActor& Owner)
{
	const APawn* Pawn = Cast<APawn>(&Owner);
	const FVector Eye = Owner.GetActorLocation();
	Input.bLook = false;
	if (!bLooks) { return; } // étourdi : la tête pend, ni cible ni héros local ne la relève
	if (bHero && Pawn)
	{
		Input.LookAt = Eye + Pawn->GetBaseAimRotation().Vector() * 2000.0;
		Input.bLook = true;
		return;
	}
	const AActor* Seen = Look.Get();
	if (!Seen)
	{
		// Copie d'un ennemi chez un invité : elle n'a pas de cible, elle regarde le héros de cet écran
		const UWorld* World = Owner.GetWorld();
		const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
		Seen = Player ? Player->GetPawn() : nullptr;
	}
	if (Seen && Seen != &Owner)
	{
		Input.LookAt = Seen->GetActorLocation() + FVector(0.0, 0.0, 40.0);
		Input.bLook = true;
	}
}

void FBSBodyDriver::Probe(const USkeletalMeshComponent& Mesh, const AActor& Owner)
{
	const UWorld* World = Owner.GetWorld();
	const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	const FVector Soles = Input.Flat.Pos;
	const bool bNear = Player && Player->GetPawn() && FVector::DistSquared(Player->GetPawn()->GetActorLocation(), Soles) < FMath::Square(BodyProbeRangeCm);
	Input.Ground.SetNum(Feet.Num());
	for (int32 I = 0; I < Feet.Num(); ++I)
	{
		FBSBodyGround& Ground = Input.Ground[I];
		Ground.bValid = false;
		if (!bNear || !Input.bGround)
		{
			continue;
		}
		const double Reach = Setup->Config.GroundMaxM * 100.0 + 5.0;
		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(BSBodyFeet), false, &Owner);
		const FVector From(Feet[I].X, Feet[I].Y, Soles.Z + Reach);
		const FVector To(Feet[I].X, Feet[I].Y, Soles.Z - Reach);
		if (World->LineTraceSingleByObjectType(Hit, From, To, FCollisionObjectQueryParams(ECC_WorldStatic), Query) && !Hit.bStartPenetrating && Hit.ImpactNormal.Z > 0.6)
		{
			Ground.bValid = true;
			Ground.HeightCm = Hit.ImpactPoint.Z - Soles.Z;
			Ground.Normal = Hit.ImpactNormal;
		}
	}
}

// --- Fil d'animation --------------------------------------------------------------------------------------------------------

FBSPoseBone FBSBodyRunner::ToBone(const FTransform& T)
{
	FBSPoseBone Out;
	const FQuat Q = T.GetRotation();
	Out.Rot = FBSPoseQuat(Q.X, Q.Y, Q.Z, Q.W);
	Out.Pos = T.GetLocation();
	Out.Scale = T.GetScale3D().X;
	return Out;
}

FTransform FBSBodyRunner::ToTransform(const FBSPoseBone& B)
{
	const FQuat Q(B.Rot.X, B.Rot.Y, B.Rot.Z, B.Rot.W);
	return FTransform(Q.GetNormalized(), B.Pos, FVector(B.Scale));
}

void FBSBodyRunner::Read(const FCompactPose& From, TArray<FBSPoseBone>& Out)
{
	Out.Reset(From.GetNumBones());
	for (const FCompactPoseBoneIndex Bone : From.ForEachBoneIndex()) { Out.Add(ToBone(From[Bone])); }
}

void FBSBodyRunner::Write(const TArray<FBSPoseBone>& From, FCompactPose& Out)
{
	for (const FCompactPoseBoneIndex Bone : Out.ForEachBoneIndex()) { Out[Bone] = ToTransform(From[Bone.GetInt()]); }
}

bool FBSBodyRunner::Ready(FPoseContext& Output)
{
	const FCompactPose& Now = Output.Pose;
	const FBoneContainer& Container = Now.GetBoneContainer();
	const int32 Count = Now.GetNumBones();
	const int32 Last = Count > 0 ? Container.MakeMeshPoseIndex(FCompactPoseBoneIndex(Count - 1)).GetInt() : -1;
	const double Units = 100.0 / FMath::Max(Input.Mesh.Scale, 0.0001);
	if (BuiltFor == Setup && BuiltBones == Count && BuiltLast == Last)
	{
		Pose.SetUnits(Units); // la taille peut varier (élite, arrivée) sans tout relire
		return Pose.IsBound();
	}
	BuiltFor = Setup;
	BuiltBones = Count;
	BuiltLast = Last;

	const FReferenceSkeleton& Reference = Container.GetReferenceSkeleton();
	FBSPoseSkeleton Bones;
	for (const FCompactPoseBoneIndex Bone : Now.ForEachBoneIndex())
	{
		Bones.Names.Add(Reference.GetBoneName(Container.MakeMeshPoseIndex(Bone).GetInt()).ToString());
		Bones.Parents.Add(Bone.IsRootBone() ? -1 : Container.GetParentBoneIndex(Bone).GetInt());
		Bones.Rest.Add(ToBone(Container.GetRefPoseTransform(Bone)));
	}
	FBSPoseFrame Frame;
	Frame.UnitsPerM = Units;
	Table = FBSBodyGaitTable();
	if (!Pose.Bind(Bones, Frame, Setup->Config))
	{
		return false; // os absent (niveau de détail réduit, autre modèle) : ancien lecteur
	}
	if (Gait && Pose.GetLegs().Num() > 0 && !Setup->Config.Gait.bHover)
	{
		TArray<TArray<FBSPoseBone>> Frames;
		double Length = Gait->GetPlayLength();
		const bool bFile = Setup->GaitFile.Rows.Num() > 0;
		for (int32 F = 0; F <= (bFile ? 0 : BodyGaitFrames); ++F)
		{
			FPoseContext One(Output);
			FAnimExtractContext Context;
			Context.CurrentTime = Length * F / BodyGaitFrames;
			Context.bExtractRootMotion = false;
			FAnimationPoseData Data(One);
			Gait->GetAnimationPose(Data, Context);
			Read(One.Pose, Frames.AddDefaulted_GetRef());
		}
		if (bFile)
		{
			const TArray<FBSPoseBone> First = Frames[0];
			Setup->GaitFile.Expand(Bones, First, Frames);
			Length = Setup->GaitFile.LengthS;
		}
		if (!Table.Build(Bones, Frame, Pose.GetLegs(), Frames, Length)) { Table = FBSBodyGaitTable(); }
	}
	return true;
}

bool FBSBodyRunner::Blend(FPoseContext& Output)
{
	if (!bActive || !Setup.IsValid() || !Output.Pose.IsValid() || Output.Pose.GetNumBones() == 0 || !Ready(Output))
	{
		return false;
	}
	Input.Dt = static_cast<double>(PendingS);
	PendingS = 0.f;
	TArray<FBSPoseBone> Locals;
	Read(Output.Pose, Locals);
	Pose.Blend(Input, Table.IsValid() ? &Table : nullptr, Locals);
	Write(Locals, Output.Pose);
	return true;
}

void FBSBodyRunner::Plant(TArray<FBSPoseBone>& Locals)
{
	if (bActive && Pose.IsBound()) { Pose.Plant(Input, Locals); }
}

void FBSBodyRunner::Plant(FPoseContext& Output)
{
	if (!bActive || !Pose.IsBound()) { return; }
	TArray<FBSPoseBone> Locals;
	Read(Output.Pose, Locals);
	Pose.Plant(Input, Locals);
	Write(Locals, Output.Pose);
}
