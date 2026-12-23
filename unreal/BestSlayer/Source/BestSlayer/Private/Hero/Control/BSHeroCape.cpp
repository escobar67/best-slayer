#include "Hero/Control/BSHeroCape.h"

#include <cmath>

namespace
{
	constexpr float CapeTwoPi = 6.28318530718f;
	/** Pas le plus long de la simulation (s) et temps le plus long rattrapé en une image. */
	constexpr float CapeMaxStepS = 1.f / 30.f;
	constexpr float CapeMaxFrameS = 0.1f;

	/** Nom d'os d'après « cape_%s_%d » : chaîne puis numéro. */
	FString CapeBoneName(const FString& Format, const FString& Chain, int32 Number)
	{
		FString Out;
		for (int32 I = 0; I < Format.Len(); ++I)
		{
			const FString Two = Format.Mid(I, 2);
			if (Two == TEXT("%s") || Two == TEXT("%d"))
			{
				Out = Out + (Two == TEXT("%s") ? Chain : FString::FromInt(Number));
				++I;
			}
			else
			{
				Out = Out + Format.Mid(I, 1);
			}
		}
		return Out;
	}

	FVector CapeLimit(const FVector& Origin, const FVector& P, double Length)
	{
		return Origin + (P - Origin).GetSafeNormal() * Length;
	}
}

void FBSHeroCapeConfig::Load(const FBSFlatJson& Hero)
{
	*this = FBSHeroCapeConfig();
	bEnabled = Hero.HasObject(TEXT("cape")) && Hero.BoolOr(TEXT("cape.enabled"), true);
	const FString Format = Hero.TextOr(TEXT("cape.bone_format"), TEXT("cape_%s_%d"));
	const int32 Count = Hero.IntOr(TEXT("cape.bones_per_chain"), 4);
	for (const FString& Chain : Hero.Texts(TEXT("cape.chains")))
	{
		TArray<FString>& Names = Chains.AddDefaulted_GetRef();
		for (int32 I = 1; I <= Count; ++I)
		{
			Names.Add(CapeBoneName(Format, Chain, I));
		}
	}
	JointStiffness = Hero.Numbers(TEXT("cape.joint_stiffness"));
	EndLengthM = Hero.NumberOr(TEXT("cape.end_length"), EndLengthM);
	RadiusM = Hero.NumberOr(TEXT("cape.radius"), RadiusM);
	Stiffness = Hero.NumberOr(TEXT("cape.stiffness"), Stiffness);
	Drag = Hero.NumberOr(TEXT("cape.drag"), Drag);
	Gravity = Hero.NumberOr(TEXT("cape.gravity"), Gravity);
	TeleportM = Hero.NumberOr(TEXT("cape.teleport_m"), TeleportM);
	const int32 CapsuleCount = Hero.ArrayNum(TEXT("cape.collisions"));
	for (int32 I = 0; I < CapsuleCount; ++I)
	{
		const FString Key = FBSFlatJson::Key(FString(TEXT("cape.collisions")), I);
		FBSHeroCapeCapsule& C = Capsules.AddDefaulted_GetRef();
		C.Bone = Hero.TextOr(Key + TEXT(".bone"), FString());
		C.To = Hero.TextOr(Key + TEXT(".to"), FString());
		C.RadiusM = Hero.NumberOr(Key + TEXT(".radius"), C.RadiusM);
		C.BackM = Hero.NumberOr(Key + TEXT(".back"), 0.f);
	}
	FullSpeed = Hero.NumberOr(TEXT("cape.flutter.full_speed"), FullSpeed);
	DragPerSpeed = Hero.NumberOr(TEXT("cape.flutter.drag_per_speed"), 0.f);
	GustHz = Hero.NumberOr(TEXT("cape.flutter.gust_hz"), GustHz);
	IdleGust = Hero.NumberOr(TEXT("cape.flutter.idle_gust"), 0.f);
	RunGust = Hero.NumberOr(TEXT("cape.flutter.run_gust"), 0.f);
	RunLift = Hero.NumberOr(TEXT("cape.flutter.run_lift"), 0.f);
}

bool FBSHeroCape::Setup(const FBSPoseSkeleton& InSkeleton, const FBSPoseFrame& InFrame, const FBSHeroCapeConfig& InConfig, float InGustPhase)
{
	Skeleton = InSkeleton;
	Frame = InFrame;
	Config = InConfig;
	GustPhase = InGustPhase;
	UnitsPerM = InFrame.UnitsPerM;
	Chains.Reset();
	Capsules.Reset();
	bHasTails = false;
	bHasPos = false;
	if (!Config.bEnabled)
	{
		return false;
	}
	for (const TArray<FString>& Names : Config.Chains)
	{
		TArray<FJoint> Joints;
		for (int32 J = 0; J < Names.Num(); ++J)
		{
			FJoint Joint;
			Joint.Bone = Skeleton.Find(Names[J]);
			if (Joint.Bone < 0)
			{
				Chains.Reset();
				return false;
			}
			const int32 Next = J + 1 < Names.Num() ? Skeleton.Find(Names[J + 1]) : -1;
			const FBSPoseBone& Rest = Skeleton.Rest[Joint.Bone];
			// Le bas de la chaîne prolonge son dernier os, dans la direction qui vient de son parent
			const FVector To = Next >= 0 ? Skeleton.Rest[Next].Pos : Rest.Rot.Inverse().Rotate(Rest.Pos);
			Joint.Along = To.GetSafeNormal();
			Joint.LengthM = Next >= 0 ? To.Size() / UnitsPerM : static_cast<double>(Config.EndLengthM);
			const int32 StiffCount = Config.JointStiffness.Num();
			Joint.Stiffness = StiffCount > 0 ? Config.JointStiffness[FMath::Min(J, StiffCount - 1)] : Config.Stiffness;
			Joints.Add(Joint);
		}
		Chains.Add(Joints);
	}
	for (const FBSHeroCapeCapsule& C : Config.Capsules)
	{
		FCapsule Out;
		Out.Bone = Skeleton.Find(C.Bone);
		const int32 To = Skeleton.Find(C.To);
		if (Out.Bone >= 0 && To >= 0)
		{
			const FBSPoseBone Rest = Skeleton.Global(Skeleton.Rest, Out.Bone);
			const FVector Back = Frame.Metres(FVector(0.0, 0.0, -C.BackM));
			Out.A = Rest.ToLocal(Rest.Pos + Back);
			Out.B = Rest.ToLocal(Skeleton.Global(Skeleton.Rest, To).Pos + Back);
			Out.RadiusM = C.RadiusM;
			Capsules.Add(Out);
		}
	}
	return IsActive();
}

FVector FBSHeroCape::Wind(float Dt, const FBSPoseBone& World)
{
	FVector V = bHasPos && Dt > 0.f ? (World.Pos - LastPos) / static_cast<double>(Dt) : FVector::ZeroVector;
	V.Z = 0.0;
	Vel = Vel + (V - Vel) * static_cast<double>(FMath::Clamp(Dt * 10.f, 0.f, 1.f));
	TimeS += Dt;
	const float Speed = static_cast<float>(Vel.Size());
	const float Run = FMath::Clamp(Speed / FMath::Max(Config.FullSpeed, 0.01f), 0.f, 1.f);
	const FVector Along = Speed > 0.1f ? Vel.GetSafeNormal() : World.Rot.Rotate(Frame.Forward);
	const FVector Side = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), Along).GetSafeNormal();
	const float Turn = TimeS * Config.GustHz * CapeTwoPi;
	const float Gust = FMath::Sin(Turn + GustPhase) + 0.5f * FMath::Sin(Turn * 2.3f + GustPhase * 1.7f);
	return Vel * -static_cast<double>(Config.DragPerSpeed) + Side * static_cast<double>(Gust * FMath::Lerp(Config.IdleGust, Config.RunGust, Run))
		+ FVector(0.0, 0.0, static_cast<double>(Config.RunLift * Run));
}

void FBSHeroCape::Tick(float Dt, const FBSPoseBone& World, TArray<FBSPoseBone>& Locals)
{
	if (!IsActive() || Locals.Num() != Skeleton.Num())
	{
		return;
	}
	if (bHasPos && (World.Pos - LastPos).Size() > static_cast<double>(Config.TeleportM))
	{
		// Réapparition, relève : pas de cape tirée à travers l'arène
		bHasTails = false;
		Mute = MuteUpdates;
		Vel = FVector::ZeroVector;
		LastPos = World.Pos;
	}
	Dt = FMath::Clamp(Dt, 0.f, CapeMaxFrameS);
	if (!bHasTails)
	{
		for (TArray<FJoint>& Chain : Chains)
		{
			for (FJoint& J : Chain)
			{
				const FBSPoseBone At = World.Child(Skeleton.Global(Locals, J.Bone));
				J.Tail = At.Pos + At.Rot.Rotate(J.Along) * J.LengthM;
				J.Prev = J.Tail;
			}
		}
		bHasTails = true;
	}
	const FVector Force = Wind(Dt, World);
	LastPos = World.Pos;
	bHasPos = true;
	if (Mute > 0)
	{
		--Mute;
		bHasTails = Mute > 0 ? bHasTails : false;
		return;
	}
	if (Dt <= 0.f)
	{
		return;
	}
	TArray<FCapsuleWorld> Walls;
	for (const FCapsule& C : Capsules)
	{
		const FBSPoseBone At = World.Child(Skeleton.Global(Locals, C.Bone));
		FCapsuleWorld& W = Walls.AddDefaulted_GetRef();
		W.A = At.ToParent(C.A);
		W.B = At.ToParent(C.B);
		W.RadiusM = C.RadiusM + static_cast<double>(Config.RadiusM);
	}
	const TArray<FBSPoseBone> Animated = Locals;
	const int32 Steps = FMath::Max(FMath::CeilToInt(Dt / CapeMaxStepS - 0.001f), 1);
	for (int32 I = 0; I < Steps; ++I)
	{
		Locals = Animated;
		Step(Dt / static_cast<float>(Steps), World, Walls, Force, Locals);
	}
}

FVector FBSHeroCape::Push(const FVector& P, const TArray<FCapsuleWorld>& Walls) const
{
	FVector Out = P;
	for (const FCapsuleWorld& W : Walls)
	{
		const FVector Axis = W.B - W.A;
		const double Len2 = Axis.SizeSquared();
		const double U = Len2 > 1e-9 ? FVector::DotProduct(Out - W.A, Axis) / Len2 : 0.0;
		const FVector Near = W.A + Axis * (U < 0.0 ? 0.0 : U > 1.0 ? 1.0 : U);
		const FVector Away = Out - Near;
		if (Away.Size() < W.RadiusM && Away.Size() > 1e-6)
		{
			Out = Near + Away.GetSafeNormal() * W.RadiusM;
		}
	}
	return Out;
}

void FBSHeroCape::Step(float Dt, const FBSPoseBone& World, const TArray<FCapsuleWorld>& Walls, const FVector& InWind, TArray<FBSPoseBone>& Locals)
{
	// Godot avance par image de 60 Hz : amortissement et forces ramenés à la même vitesse limite aux autres cadences
	const double Drag = static_cast<double>(FMath::Clamp(Config.Drag, 0.f, 0.99f));
	const double Keep = std::pow(1.0 - Drag, static_cast<double>(Dt) * 60.0);
	const double Gain = Drag > 0.001 ? (1.0 - Keep) / Drag : static_cast<double>(Dt) * 60.0;
	const double Carry = Keep * static_cast<double>(Dt / LastStep);
	const FVector Fall = InWind + FVector(0.0, 0.0, -static_cast<double>(Config.Gravity));
	for (TArray<FJoint>& Chain : Chains)
	{
		for (FJoint& J : Chain)
		{
			const int32 P = Skeleton.Parents[J.Bone];
			const FBSPoseBone Parent = P < 0 ? World : World.Child(Skeleton.Global(Locals, P));
			const FBSPoseBone At = Parent.Child(Locals[J.Bone]);
			const FVector Rest = At.Rot.Rotate(J.Along);
			FVector Next = J.Tail + (J.Tail - J.Prev) * Carry
				+ (Rest * static_cast<double>(J.Stiffness) + Fall) * (static_cast<double>(Dt) * Gain);
			Next = CapeLimit(At.Pos, Next, J.LengthM);
			Next = CapeLimit(At.Pos, Push(Next, Walls), J.LengthM);
			J.Prev = J.Tail;
			J.Tail = Next;
			const FBSPoseQuat Turned = FBSPoseQuat::Arc(Rest, (Next - At.Pos).GetSafeNormal()) * At.Rot;
			Locals[J.Bone].Rot = (Parent.Rot.Inverse() * Turned).Normalized();
		}
	}
	LastStep = Dt;
}

TArray<FVector> FBSHeroCape::Tails() const
{
	TArray<FVector> Out;
	for (const TArray<FJoint>& Chain : Chains)
	{
		for (const FJoint& J : Chain)
		{
			Out.Add(J.Tail);
		}
	}
	return Out;
}

void FBSHeroCapeArm::Bind(const FBSPoseSkeleton& Skeleton)
{
	const auto Axis = [&Skeleton](const TCHAR* Child)
	{
		const int32 C = Skeleton.Find(Child);
		return C < 0 ? FVector::ZeroVector : Skeleton.Rest[C].Pos.GetSafeNormal();
	};
	Arm = Skeleton.Find(TEXT("LeftArm"));
	Hand = Skeleton.Find(TEXT("LeftHand"));
	ArmAxis = Axis(TEXT("LeftForeArm"));
	HandAxis = Axis(TEXT("LeftHandMiddle1"));
	Fingers.Reset();
	const FString Prefix(TEXT("mixamorig_LeftHand"));
	for (int32 I = 0; I < Skeleton.Num(); ++I)
	{
		if (Skeleton.Names[I].StartsWith(Prefix) && Skeleton.Names[I].Len() > Prefix.Len())
		{
			Fingers.Add(I);
		}
	}
}

void FBSHeroCapeArm::Apply(const FBSPoseSkeleton& Skeleton, TArray<FBSPoseBone>& Locals) const
{
	if (Arm >= 0)
	{
		FBSPoseLimits::ClampSwing(Locals[Arm].Rot, Skeleton.Rest[Arm].Rot, ArmAxis, static_cast<double>(FMath::DegreesToRadians(ArmMaxDeg)));
	}
	if (Hand >= 0)
	{
		FBSPoseLimits::ClampSwing(Locals[Hand].Rot, Skeleton.Rest[Hand].Rot, HandAxis, static_cast<double>(FMath::DegreesToRadians(WristMaxDeg)));
	}
	for (const int32 F : Fingers)
	{
		Locals[F].Rot = FBSPoseQuat::Slerp(Locals[F].Rot, Skeleton.Rest[F].Rot, static_cast<double>(FingersRest));
	}
}
