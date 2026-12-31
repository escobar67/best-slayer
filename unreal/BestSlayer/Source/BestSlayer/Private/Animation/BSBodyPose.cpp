#include "Animation/BSBodyPose.h"

#include "Hero/Common/BSFlatJson.h"

#include <cmath>

namespace
{
	constexpr double BodyPi = 3.14159265358979;
	constexpr double BodyRad = BodyPi / 180.0;
	/** Une pose restée longtemps sans calcul (hors écran) reprend sans à-coup. */
	constexpr double BodyMaxStepS = 0.1;
	/** Saut de position (cm) pris pour une téléportation : les pieds repartent de zéro. */
	constexpr double BodyTeleportCm = 200.0;
	/** Épaisseur de semelle laissée sous le sol (part de la jambe) : la pose de repos des modèles y est déjà. */
	constexpr double BodySoleLegs = 0.012;
	/** Pas de replacement : le pied se lève avant d'avancer et se pose après être arrivé (parts du pas). */
	constexpr double BodyStepUp = 0.14, BodyStepDown = 0.86;
	/** Hauteur d'un pas selon sa longueur : un grand pas rasant se lisait comme une glissade. */
	constexpr double BodyStepRise = 0.2;
	/** L'autre pied attend que celui-ci soit presque posé : jamais les deux en l'air pour un simple coup. */
	constexpr double BodyStepShare = 0.62;
	/** Écart (en seuils de pas) où la jambe ne peut plus attendre son tour. */
	constexpr double BodyStepForced = 3.2, BodyStepForcedMoving = 1.8;
	/** Élan du pied au lever et à la pose, en vitesse du sol : 1 le pose sans aucune glisse, mais l'envoie plus loin devant. */
	constexpr double BodySwingEase = 0.85;
	/** Appuis très courts (course) : au-delà, le pied irait chercher le sol trop loin. */
	constexpr double BodySwingMost = 2.2;
	/** En course, écart (part de la jambe) où un pied posé refait son appui, et où il est tiré : allure libre, puis sous un coup. */
	constexpr double BodyRunStep = 0.5, BodyRunDrag = 0.85, BodyRunHold = 0.4;
	/** Levée d'un pas : la vitesse (jambes/s) où elle vient et où elle retombe ; un pas interrompu ne claque pas au sol. */
	constexpr double BodyLiftRise = 8.0, BodyLiftFall = 0.8;
	/** Hauteur (part de la jambe) où un pied levé peut combler son écart sans raser la dalle. */
	constexpr double BodyAirClear = 0.06;
	/** Pied en l'air qui file au ras du sol (jambes/s dans le monde) : il se lève jusqu'à BodySkimLift pas, au lieu de glisser. */
	constexpr double BodySkimFrom = 2.0, BodySkimSpan = 3.0, BodySkimLift = 1.5;
	/**
	 * Écart (m/s) entre la vitesse voulue et celle du corps : au-delà, il freine ou change de sens. En course établie il est nul
	 * et la foulée du clip se pose d'elle-même : la relever ferait courir au-dessus du sol.
	 */
	constexpr double BodySwerveFrom = 0.15, BodySwerveSpan = 0.6;
	/** Il lui faut encore ce temps pour retrouver sa foulée. */
	constexpr double BodySwerveS = 0.6;

	bool BodyBones(const FBSPoseSkeleton& Skeleton, const FBSBodyShares& Shares, TArray<int32>& Out)
	{
		Out.Reset();
		for (const FString& Name : Shares.Bones)
		{
			const int32 Bone = Skeleton.Find(Name);
			if (Bone < 0)
			{
				return false;
			}
			Out.Add(Bone);
		}
		return Shares.Share.Num() == Shares.Bones.Num();
	}

	/** Deux os amenés sur Target ; End est le bout, dans le repère du second. */
	void BodyReach(const FBSPoseSkeleton& Skeleton, TArray<FBSPoseBone>& Locals, int32 Upper, int32 Lower, const FVector& EndLocal,
		const FVector& Target, const FVector& Pole)
	{
		const FBSPoseBone Parent = Skeleton.Parents[Upper] >= 0 ? Skeleton.Global(Locals, Skeleton.Parents[Upper]) : FBSPoseBone();
		const FBSPoseBone Hip = Parent.Child(Locals[Upper]);
		const FBSPoseBone Knee = Hip.Child(Locals[Lower]);
		const FVector End = Knee.ToParent(EndLocal);
		const double A = (Knee.Pos - Hip.Pos).Size();
		const double B = (End - Knee.Pos).Size();
		const FVector To = Target - Hip.Pos;
		if (A < 1e-4 || B < 1e-4 || To.Size() < 1e-4)
		{
			return;
		}
		const double Dist = FMath::Clamp(To.Size(), std::fabs(A - B) + (A + B) * 0.002, (A + B) * 0.998);
		const FVector Along = To.GetSafeNormal();
		const double Ahead = (A * A - B * B + Dist * Dist) / (2.0 * Dist);
		const double Off = std::sqrt(FMath::Max(A * A - Ahead * Ahead, 0.0));
		FVector Side = Pole - Along * FVector::DotProduct(Pole, Along);
		if (Side.Size() < 1e-3)
		{
			return;
		}
		Side = Side.GetSafeNormal();
		const FVector Joint = Hip.Pos + Along * Ahead + Side * Off;
		const FBSPoseQuat First = FBSPoseQuat::Arc((Knee.Pos - Hip.Pos).GetSafeNormal(), (Joint - Hip.Pos).GetSafeNormal());
		const FVector Shank = First.Rotate(End - Knee.Pos).GetSafeNormal();
		const FBSPoseQuat Second = FBSPoseQuat::Arc(Shank, (Hip.Pos + Along * Dist - Joint).GetSafeNormal());
		const FBSPoseQuat HipRot = (First * Hip.Rot).Normalized();
		const FBSPoseQuat KneeRot = (Second * First * Knee.Rot).Normalized();
		Locals[Upper].Rot = (Parent.Rot.Inverse() * HipRot).Normalized();
		Locals[Lower].Rot = (HipRot.Inverse() * KneeRot).Normalized();
	}
}

// --- Réglages ---------------------------------------------------------------------------------------------------------

bool FBSBodyConfig::Load(const FBSFlatJson& Json, const FString& Prefix, const FString& Id, FBSBodyConfig& Out)
{
	const FString Base = FBSFlatJson::Key(Prefix, TEXT("defaults"));
	const FString Own = FBSFlatJson::Key(FBSFlatJson::Key(Prefix, TEXT("profiles")), Id);
	if (!Json.BoolOr(FBSFlatJson::Key(Prefix, TEXT("enabled")), false) || !Json.HasObject(Own) || !Json.BoolOr(FBSFlatJson::Key(Own, TEXT("enabled")), true))
	{
		return false;
	}
	const auto Num = [&Json, &Base, &Own](const TCHAR* Field, float& Value)
	{
		Value = Json.NumberOr(FBSFlatJson::Key(Own, FString(Field)), Json.NumberOr(FBSFlatJson::Key(Base, FString(Field)), Value));
	};
	const auto Word = [&Json, &Base, &Own](const TCHAR* Field)
	{
		return Json.TextOr(FBSFlatJson::Key(Own, FString(Field)), Json.TextOr(FBSFlatJson::Key(Base, FString(Field)), FString()));
	};
	// Une liste du profil remplace celle des défauts ; un corps sans jambes articulées ne reprend aucun os des défauts
	const bool bNoLegs = Json.BoolOr(FBSFlatJson::Key(Own, TEXT("no_legs")), false);
	const auto Where = [&Json, &Base, &Own](const TCHAR* Field, bool bOwnOnly)
	{
		const FString Mine = FBSFlatJson::Key(Own, FString(Field));
		return bOwnOnly || Json.ArrayNum(Mine) > 0 ? Mine : FBSFlatJson::Key(Base, FString(Field));
	};
	const auto Shares = [&Json, &Where, bNoLegs](const TCHAR* Bones, const TCHAR* Parts, FBSBodyShares& Value)
	{
		Value.Bones = Json.Texts(Where(Bones, bNoLegs));
		Value.Share = Json.Numbers(Where(Parts, bNoLegs));
	};

	Out = FBSBodyConfig();
	Out.bEnabled = true;
	Out.Pelvis = Word(TEXT("pelvis"));
	const FString LegKey = Where(TEXT("legs"), bNoLegs);
	for (int32 I = 0; I < Json.ArrayNum(LegKey); ++I)
	{
		const TArray<FString> Names = Json.Texts(FBSFlatJson::Key(LegKey, I));
		FLegNames& Leg = Out.Legs.AddDefaulted_GetRef();
		Leg.Thigh = Names.Num() > 0 ? Names[0] : FString();
		Leg.Shin = Names.Num() > 1 ? Names[1] : FString();
		Leg.Foot = Names.Num() > 2 ? Names[2] : FString();
		Leg.Toe = Names.Num() > 3 ? Names[3] : FString();
	}
	Shares(TEXT("spine"), TEXT("spine_keep"), Out.Spine);
	Shares(TEXT("look_bones"), TEXT("look_share"), Out.Look);
	Shares(TEXT("hit_bones"), TEXT("hit_share"), Out.Hit);
	Shares(TEXT("breath_bones"), TEXT("breath_share"), Out.Breath);
	Out.FullTokens = Json.Texts(Where(TEXT("full_body"), false));
	Out.LocoTokens = Json.Texts(Where(TEXT("locomotion"), false));
	Out.LayeredClips = Json.Texts(Where(TEXT("layered_clips"), true));
	Out.GaitClip = Word(TEXT("gait_clip"));
	Out.GaitData = Word(TEXT("gait_data"));

	const FString PawKey = FBSFlatJson::Key(Own, TEXT("paws"));
	for (int32 I = 0; I < Json.ArrayNum(PawKey); ++I)
	{
		const FString One = FBSFlatJson::Key(PawKey, I);
		const TArray<float> Home = Json.Numbers(FBSFlatJson::Key(One, TEXT("home")));
		FPaw& Paw = Out.Paws.AddDefaulted_GetRef();
		Paw.Bone = Json.TextOr(FBSFlatJson::Key(One, TEXT("bone")), FString());
		if (Home.Num() == 2) { Paw.HomeM = FVector2D(Home[0], Home[1]); }
	}
	for (int32 I = 0; I < static_cast<int32>(EBSBodyPosture::Count); ++I)
	{
		FBSBodyPostureConfig& Held = Out.Postures.AddDefaulted_GetRef();
		const FString At = FBSFlatJson::Key(FBSFlatJson::Key(Own, TEXT("postures")), FString(FBSFoeMood::Key(static_cast<EBSBodyPosture>(I))));
		const FString Turns = FBSFlatJson::Key(At, TEXT("turn"));
		for (int32 K = 0; K < Json.ArrayNum(Turns); ++K)
		{
			const TArray<float> N = Json.Numbers(FBSFlatJson::Key(FBSFlatJson::Key(Turns, K), TEXT("deg")));
			if (N.Num() != 3) { continue; }
			Held.Bones.Add(Json.TextOr(FBSFlatJson::Key(FBSFlatJson::Key(Turns, K), TEXT("bone")), FString()));
			Held.TurnDeg.Add(FVector(N[0], N[1], N[2]));
		}
		const TArray<float> Shift = Json.Numbers(FBSFlatJson::Key(At, TEXT("shift_m")));
		if (Shift.Num() == 3) { Held.ShiftM = FVector(Shift[0], Shift[1], Shift[2]); }
		Held.InS = Json.NumberOr(FBSFlatJson::Key(At, TEXT("in_s")), Held.InS);
		Held.OutS = Json.NumberOr(FBSFlatJson::Key(At, TEXT("out_s")), Held.OutS);
		Held.ShakeDeg = Json.NumberOr(FBSFlatJson::Key(At, TEXT("shake_deg")), 0.f);
	}
	Out.LateWindupClip = Word(TEXT("late_windup_clip"));
	Out.LateStrikeClip = Word(TEXT("late_strike_clip"));
	Num(TEXT("travel_deg"), Out.TravelDeg);
	Num(TEXT("carry_forward_m"), Out.CarryForwardM);
	Num(TEXT("carry_pitch_deg"), Out.CarryPitchDeg);

	FBSBodyGaitConfig& G = Out.Gait;
	Num(TEXT("cycle_s"), G.CycleS);
	Num(TEXT("ref_speed_ms"), G.RefSpeedMS);
	Num(TEXT("cadence_exp"), G.CadenceExp);
	Num(TEXT("duty"), G.Duty);
	Num(TEXT("duty_min"), G.DutyMin);
	Num(TEXT("stride_legs"), G.StrideLegs);
	Num(TEXT("center_legs"), G.CenterLegs);
	Num(TEXT("lift_mult"), G.LiftMult);
	Num(TEXT("lift_min_legs"), G.LiftMinLegs);
	Num(TEXT("bob_mult"), G.BobMult);
	Num(TEXT("width_mult"), G.WidthMult);
	Num(TEXT("tilt_mult"), G.TiltMult);
	float Flag = 0.f;
	Num(TEXT("hover"), Flag);
	G.bHover = Flag > 0.5f;
	Flag = Out.bFeet ? 1.f : 0.f;
	Num(TEXT("feet"), Flag);
	Out.bFeet = Flag > 0.5f && !G.bHover;

	Num(TEXT("move_min_ms"), Out.MoveMinMS);
	Num(TEXT("move_full_ms"), Out.MoveFullMS);
	Num(TEXT("in_s"), Out.InS);
	Num(TEXT("out_s"), Out.OutS);
	Num(TEXT("action_delay_s"), Out.ActionDelayS);
	Num(TEXT("pelvis_yaw"), Out.PelvisYaw);
	Num(TEXT("inertia_mult"), Out.InertiaMult);
	Num(TEXT("inertia_min_s"), Out.InertiaMinS);
	Num(TEXT("step_legs"), Out.StepLegs);
	Num(TEXT("step_yaw_deg"), Out.StepYawDeg);
	Num(TEXT("step_s"), Out.StepS);
	Num(TEXT("step_lift_legs"), Out.StepLiftLegs);
	Num(TEXT("contact_legs"), Out.ContactLegs);
	Num(TEXT("ground_max_m"), Out.GroundMaxM);
	Num(TEXT("drop_legs"), Out.DropLegs);
	Num(TEXT("slope_deg"), Out.SlopeDeg);
	Num(TEXT("lean_gain"), Out.LeanGain);
	Num(TEXT("lean_max_deg"), Out.LeanMaxDeg);
	Num(TEXT("brake_dip_m"), Out.BrakeDipM);
	Num(TEXT("look_yaw_deg"), Out.LookYawDeg);
	Num(TEXT("look_pitch_deg"), Out.LookPitchDeg);
	Num(TEXT("look_rate"), Out.LookRate);
	Num(TEXT("look_action"), Out.LookAction);
	Num(TEXT("hit_deg"), Out.HitDeg);
	Num(TEXT("hit_heavy"), Out.HitHeavy);
	Num(TEXT("hit_omega"), Out.HitOmega);
	Num(TEXT("hit_damping"), Out.HitDamping);
	Num(TEXT("hit_push_m"), Out.HitPushM);
	Num(TEXT("hit_rigid"), Out.HitRigid);
	Num(TEXT("breath_deg"), Out.BreathDeg);
	Num(TEXT("breath_hz"), Out.BreathHz);
	Num(TEXT("breath_effort"), Out.BreathEffort);
	Num(TEXT("sway_m"), Out.SwayM);
	Num(TEXT("sway_hz"), Out.SwayHz);
	return true;
}

EBSBodyClip FBSBodyConfig::Classify(const FString& Clip) const
{
	if (LayeredClips.Contains(Clip)) { return EBSBodyClip::Layered; }
	const FString Name = Clip.ToLower();
	for (const FString& Token : FullTokens)
	{
		if (Name.Contains(Token.ToLower())) { return EBSBodyClip::Full; }
	}
	for (const FString& Token : LocoTokens)
	{
		if (Name.Contains(Token.ToLower())) { return EBSBodyClip::Loco; }
	}
	return EBSBodyClip::Layered;
}

// --- Liaison au squelette -----------------------------------------------------------------------------------------------

bool FBSBodyPose::Bind(const FBSPoseSkeleton& InSkeleton, const FBSPoseFrame& InFrame, const FBSBodyConfig& InConfig)
{
	Skeleton = InSkeleton;
	Frame = InFrame;
	Config = InConfig;
	bBound = false;
	// Tout ce qui est rangé par os ou par jambe repart avec ce squelette (niveau de détail, os cachés). Phase de marche,
	// vitesse et choc restent : le corps ne sursaute pas au changement.
	Legs.Reset();
	Feet.Reset();
	FeetWorld.Reset();
	LowerBody.Reset();
	Paws.Reset();
	PostureBones.Reset();
	Prev.Reset();
	PrevPrev.Reset();
	Gaps.Reset();
	GapS = 0.0;
	Pelvis = Skeleton.Find(Config.Pelvis);
	if (Pelvis < 0 || !BodyBones(Skeleton, Config.Spine, SpineBones) || !BodyBones(Skeleton, Config.Look, LookBones)
		|| !BodyBones(Skeleton, Config.Hit, HitBones) || !BodyBones(Skeleton, Config.Breath, BreathBones))
	{
		return false;
	}
	for (const FBSBodyConfig::FLegNames& Names : Config.Legs)
	{
		FBSBodyLeg Leg;
		Leg.Thigh = Skeleton.Find(Names.Thigh);
		Leg.Shin = Skeleton.Find(Names.Shin);
		Leg.Foot = Names.Foot.IsEmpty() ? -1 : Skeleton.Find(Names.Foot);
		Leg.Toe = Names.Toe.IsEmpty() ? -1 : Skeleton.Find(Names.Toe);
		if (!Leg.IsValid() || (Leg.Foot < 0 && !Names.Foot.IsEmpty()) || (Leg.Toe < 0 && !Names.Toe.IsEmpty()))
		{
			return false;
		}
		// Contact : le sol sous le dernier os de la jambe au repos
		const FBSPoseBone Contact = Skeleton.Global(Skeleton.Rest, Leg.ContactBone());
		const FVector Ground = Contact.Pos - Frame.Up * FVector::DotProduct(Contact.Pos, Frame.Up);
		Leg.Tip = Contact.ToLocal(Ground);
		Leg.Home = Config.Legs.Num() > 2 ? FVector::DotProduct(Ground, Frame.Forward) : 0.0;
		const FVector Hip = Skeleton.Global(Skeleton.Rest, Leg.Thigh).Pos;
		const FVector Knee = Skeleton.Global(Skeleton.Rest, Leg.Shin).Pos;
		const FVector End = Leg.Foot >= 0 ? Skeleton.Global(Skeleton.Rest, Leg.Foot).Pos : Ground;
		Leg.Length = (Knee - Hip).Size() + (End - Knee).Size();
		Legs.Add(Leg);
		Feet.AddDefaulted();
		FeetWorld.Add(FVector::ZeroVector);
	}
	for (const FBSBodyConfig::FPaw& Named : Config.Paws)
	{
		FPaw Paw;
		Paw.Bone = Skeleton.Find(Named.Bone);
		if (Paw.Bone < 0) { return false; }
		Paw.Home = (Frame.Right * Named.HomeM.X + Frame.Forward * Named.HomeM.Y) * Frame.UnitsPerM;
		Paw.Tip = Skeleton.Global(Skeleton.Rest, Paw.Bone).ToLocal(Paw.Home);
		Paws.Add(Paw);
	}
	for (const FBSBodyPostureConfig& Held : Config.Postures)
	{
		TArray<int32>& Bones = PostureBones.AddDefaulted_GetRef();
		for (const FString& Name : Held.Bones) { Bones.Add(Skeleton.Find(Name)); } // absent : cette part de la tenue manque, le corps vit
	}
	for (int32 I = 0; I < Skeleton.Num(); ++I)
	{
		bool bLower = false;
		// Dans une jambe, ou porté par le bassin sans passer par la colonne
		for (int32 B = I; B >= 0 && !bLower; B = Skeleton.Parents[B])
		{
			for (const FBSBodyLeg& Leg : Legs) { bLower = bLower || B == Leg.Thigh; }
			if (SpineBones.Contains(B)) { break; }
			bLower = bLower || B == Pelvis;
		}
		LowerBody.Add(bLower ? 1 : 0);
	}
	BindTracks();
	bArmsSeen = false;
	ArmsLateS = 0.0;
	bBound = true;
	return true;
}

void FBSBodyPose::Reset()
{
	bStarted = false;
	bArmsSeen = false;
	ArmsLateS = 0.0;
	Prev.Reset();
	PrevPrev.Reset();
	Gaps.Reset();
	GapS = 0.0;
	for (FFoot& Foot : Feet) { Foot = FFoot(); }
	LegWeight = 0.0;
	Drop = 0.0;
}

void FBSBodyPose::Turn(TArray<FBSPoseBone>& Locals, int32 Bone, const FBSPoseQuat& Rot) const
{
	const int32 Parent = Skeleton.Parents[Bone];
	const FBSPoseQuat Held = Parent >= 0 ? Skeleton.Global(Locals, Parent).Rot : FBSPoseQuat();
	Locals[Bone].Rot = (Held.Inverse() * Rot * Held * Locals[Bone].Rot).Normalized();
}

void FBSBodyPose::Shift(TArray<FBSPoseBone>& Locals, int32 Bone, const FVector& By) const
{
	const int32 Parent = Skeleton.Parents[Bone];
	if (Parent < 0)
	{
		Locals[Bone].Pos = Locals[Bone].Pos + By;
		return;
	}
	const FBSPoseBone Held = Skeleton.Global(Locals, Parent);
	Locals[Bone].Pos = Locals[Bone].Pos + Held.Rot.Inverse().Rotate(By) / Held.Scale;
}

FBSPoseQuat FBSBodyPose::Tilted(const FVector& Deg) const
{
	return FBSPoseQuat::AroundAxis(Frame.Up, Deg.Y * BodyRad) * FBSPoseQuat::AroundAxis(Frame.Right, Deg.X * BodyRad) * FBSPoseQuat::AroundAxis(Frame.Forward * -1.0, Deg.Z * BodyRad);
}

double FBSBodyPose::YawOf(const FBSPoseBone& Flat)
{
	const FVector F = Flat.Rot.Rotate(FVector(0.0, 1.0, 0.0));
	return std::atan2(F.Y, F.X);
}

// --- Clip, allure et fondu ----------------------------------------------------------------------------------------------

void FBSBodyPose::Blend(const FBSBodyInput& In, const FBSBodyGaitTable* Gait, TArray<FBSPoseBone>& Locals)
{
	if (!bBound || Locals.Num() != Skeleton.Num())
	{
		return;
	}
	const double Dt = FMath::Clamp(In.Dt, 0.0, BodyMaxStepS);
	const FBSBodyGaitTable* Used = Gait && Gait->IsValid() && Gait->GetLegs().Num() == Legs.Num() && !Config.Gait.bHover && Legs.Num() > 0 ? Gait : nullptr;
	if (!bStarted || (In.Flat.Pos - LastPos).Size() > BodyTeleportCm)
	{
		Reset();
		bStarted = true;
		SeenClip = In.ClipSerial;
		SeenHit = In.HitSerial;
		LastYaw = YawOf(In.Flat);
		BreathPhase = BSBodyMath::Wrap01(In.Seed * 0.61803);
		SwayPhase = BSBodyMath::Wrap01(In.Seed * 0.41421);
		Phase = BSBodyMath::Wrap01(In.Seed * 0.73205);
	}
	LastPos = In.Flat.Pos;
	PlayTrack(In, Locals);
	Move(In, Dt, Used);
	if (Used && LegWeight > 0.0)
	{
		MixGait(In, *Used, Locals);
	}
	TurnPaws(Locals);
	Smooth(In, Dt, Locals);
	AimFeet(In, Dt, Used, Locals);
}

void FBSBodyPose::Move(const FBSBodyInput& In, double Dt, const FBSBodyGaitTable* Gait)
{
	const FVector Local = In.Flat.Rot.Inverse().Rotate(In.Velocity) * 0.01;
	const FVector2D Now(FVector::DotProduct(Local, Frame.Right), FVector::DotProduct(Local, Frame.Forward));
	const FVector2D Before = Vel;
	// Lu avant le lissage : le pied doit se lever dès l'image où le corps freine ou change de sens
	Swerve = FMath::Max(BSBodyMath::Smooth01(((Now - Vel).Size() - BodySwerveFrom) / BodySwerveSpan), Swerve - Dt / BodySwerveS);
	Vel = Vel + (Now - Vel) * BSBodyMath::Follow(22.0, Dt);
	if (Dt > 1e-6)
	{
		// Accélération lue après la rotation du corps : un virage serré compte comme un appel latéral
		Accel = Accel + ((Vel - Before) / Dt - Accel) * BSBodyMath::Follow(10.0, Dt);
	}
	const double Speed = Vel.Size();
	MovingS = Speed > Config.MoveMinMS ? MovingS + Dt : 0.0;
	double Target = 0.0;
	if (Gait && In.bGround && In.Kind != EBSBodyClip::Full)
	{
		Target = BSBodyMath::Smooth01((Speed - Config.MoveMinMS) / FMath::Max(static_cast<double>(Config.MoveFullMS - Config.MoveMinMS), 0.01));
		// La fente d'un coup (40 à 60 cm) se joue plantée : l'allure n'entre que si le déplacement dure
		if (In.Kind == EBSBodyClip::Layered && LegWeight < 0.3 && MovingS < Config.ActionDelayS) { Target = 0.0; }
	}
	const double Pace = Dt / FMath::Max(static_cast<double>(Target > LegWeight ? Config.InS : Config.OutS), 0.01);
	LegWeight = LegWeight + FMath::Clamp(Target - LegWeight, -Pace, Pace);

	if (Speed > 0.25)
	{
		const double Angle = std::atan2(Vel.X, Vel.Y); // + = vers la droite
		bBackward = LegWeight < 0.05 ? std::fabs(Angle) > 0.5 * BodyPi : BSBodyMath::Backward(bBackward, Angle);
		const double Wanted = bBackward ? BSBodyMath::WrapPi(Angle + BodyPi) : Angle;
		Fold = LegWeight < 0.05 ? Wanted : Fold + (Wanted - Fold) * BSBodyMath::Follow(12.0, Dt);
	}
	bGaitReady = Gait != nullptr;
	if (Gait)
	{
		const double LegM = Legs[0].Length / Frame.UnitsPerM;
		Stride = FBSBodyStride::Solve(Config.Gait, Gait->GetLengthS(), Speed, LegM);
		if (LegWeight > 0.0)
		{
			Phase = BSBodyMath::Wrap01(Phase + (bBackward ? -Dt : Dt) / Stride.CycleS);
		}
	}
	// Essoufflement : monte à l'effort, redescend en quelques secondes
	const bool bWork = Speed > 2.0 || In.Kind != EBSBodyClip::Loco;
	Effort = Effort + ((bWork ? 1.0 : 0.0) - Effort) * BSBodyMath::Follow(bWork ? 0.6 : 0.22, Dt);
}

void FBSBodyPose::MixGait(const FBSBodyInput& In, const FBSBodyGaitTable& Gait, TArray<FBSPoseBone>& Locals)
{
	TArray<FBSPoseBone> Walk;
	Gait.Sample(Phase, Walk);
	if (Walk.Num() != Locals.Num())
	{
		return;
	}
	if (Config.Gait.TiltMult != 1.f)
	{
		const double Kept = Config.Gait.TiltMult;
		Walk[Pelvis].Rot = FBSPoseQuat::Slerp(Skeleton.Rest[Pelvis].Rot, Walk[Pelvis].Rot, Kept);
		for (const int32 Bone : SpineBones) { Walk[Bone].Rot = FBSPoseQuat::Slerp(Skeleton.Rest[Bone].Rot, Walk[Bone].Rot, Kept); }
	}
	// Rebond du bassin mis à l'échelle autour de sa hauteur moyenne
	if (Config.Gait.BobMult != 1.f)
	{
		const double Hip = FVector::DotProduct(Skeleton.Global(Walk, Legs[0].Thigh).Pos + Skeleton.Global(Walk, Legs.Last().Thigh).Pos, Frame.Up) * 0.5;
		Shift(Walk, Pelvis, Frame.Up * ((Hip - Gait.GetPelvisMean()) * (Config.Gait.BobMult - 1.0)));
	}
	const double W = LegWeight;
	if (In.Kind == EBSBodyClip::Layered)
	{
		TArray<FBSPoseQuat> Held;
		for (int32 I = 0; I < SpineBones.Num(); ++I)
		{
			const FBSPoseQuat Clip = Skeleton.Global(Locals, SpineBones[I]).Rot;
			const FBSPoseQuat Legged = Skeleton.Global(Walk, SpineBones[I]).Rot;
			Held.Add(FBSPoseQuat::Slerp(Clip, Legged, W * (1.0 - Config.Spine.Share[I])));
		}
		for (int32 I = 0; I < Locals.Num(); ++I)
		{
			if (LowerBody[I] != 0) { Locals[I] = FBSPoseBone::Mix(Locals[I], Walk[I], W); }
		}
		// Colonne : chaque os garde sa part de l'orientation du geste, quoi que fasse le bassin
		for (int32 I = 0; I < SpineBones.Num(); ++I)
		{
			const int32 Parent = Skeleton.Parents[SpineBones[I]];
			Locals[SpineBones[I]].Rot = (Skeleton.Global(Locals, Parent).Rot.Inverse() * Held[I]).Normalized();
		}
	}
	else
	{
		for (int32 I = 0; I < Locals.Num(); ++I) { Locals[I] = FBSPoseBone::Mix(Locals[I], Walk[I], W); }
	}
	// Marche de côté : le bassin s'ouvre vers le déplacement, la colonne rend le lacet, le buste reste de face
	const double Open = Fold * Config.PelvisYaw * W;
	if (std::fabs(Open) > 1e-4)
	{
		const FVector Before = Skeleton.Global(Locals, Pelvis).Pos;
		Turn(Locals, Pelvis, FBSPoseQuat::AroundAxis(Frame.Up, Open));
		Shift(Locals, Pelvis, Before - Skeleton.Global(Locals, Pelvis).Pos);
		double Given = 0.0;
		for (int32 I = 0; I < SpineBones.Num(); ++I)
		{
			const double Part = I + 1 == SpineBones.Num() ? 1.0 : static_cast<double>(Config.Spine.Share[I]);
			Turn(Locals, SpineBones[I], FBSPoseQuat::AroundAxis(Frame.Up, -Open * (Part - Given)));
			Given = Part;
		}
	}
}

void FBSBodyPose::TurnPaws(TArray<FBSPoseBone>& Locals) const
{
	const double Part = BSBodyMath::Smooth01(Vel.Size() / 0.6);
	if (Paws.Num() == 0 || Part <= 0.0) { return; }
	// Le clip avance tout droit : sa foulée à plat est tournée vers le vrai déplacement, la levée reste celle du clip
	const FBSPoseQuat Way = FBSPoseQuat::AroundAxis(Frame.Up, std::atan2(Vel.X, Vel.Y));
	TArray<FVector> Tips;
	for (const FPaw& Paw : Paws)
	{
		const FVector Tip = Skeleton.Global(Locals, Paw.Bone).ToParent(Paw.Tip);
		const FVector Off = Tip - Paw.Home;
		const FVector Flat = Off - Frame.Up * FVector::DotProduct(Off, Frame.Up);
		Tips.Add(Tip + (Way.Rotate(Flat) - Flat) * Part);
	}
	StandOnPaws(Tips, Locals);
}

void FBSBodyPose::StandOnPaws(const TArray<FVector>& Tips, TArray<FBSPoseBone>& Locals) const
{
	for (int32 I = 0; I < Paws.Num(); ++I)
	{
		const int32 Bone = Paws[I].Bone;
		const FBSPoseBone Now = Skeleton.Global(Locals, Bone);
		const FVector From = Now.ToParent(Paws[I].Tip) - Now.Pos;
		Turn(Locals, Bone, FBSPoseQuat::Arc(From.GetSafeNormal(), (Tips[I] - Now.Pos).GetSafeNormal()));
		// Sans genou, le reste de l'écart glisse sous la carapace
		const FVector Left = Tips[I] - Skeleton.Global(Locals, Bone).ToParent(Paws[I].Tip);
		const double Most = 0.2 * Frame.UnitsPerM;
		Shift(Locals, Bone, Left * FMath::Min(1.0, Most / FMath::Max(Left.Size(), 1e-6)));
	}
}

void FBSBodyPose::Smooth(const FBSBodyInput& In, double Dt, TArray<FBSPoseBone>& Locals)
{
	GapT += Dt;
	// Geste écrit : un bassin très tourné fait dévier la jambe pendant le fondu des os ; le bout du pied, lui, va droit à sa place
	const auto End = [this](const TArray<FBSPoseBone>& Pose, const FBSBodyLeg& Leg)
	{
		return Leg.Foot >= 0 ? Skeleton.Global(Pose, Leg.Foot).Pos : Skeleton.Global(Pose, Leg.Shin).ToParent(Leg.Tip);
	};
	const bool bGuide = Config.Tracks.IsValidIndex(In.Track) && !In.bStance && !Config.Gait.bHover;
	TArray<FVector>& Ends = SmoothEnds;
	Ends.Reset();
	for (int32 I = 0; bGuide && I < Legs.Num(); ++I) { Ends.Add(End(Locals, Legs[I])); }
	if (In.ClipSerial != SeenClip)
	{
		SeenClip = In.ClipSerial;
		Gaps.Reset();
		FootGaps.Reset();
		if (Prev.Num() == Locals.Num())
		{
			for (int32 I = 0; I < Ends.Num(); ++I) { FootGaps.Add(End(Prev, Legs[I]) - Ends[I]); }
			GapS = FMath::Max(In.BlendS * Config.InertiaMult, static_cast<double>(Config.InertiaMinS));
			GapT = Dt;
			const bool bSpeed = PrevPrev.Num() == Locals.Num() && PrevDt > 1e-4;
			for (int32 I = 0; I < Locals.Num(); ++I)
			{
				FGap& Gap = Gaps.AddDefaulted_GetRef();
				FBSPoseQuat Q = Prev[I].Rot * Locals[I].Rot.Inverse();
				if (Q.W < 0.0) { Q = FBSPoseQuat(-Q.X, -Q.Y, -Q.Z, -Q.W); }
				const FVector V(Q.X, Q.Y, Q.Z);
				Gap.Angle = 2.0 * std::atan2(V.Size(), Q.W);
				Gap.Axis = V.GetSafeNormal();
				const FVector D = Prev[I].Pos - Locals[I].Pos;
				Gap.Dist = D.Size();
				Gap.Dir = D.GetSafeNormal();
				if (bSpeed)
				{
					FBSPoseQuat S = Prev[I].Rot * PrevPrev[I].Rot.Inverse();
					if (S.W < 0.0) { S = FBSPoseQuat(-S.X, -S.Y, -S.Z, -S.W); }
					Gap.AngleV = 2.0 * FVector::DotProduct(FVector(S.X, S.Y, S.Z), Gap.Axis) / PrevDt;
					Gap.DistV = FVector::DotProduct(Prev[I].Pos - PrevPrev[I].Pos, Gap.Dir) / PrevDt;
				}
			}
		}
	}
	if (Gaps.Num() == Locals.Num() && GapT < GapS)
	{
		for (int32 I = 0; I < Locals.Num(); ++I)
		{
			const FGap& Gap = Gaps[I];
			const double Angle = BSBodyMath::Inertia(Gap.Angle, Gap.AngleV, GapS, GapT);
			if (Angle > 1e-6) { Locals[I].Rot = (FBSPoseQuat::AroundAxis(Gap.Axis, Angle) * Locals[I].Rot).Normalized(); }
			Locals[I].Pos = Locals[I].Pos + Gap.Dir * BSBodyMath::Inertia(Gap.Dist, Gap.DistV, GapS, GapT);
		}
		const double Left = BSBodyMath::Inertia(1.0, 0.0, GapS, GapT);
		for (int32 I = 0; I < Ends.Num() && FootGaps.Num() == Ends.Num(); ++I)
		{
			const FBSBodyLeg& Leg = Legs[I];
			const FBSPoseBone Shin = Skeleton.Global(Locals, Leg.Shin);
			const FVector Knee = Shin.Pos - (Skeleton.Global(Locals, Leg.Thigh).Pos + End(Locals, Leg)) * 0.5;
			const FHeldLeg Now = HeldLeg(Leg, Locals);
			BodyReach(Skeleton, Locals, Leg.Thigh, Leg.Shin, Leg.Foot >= 0 ? Locals[Leg.Foot].Pos : Leg.Tip, Ends[I] + FootGaps[I] * Left, Knee);
			SetSole(Leg, Now.Rot, Now.High + FVector::DotProduct(Ends[I] + FootGaps[I] * Left - Now.End, Frame.Up), Locals);
		}
	}
	else
	{
		Gaps.Reset();
	}
	EaseArms(In, Dt, Locals);
	if (Dt > 1e-6)
	{
		PrevPrev = Prev;
		Prev = Locals;
		PrevDt = Dt;
	}
}

void FBSBodyPose::AimFeet(const FBSBodyInput& In, double Dt, const FBSBodyGaitTable* Gait, const TArray<FBSPoseBone>& Locals)
{
	for (int32 I = 0; I < Legs.Num(); ++I)
	{
		const FBSBodyLeg& Leg = Legs[I];
		FFoot& Foot = Feet[I];
		// Pied du clip
		const FVector Tip = Skeleton.Global(Locals, Leg.ContactBone()).ToParent(Leg.Tip);
		const FBSPoseBone Shin = Skeleton.Global(Locals, Leg.Shin);
		const FBSPoseBone End = Leg.Foot >= 0 ? Skeleton.Global(Locals, Leg.Foot) : Shin;
		const FVector EndPos = Leg.Foot >= 0 ? End.Pos : Tip;
		// Un clip qui enfonce le pied dans la dalle (un coup d'épée allait à 13 cm dessous) : la pointe s'arrête au sol
		const double Sunk = In.bGround && In.Kind != EBSBodyClip::Full && !Config.Gait.bHover ? -FVector::DotProduct(Tip, Frame.Up) - BodySoleLegs * Leg.Length : 0.0;
		Foot.Want = Tip + Frame.Up * FMath::Max(Sunk, 0.0);
		Foot.Rot = End.Rot;
		Foot.Knee = Shin.Pos - (Skeleton.Global(Locals, Leg.Thigh).Pos + EndPos) * 0.5;
		const double High = FVector::DotProduct(Tip, Frame.Up);
		Foot.bContact = In.bGround && In.Kind != EBSBodyClip::Full && High < Config.ContactLegs * Leg.Length;
		// Geste de riposte : l'appui trouvé en arrivant est gardé jusqu'au bout, puis rendu au clip
		const bool bLoose = (In.LooseLegs >> I & 1) != 0;
		const bool bStand = In.bStance && In.bGround && LegWeight <= 0.0 && In.Kind != EBSBodyClip::Full;
		if (bStand && Foot.Stance <= 0.0 && Foot.bContact)
		{
			Foot.StandAt = Foot.Want;
			Foot.StandRot = Foot.Rot;
			Foot.StandKnee = Foot.Knee;
			Foot.Stance = 1.0;
		}
		Foot.Stance = bStand && Foot.Stance > 0.0 ? 1.0 : FMath::Max(Foot.Stance - Dt / 0.15, 0.0);
		Foot.Held = Foot.Held + FMath::Clamp((bLoose ? 0.0 : 1.0) - Foot.Held, -Dt / 0.1, Dt / 0.15);
		if (Foot.Stance > 0.0)
		{
			Foot.Want = Foot.Want + (Foot.StandAt - Foot.Want) * Foot.Stance;
			Foot.Rot = FBSPoseQuat::Slerp(Foot.Rot, Foot.StandRot, Foot.Stance);
			Foot.Knee = Foot.Knee + (Foot.StandKnee - Foot.Knee) * Foot.Stance;
			Foot.bContact = Foot.bContact || bStand;
		}
		Foot.bContact = Foot.bContact && !bLoose;
		if (!Gait || LegWeight <= 0.0)
		{
			continue;
		}
		// Pied de l'allure : à l'appui, il recule exactement à la vitesse du corps
		const FBSBodyGaitConfig& G = Config.Gait;
		const FBSBodyFootPhase Now = Gait->Warp(I, Phase, Stride.Duty);
		const FBSBodyGaitTable::FLeg& Track = Gait->GetLegs()[I];
		const FVector Raw = Gait->TipAt(I, Now.Clip);
		const FVector Land = Gait->TipAt(I, Track.Mid - Track.In);
		const FVector Leave = Gait->TipAt(I, Track.Mid + Track.Out);
		const FVector Under = Gait->TipAt(I, Track.Mid);
		const double Span = FVector::DotProduct(Land - Leave, Frame.Forward);
		double Along = 0.0; // −0,5 : fin d'appui ; +0,5 : pose
		double Rise = 0.0;
		if (Now.bStance)
		{
			Along = 0.5 - Now.T;
		}
		else
		{
			Along = FMath::Clamp(FVector::DotProduct(Raw - Leave, Frame.Forward) / FMath::Max(Span, 1e-3), -0.35, 1.3) - 0.5;
			// Au ras du sol, le pied va déjà à la vitesse du sol : une seule courbe douce du lever à la pose, jamais de bond
			const double Slide = FMath::Min((1.0 - Stride.Duty) / FMath::Max(static_cast<double>(Stride.Duty), 0.05), BodySwingMost) * BodySwingEase;
			const double T = Now.T, Swing = T * T * (3.0 - 2.0 * T) - 0.5 - Slide * T * (2.0 * T * T - 3.0 * T + 1.0);
			// Allure installée seulement : pendant le fondu, un pied tendu plus loin ferait plonger le bassin sous le geste
			const double Settled = BSBodyMath::Smooth01((LegWeight - 0.6) / 0.3);
			Along = FMath::Lerp(Along, Swing, Settled);
			const double Floor = FVector::DotProduct(Leave + (Land - Leave) * Now.T, Frame.Up);
			const double Arc = std::sqrt(std::sin(BodyPi * Now.T)); // le pied quitte le sol franchement et s'y pose franchement
			Rise = FMath::Max(FMath::Max(FVector::DotProduct(Raw, Frame.Up) - Floor, 0.0) * G.LiftMult, Arc * G.LiftMinLegs * Leg.Length);
		}
		const double Reach = Along * Stride.StrideM * Frame.UnitsPerM;
		const FBSPoseQuat Path = FBSPoseQuat::AroundAxis(Frame.Up, Fold);
		const FBSPoseQuat Hips = FBSPoseQuat::AroundAxis(Frame.Up, Fold * Config.PelvisYaw);
		const double Side = FVector::DotProduct(Under, Frame.Right) * G.WidthMult;
		const FVector Center = Hips.Rotate(Frame.Right * Side + Frame.Forward * Leg.Home) + Path.Rotate(Frame.Forward) * ((bBackward ? -1.0 : 1.0) * G.CenterLegs * Leg.Length);
		const FVector Walk = Center + Path.Rotate(Frame.Forward) * Reach + Frame.Up * Rise;
		const FBSPoseQuat Step = FBSPoseQuat::AroundAxis(Frame.Up, Fold * 0.8);
		// Les pieds passent à l'allure avant le reste : à mi-poids, un pied posé ne flotte pas entre le sol et celui du clip
		const double W = BSBodyMath::Smooth01(LegWeight * 2.0);
		Foot.Want = Foot.Want + (Walk - Foot.Want) * W;
		Foot.Rot = FBSPoseQuat::Slerp(Foot.Rot, Step * Gait->FootAt(I, Now.Clip), W);
		Foot.Knee = Foot.Knee + (Step.Rotate(Gait->KneeAt(I, Now.Clip)) - Foot.Knee) * W;
		if (LegWeight > 0.25) { Foot.bContact = Now.bStance; }
	}
}

// --- Geste écrit --------------------------------------------------------------------------------------------------------

void FBSBodyPose::BindTracks()
{
	const TCHAR* const Arms[2][3] = {{TEXT("LeftArm"), TEXT("LeftForeArm"), TEXT("LeftHand")}, {TEXT("RightArm"), TEXT("RightForeArm"), TEXT("RightHand")}};
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (int32 I = 0; I < 3; ++I) { ArmBones[Side][I] = Skeleton.Find(FString(Arms[Side][I])); }
	}
	NeckBones[2] = Skeleton.Find(TEXT("Head"));
	NeckBones[1] = Skeleton.Find(TEXT("Neck"));
	NeckBones[0] = NeckBones[1] >= 0 ? Skeleton.Parents[NeckBones[1]] : -1;
	if (NeckBones[0] >= 0 && NeckBones[2] >= 0)
	{
		NeckRest = Skeleton.Global(Skeleton.Rest, NeckBones[0]).Rot.Inverse() * Skeleton.Global(Skeleton.Rest, NeckBones[2]).Rot;
	}
	TrackBones.Reset();
	for (const FBSGestureTrack& Track : Config.Tracks)
	{
		FTrackBones& Bound = TrackBones.AddDefaulted_GetRef();
		for (const FBSGestureTrack::FTurn& Each : Track.Turns) { Bound.Turned.Add(Skeleton.Find(Each.Bone)); }
		// Parents d'abord, quel que soit l'ordre du fichier
		for (int32 Bone = 0; Bone < Skeleton.Num(); ++Bone)
		{
			for (int32 At = 0; At < Bound.Turned.Num(); ++At)
			{
				if (Bound.Turned[At] == Bone) { Bound.Order.Add(At); }
			}
		}
	}
}

FBSBodyPose::FHeldLeg FBSBodyPose::HeldLeg(const FBSBodyLeg& Leg, const TArray<FBSPoseBone>& Locals) const
{
	FHeldLeg Out;
	const FBSPoseBone Last = Skeleton.Global(Locals, Leg.Foot >= 0 ? Leg.Foot : Leg.Shin);
	const FBSPoseBone Shin = Skeleton.Global(Locals, Leg.Shin);
	Out.End = Leg.Foot >= 0 ? Last.Pos : Last.ToParent(Leg.Tip);
	Out.Rot = Last.Rot;
	Out.Knee = Shin.Pos - (Skeleton.Global(Locals, Leg.Thigh).Pos + Out.End) * 0.5;
	Out.High = FVector::DotProduct(Skeleton.Global(Locals, Leg.ContactBone()).ToParent(Leg.Tip), Frame.Up);
	return Out;
}

void FBSBodyPose::SetSole(const FBSBodyLeg& Leg, const FBSPoseQuat& Sole, double High, TArray<FBSPoseBone>& Locals) const
{
	if (Leg.Foot < 0) { return; }
	const double Air = BSBodyMath::Smooth01((High / Leg.Length - 0.05) / 0.12);
	const FBSPoseQuat Flat = Skeleton.Global(Locals, Leg.Shin).Rot.Inverse() * Sole;
	Locals[Leg.Foot].Rot = FBSPoseQuat::Slerp(Flat, Locals[Leg.Foot].Rot, Air).Normalized();
}

void FBSBodyPose::EaseNeck(TArray<FBSPoseBone>& Locals) const
{
	const double Most = Config.NeckMaxDeg * BodyRad;
	if (Most <= 0.0 || NeckBones[0] < 0 || NeckBones[2] < 0) { return; }
	const FBSPoseQuat Straight = Skeleton.Global(Locals, NeckBones[0]).Rot * NeckRest;
	const FBSPoseQuat Head = Skeleton.Global(Locals, NeckBones[2]).Rot;
	const double Angle = FBSPoseQuat::Angle(Straight, Head);
	// Libre jusqu'aux deux tiers, puis de plus en plus retenue : elle s'approche de la borne sans jamais la toucher
	const double Loose = Most * 2.0 / 3.0;
	if (Angle <= Loose) { return; }
	const double Kept = Loose + (Most - Loose) * (1.0 - std::exp(-(Angle - Loose) / (Most - Loose)));
	const FBSPoseQuat Wanted = FBSPoseQuat::Slerp(Straight, Head, Kept / Angle);
	Turn(Locals, NeckBones[1], FBSPoseQuat::Slerp(FBSPoseQuat(), Wanted * Head.Inverse(), 0.5));
	Turn(Locals, NeckBones[2], Wanted * Skeleton.Global(Locals, NeckBones[2]).Rot.Inverse());
}

void FBSBodyPose::EaseArms(const FBSBodyInput& In, double Dt, TArray<FBSPoseBone>& Locals)
{
	constexpr double LateS = 0.25; // le fondu d'une esquive (0,1 s) et l'élan de l'inertie y tiennent
	const bool bWritten = Config.Tracks.IsValidIndex(In.Track) && !In.bStance;
	ArmsLateS = bWritten ? LateS : FMath::Max(ArmsLateS - Dt, 0.0);
	const bool bHeld = bArmsSeen && Config.ArmMaxDegS > 0.f && ArmsLateS > 0.0;
	bool bBehind = false;
	const double Most = Config.ArmMaxDegS * BodyRad * Dt;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			const int32 Bone = ArmBones[Side][I];
			if (Bone < 0) { continue; }
			FBSPoseQuat Now = Skeleton.Global(Locals, Bone).Rot;
			const double Angle = FBSPoseQuat::Angle(ArmsSeen[Side][I], Now);
			if (bHeld && Angle > Most)
			{
				const FBSPoseQuat Kept = FBSPoseQuat::Slerp(ArmsSeen[Side][I], Now, Most / Angle);
				Turn(Locals, Bone, Kept * Now.Inverse());
				Now = Kept;
				bBehind = true;
			}
			ArmsSeen[Side][I] = Now;
		}
	}
	if (bBehind) { ArmsLateS = FMath::Max(ArmsLateS, Dt * 2.0); } // jamais lâchés avant d'avoir rattrapé le clip
	bArmsSeen = true;
}

void FBSBodyPose::PlayTrack(const FBSBodyInput& In, TArray<FBSPoseBone>& Locals)
{
	// Un geste de riposte emprunte des clips à d'autres attaques : leurs gestes écrits ne le suivent pas
	if (In.bStance || !Config.Tracks.IsValidIndex(In.Track) || !TrackBones.IsValidIndex(In.Track)) { return; }
	const FBSGestureTrack& Track = Config.Tracks[In.Track];
	const FTrackBones& Bound = TrackBones[In.Track];
	const double Time = In.TrackS;
	HeldLegs.Reset();
	for (const FBSBodyLeg& Leg : Legs) { HeldLegs.Add(HeldLeg(Leg, Locals)); }
	TArray<FVector>& Tips = HeldTips;
	Tips.Reset();
	for (const FPaw& Paw : Paws) { Tips.Add(Skeleton.Global(Locals, Paw.Bone).ToParent(Paw.Tip)); }

	const FVector By = Track.ShiftM.Vector(Time);
	Shift(Locals, Pelvis, (Frame.Right * By.X + Frame.Forward * By.Y + Frame.Up * By.Z) * Frame.UnitsPerM);
	for (const int32 I : Bound.Order) { Turn(Locals, Bound.Turned[I], Tilted(Track.Turns[I].Deg.Vector(Time))); }
	EaseNeck(Locals);
	for (int32 Side = 0; Side < 2; ++Side) { PlayHand(Track.Hands[Side], Side, Time, Locals); }

	// En marchant, l'allure place les pieds : le grand écart du geste s'efface pour qu'aucun ne glisse à la réception
	const double Wide = 1.0 - 0.7 * BSBodyMath::Smooth01(Vel.Size() / 1.5);
	// Les pieds restent où le clip les a posés, plus ce que le geste leur demande ; un corps qui flotte les laisse au bassin
	for (int32 I = 0; I < Legs.Num(); ++I)
	{
		const FBSBodyLeg& Leg = Legs[I];
		const bool bAsked = Track.Feet.IsValidIndex(I) && Track.Feet[I].IsValid();
		if (Config.Gait.bHover && !bAsked) { continue; }
		const FHeldLeg After = HeldLeg(Leg, Locals);
		FHeldLeg Goal = Config.Gait.bHover ? After : HeldLegs[I];
		Goal.Knee = Goal.Knee + After.Knee; // le genou s'ouvre à mi-chemin du bassin
		if (bAsked)
		{
			const FVector Off = Track.Feet[I].Vector(Time);
			const FBSPoseQuat Out = FBSPoseQuat::AroundAxis(Frame.Up, Track.Feet[I].At(Time, 3) * BodyRad);
			Goal.End = Goal.End + (Frame.Right * Off.X + Frame.Forward * Off.Y) * (Frame.UnitsPerM * Wide) + Frame.Up * (Off.Z * Frame.UnitsPerM);
			Goal.High += Off.Z * Frame.UnitsPerM;
			Goal.Rot = Out * Goal.Rot;
			Goal.Knee = Out.Rotate(Goal.Knee);
		}
		BodyReach(Skeleton, Locals, Leg.Thigh, Leg.Shin, Leg.Foot >= 0 ? Locals[Leg.Foot].Pos : Leg.Tip, Goal.End, Goal.Knee);
		SetSole(Leg, Goal.Rot, Goal.High, Locals);
	}
	// Une patte que le geste tourne lui-même quitte le sol ; les autres gardent leur appui
	for (int32 I = 0; I < Paws.Num(); ++I)
	{
		if (Bound.Turned.Contains(Paws[I].Bone)) { Tips[I] = Skeleton.Global(Locals, Paws[I].Bone).ToParent(Paws[I].Tip); }
	}
	// Le clip du mortier qui se cabre enfonçait ses pattes d'appui : sous un geste écrit, un bout de patte s'arrête au sol
	for (FVector& Tip : Tips) { Tip = Tip + Frame.Up * FMath::Max(-FVector::DotProduct(Tip, Frame.Up), 0.0); }
	if (Paws.Num() > 0) { StandOnPaws(Tips, Locals); }
}

void FBSBodyPose::PlayHand(const FBSGestureHand& Hand, int32 Side, double Time, TArray<FBSPoseBone>& Locals) const
{
	const int32 Upper = ArmBones[Side][0], Lower = ArmBones[Side][1], Palm = ArmBones[Side][2];
	if (Upper < 0 || Lower < 0 || Palm < 0) { return; }
	const auto Way = [this](double TurnDeg, double RiseDeg)
	{
		const double Flat = std::cos(RiseDeg * BodyRad);
		return Frame.Forward * (std::cos(TurnDeg * BodyRad) * Flat) + Frame.Right * (std::sin(TurnDeg * BodyRad) * Flat) + Frame.Up * std::sin(RiseDeg * BodyRad);
	};
	if (Hand.At.IsValid())
	{
		const FVector Root = Skeleton.Global(Locals, Upper).Pos;
		const FVector Mid = Skeleton.Global(Locals, Lower).Pos;
		const FVector End = Skeleton.Global(Locals, Palm).Pos;
		const double Long = (Mid - Root).Size() + (End - Mid).Size();
		const double Part = Hand.At.Width > 3 ? FMath::Clamp(Hand.At.At(Time, 3), 0.0, 1.0) : 1.0;
		const FVector Goal = Root + Way(Hand.At.At(Time, 0), Hand.At.At(Time, 1)) * (Hand.At.At(Time, 2) * Long);
		const FVector Pole = Hand.Elbow.IsValid() ? Way(Hand.Elbow.At(Time, 0), Hand.Elbow.At(Time, 1)) * Long : Mid - (Root + End) * 0.5;
		const FVector Bend = (Mid - (Root + End) * 0.5) * (1.0 - Part) + Pole * Part;
		BodyReach(Skeleton, Locals, Upper, Lower, Locals[Palm].Pos, End + (Goal - End) * Part, Bend);
	}
	if (Hand.Blade.IsValid() && Side == 1 && !Config.BladeAxis.IsNearlyZero())
	{
		const double Part = Hand.Blade.Width > 2 ? FMath::Clamp(Hand.Blade.At(Time, 2), 0.0, 1.0) : 1.0;
		const FVector Now = Skeleton.Global(Locals, Palm).Rot.Rotate(Config.BladeAxis);
		const FBSPoseQuat Aimed = FBSPoseQuat::Arc(Now.GetSafeNormal(), Way(Hand.Blade.At(Time, 0), Hand.Blade.At(Time, 1)));
		Turn(Locals, Palm, FBSPoseQuat::Slerp(FBSPoseQuat(), Aimed, Part));
	}
}

// --- Retouches du corps -------------------------------------------------------------------------------------------------

void FBSBodyPose::Plant(const FBSBodyInput& In, TArray<FBSPoseBone>& Locals)
{
	if (!bBound || !bStarted || Locals.Num() != Skeleton.Num())
	{
		return;
	}
	const double Dt = FMath::Clamp(In.Dt, 0.0, BodyMaxStepS);
	TArray<FVector> Tips;
	const bool bPaws = In.bGround && In.Kind != EBSBodyClip::Full;
	for (int32 I = 0; bPaws && I < Paws.Num(); ++I) { Tips.Add(Skeleton.Global(Locals, Paws[I].Bone).ToParent(Paws[I].Tip)); }
	Posture(In, Dt, Locals);
	Upper(In, Dt, Locals);
	if (bPaws) { StandOnPaws(Tips, Locals); } // le corps bascule, les pattes restent où elles sont
	HoldFeet(In, Dt);
	Solve(In, Dt, Locals);
	LastYaw = YawOf(In.Flat);
}

void FBSBodyPose::Posture(const FBSBodyInput& In, double Dt, TArray<FBSPoseBone>& Locals)
{
	const double Alive = In.Kind == EBSBodyClip::Full ? 0.0 : In.Weight;
	const auto Tilt = [this](const FVector& Deg) { return Tilted(Deg); };
	ShakeS = ShakeS + Dt;
	for (int32 P = 0; P < Config.Postures.Num(); ++P)
	{
		const FBSBodyPostureConfig& Held = Config.Postures[P];
		const double To = FMath::Clamp(static_cast<double>(In.Postures[P]), 0.0, 1.0);
		const double Pace = Dt / FMath::Max(static_cast<double>(To > PostureNow[P] ? Held.InS : Held.OutS), 0.01);
		PostureNow[P] = PostureNow[P] + FMath::Clamp(To - PostureNow[P], -Pace, Pace);
		const double Part = BSBodyMath::Smooth01(PostureNow[P]) * Alive;
		if (Part <= 1e-4) { continue; }
		Shift(Locals, Pelvis, (Frame.Right * Held.ShiftM.X + Frame.Forward * Held.ShiftM.Y + Frame.Up * Held.ShiftM.Z) * (Frame.UnitsPerM * Part));
		for (int32 I = 0; I < PostureBones[P].Num(); ++I)
		{
			if (PostureBones[P][I] >= 0) { Turn(Locals, PostureBones[P][I], Tilt(Held.TurnDeg[I] * Part)); }
		}
		if (Held.ShakeDeg > 0.f)
		{
			const double Big = Held.ShakeDeg * Part * Part;
			Turn(Locals, Pelvis, Tilt(FVector(std::sin(ShakeS * 71.0) * 0.5, std::sin(ShakeS * 57.0 + In.Seed), std::sin(ShakeS * 83.0)) * Big));
		}
	}
	if (Config.TravelDeg > 0.f && Alive > 0.0)
	{
		const double Speed = Vel.Size();
		const double Lean = Config.TravelDeg * FMath::Min(Speed / 3.0, 1.2) / FMath::Max(Speed, 1e-3) * Alive;
		Turn(Locals, Pelvis, Tilt(FVector(Vel.Y * Lean, 0.0, Vel.X * Lean)));
	}
}

void FBSBodyPose::Upper(const FBSBodyInput& In, double Dt, TArray<FBSPoseBone>& Locals)
{
	const double Alive = In.Kind == EBSBodyClip::Full ? 0.0 : In.Weight;
	// Penché : le corps se couche dans son accélération, autour des pieds
	if (Config.LeanGain > 0.f && In.bGround && Alive > 0.0)
	{
		const double Most = Config.LeanMaxDeg;
		const double Ahead = FMath::Clamp(Accel.Y * Config.LeanGain, -Most, Most) * BodyRad * Alive;
		const double Aside = FMath::Clamp(Accel.X * Config.LeanGain, -Most, Most) * BodyRad * Alive;
		const FVector Pivot = Skeleton.Global(Locals, Pelvis).Pos;
		const FBSPoseQuat Tilt = FBSPoseQuat::AroundAxis(Frame.Right, Ahead) * FBSPoseQuat::AroundAxis(Frame.Forward * -1.0, Aside);
		Turn(Locals, Pelvis, Tilt);
		Shift(Locals, Pelvis, Tilt.Rotate(Pivot) - Pivot);
	}
	// Freinage : le bassin se tasse, les genoux prennent le choc
	const double Speed = Vel.Size();
	const double Brake = Speed > 0.1 ? -(Accel.X * Vel.X + Accel.Y * Vel.Y) / Speed : 0.0;
	const double DipTo = In.bGround ? FMath::Clamp(Brake / 30.0, 0.0, 1.0) * Config.BrakeDipM * Frame.UnitsPerM : 0.0;
	Dip = Dip + (DipTo - Dip) * BSBodyMath::Follow(DipTo > Dip ? 18.0 : 7.0, Dt);

	// Regard
	double YawTo = 0.0;
	double PitchTo = 0.0;
	if (In.bLook && LookBones.Num() > 0 && Alive > 0.0)
	{
		const FVector Eye = Skeleton.Global(Locals, LookBones.Last()).Pos;
		const FVector To = In.Flat.ToLocal(In.LookAt) - Eye;
		const double Right = FVector::DotProduct(To, Frame.Right);
		const double Ahead = FVector::DotProduct(To, Frame.Forward);
		const double Yaw = std::atan2(Right, Ahead);
		// Derrière lui, la cible n'est plus suivie : la tête revient au lieu de se tordre
		const double Seen = 1.0 - BSBodyMath::Smooth01((std::fabs(Yaw) - 105.0 * BodyRad) / (40.0 * BodyRad));
		const double Part = Seen * Alive * (In.Kind == EBSBodyClip::Layered ? static_cast<double>(Config.LookAction) : 1.0);
		const double Flat = std::sqrt(Right * Right + Ahead * Ahead);
		YawTo = FMath::Clamp(Yaw, -Config.LookYawDeg * BodyRad, Config.LookYawDeg * BodyRad) * Part;
		PitchTo = FMath::Clamp(std::atan2(FVector::DotProduct(To, Frame.Up), FMath::Max(Flat, 1.0)), -Config.LookPitchDeg * BodyRad, Config.LookPitchDeg * BodyRad) * Part;
	}
	LookYaw = LookYaw + (YawTo - LookYaw) * BSBodyMath::Follow(Config.LookRate, Dt);
	LookPitch = LookPitch + (PitchTo - LookPitch) * BSBodyMath::Follow(Config.LookRate, Dt);
	if (std::fabs(LookYaw) + std::fabs(LookPitch) > 1e-4)
	{
		const FVector Across = FBSPoseQuat::AroundAxis(Frame.Up, LookYaw).Rotate(Frame.Right);
		for (int32 I = 0; I < LookBones.Num(); ++I)
		{
			const double Part = Config.Look.Share[I];
			Turn(Locals, LookBones[I], FBSPoseQuat::AroundAxis(Across, -LookPitch * Part) * FBSPoseQuat::AroundAxis(Frame.Up, LookYaw * Part));
		}
	}

	// Coup reçu : la colonne part dans le sens du coup, la tête suit avec retard, le bassin recule
	if (In.HitSerial != SeenHit)
	{
		SeenHit = In.HitSerial;
		const FVector Push = In.Flat.Rot.Inverse().Rotate(In.HitPush);
		FVector2D Way(FVector::DotProduct(Push, Frame.Right), FVector::DotProduct(Push, Frame.Forward));
		Way = Way.Size() > 1e-3 ? Way / Way.Size() : FVector2D(0.0, -1.0);
		HitV = HitV + Way * (In.HitPower * Config.HitDeg * BodyRad * Config.HitOmega * 1.7);
	}
	double Left = Dt;
	while (Left > 1e-6)
	{
		const double Slice = FMath::Min(Left, 1.0 / 120.0);
		HitV = HitV + (Hit * (-Config.HitOmega * Config.HitOmega) - HitV * (2.0 * Config.HitDamping * Config.HitOmega)) * Slice;
		Hit = Hit + HitV * Slice;
		HitLag = HitLag + (Hit - HitLag) * BSBodyMath::Follow(16.0, Slice);
		Left -= Slice;
	}
	const double Most = Config.HitDeg * Config.HitHeavy * 1.15 * BodyRad;
	if (Hit.Size() > Most) { Hit = Hit * (Most / Hit.Size()); }
	if (HitBones.Num() > 0 && Hit.Size() + HitLag.Size() > 1e-4)
	{
		const auto Tilt = [this](const FVector2D& By)
		{
			const double Angle = By.Size();
			const FVector Way = Angle > 1e-9 ? (Frame.Right * By.X + Frame.Forward * By.Y) / Angle : Frame.Forward;
			return FBSPoseQuat::AroundAxis(FVector::CrossProduct(Frame.Up, Way), Angle) * FBSPoseQuat::AroundAxis(Frame.Up, By.X * 0.5);
		};
		for (int32 I = 0; I < HitBones.Num(); ++I)
		{
			const bool bHead = I + 1 == HitBones.Num() && I > 0;
			Turn(Locals, HitBones[I], Tilt(bHead ? (HitLag - Hit) * 0.9 : Hit * static_cast<double>(Config.Hit.Share[I])));
		}
		const double Part = Hit.Size() / FMath::Max(Config.HitDeg * BodyRad, 1e-3);
		const FVector2D Way = Hit.Size() > 1e-9 ? Hit / Hit.Size() : FVector2D(0.0, 0.0);
		const double Push = FMath::Min(Part, 2.5) * Config.HitPushM * Frame.UnitsPerM;
		Shift(Locals, Pelvis, (Frame.Right * Way.X + Frame.Forward * Way.Y) * Push - Frame.Up * (Push * 0.6));
	}

	// Souffle et balancement : au repos, plus fort après l'effort, couvert par la course
	const double Still = Alive * (1.0 - LegWeight) * (In.Kind == EBSBodyClip::Loco ? 1.0 : 0.25);
	const double Tired = Effort * Effort;
	BreathPhase = BSBodyMath::Wrap01(BreathPhase + Dt * Config.BreathHz * (1.0 + 1.1 * Tired));
	SwayPhase = BSBodyMath::Wrap01(SwayPhase + Dt * Config.SwayHz);
	if (Still > 0.0)
	{
		// Inspiration plus courte que l'expiration
		const double Air = std::sin(2.0 * BodyPi * BreathPhase + 0.35 * std::sin(2.0 * BodyPi * BreathPhase));
		const double Lift = -Air * Config.BreathDeg * (1.0 + (Config.BreathEffort - 1.0) * Tired) * BodyRad * Still;
		for (int32 I = 0; I < BreathBones.Num(); ++I)
		{
			Turn(Locals, BreathBones[I], FBSPoseQuat::AroundAxis(Frame.Right, Lift * Config.Breath.Share[I]));
		}
		const double Lean = std::sin(2.0 * BodyPi * SwayPhase) * Config.SwayM * Frame.UnitsPerM * Still;
		Shift(Locals, Pelvis, Frame.Right * Lean + Frame.Up * (std::fabs(Lean) * -0.25 + Air * 0.15 * Config.SwayM * Frame.UnitsPerM * Still));
	}
}

// --- Pieds ----------------------------------------------------------------------------------------------------------------

void FBSBodyPose::HoldFeet(const FBSBodyInput& In, double Dt)
{
	const double Yaw = YawOf(In.Flat);
	const double Speed = Vel.Size();
	const double UnitCm = In.Flat.Scale;
	// Corps qui part : chaque pied suit dès qu'il traîne, sinon le bassin plonge vers celui qui attend
	const double Forced = FMath::Lerp(BodyStepForced, BodyStepForcedMoving, BSBodyMath::Smooth01(Speed));
	bool bStepping = false;
	for (const FFoot& Foot : Feet) { bStepping = bStepping || (Foot.Step >= 0.0 && Foot.Step < BodyStepShare); }
	for (int32 I = 0; I < Legs.Num(); ++I)
	{
		FFoot& Foot = Feet[I];
		const double LegCm = Legs[I].Length * UnitCm;
		const FBSBodyGround Ground = In.Ground.IsValidIndex(I) ? In.Ground[I] : FBSBodyGround();
		const double Most = Config.GroundMaxM * 100.0;
		const double Height = In.bGround && Ground.bValid && std::fabs(Ground.HeightCm) <= Most ? Ground.HeightCm : 0.0;
		Foot.Ground = Foot.Ground + (Height - Foot.Ground) * BSBodyMath::Follow(20.0, Dt);
		const FVector Wanted = In.Flat.ToParent(Foot.Want) + FVector(0.0, 0.0, Foot.Ground);
		double Lift = 0.0;
		if (Foot.Step >= 0.0)
		{
			// Le pas se presse si le corps s'en va
			Foot.Step += Dt / FMath::Max(Config.StepS / (1.0 + 0.25 * Speed), 0.05);
			const double T = BSBodyMath::Smooth01((Foot.Step - BodyStepUp) / (BodyStepDown - BodyStepUp));
			// Du point d'appui quitté vers la place voulue : le clip peut sauter sous lui, le pied ne saute pas
			if (T >= 1.0 && Foot.bLocked && In.Kind == EBSBodyClip::Loco)
			{
				// Arrivé : il descend sur place, même si le clip se fond encore dessous. Sous un coup, il suit le geste jusqu'à la pose
				Foot.bLocked = false;
				Foot.Lock = Wanted;
				Foot.LockYaw = Yaw;
			}
			const double Left = Foot.bLocked ? 1.0 - T : 1.0;
			Foot.Err = (Foot.Lock - Wanted) * Left;
			Foot.Err.Z = 0.0;
			Foot.YawErr = BSBodyMath::WrapPi(Foot.LockYaw - Yaw) * Left;
			const double High = FMath::Clamp(Foot.StepCm * BodyStepRise, Config.StepLiftLegs * LegCm, Config.StepLiftLegs * LegCm * 2.0);
			Lift = std::sqrt(std::sin(BodyPi * FMath::Clamp(Foot.Step, 0.0, 1.0))) * High; // franc au lever comme à la pose
			if (Foot.Step >= 1.0 || !Foot.bContact)
			{
				Foot.Step = -1.0;
				Foot.bLocked = false;
			}
		}
		else if (Foot.bContact)
		{
			if (!Foot.bLocked)
			{
				Foot.bLocked = true;
				Foot.Lock = Wanted + Foot.Err;
				Foot.LockYaw = Yaw + Foot.YawErr;
				// Le corps pivote à l'image même où le pied touche : il se pose là où il était, sans être emporté par la rotation
				if (Foot.bSeen && FeetWorld[I].Z - Wanted.Z < BodyAirClear * LegCm)
				{
					Foot.Lock = Foot.Lock + FVector(FeetWorld[I].X - Foot.Lock.X, FeetWorld[I].Y - Foot.Lock.Y, 0.0) * Swerve;
				}
			}
			Foot.Err = Foot.Lock - Wanted;
			Foot.Err.Z = 0.0;
			Foot.YawErr = BSBodyMath::WrapPi(Foot.LockYaw - Yaw);
			const double Drift = Foot.Err.Size();
			const double Limit = Config.StepLegs * LegCm;
			const double Twist = std::fabs(Foot.YawErr) / (Config.StepYawDeg * BodyRad);
			if (LegWeight > 0.5)
			{
				// En course, un pied posé tient jusqu'à la fin de l'appui ; il ne cède qu'à un écart impossible
				// Sous un coup ou pendant le fondu, un pied laissé plus loin ferait plonger le bassin : il est tiré, comme avant
				const bool bFree = In.Kind == EBSBodyClip::Loco;
				const double Drag = LegCm * (bFree ? BodyRunDrag : BodyRunHold);
				if (Drift > Drag)
				{
					Foot.Err = Foot.Err * (Drag / Drift);
					Foot.Lock = Wanted + Foot.Err;
				}
				// Demi-tour, virage serré : il se relève et refait son appui au lieu de se laisser traîner
				if (bFree && Drift > LegCm * BodyRunStep)
				{
					Foot.Step = 0.0;
					Foot.StepCm = Drift;
				}
			}
			else if ((Drift > Limit || Twist > 1.0) && (!bStepping || Drift > Limit * Forced || Twist > Forced))
			{
				bStepping = true;
				Foot.Step = 0.0;
				Foot.StepCm = Drift;
			}
		}
		else
		{
			Foot.bLocked = false;
			// Au ras du sol, l'écart attend que le pied soit levé pour se combler
			const double Clear = BSBodyMath::Smooth01((FVector::DotProduct(Foot.Want, Frame.Up) * UnitCm + Foot.Lift) / (BodyAirClear * LegCm));
			const double Gone = 1.0 - BSBodyMath::Follow(13.0 * Clear, Dt);
			Foot.Err = Foot.Err * Gone;
			Foot.YawErr *= Gone;
			// Foulée qui se retourne au ras du sol : il se lève au lieu de raser la dalle
			const FVector Moved = Wanted + Foot.Err - FeetWorld[I];
			const double Rush = Foot.bSeen && Dt > 1e-4 ? FVector2D(Moved.X, Moved.Y).Size() / (Dt * LegCm) : 0.0;
			Lift = BSBodyMath::Smooth01((Rush - BodySkimFrom) / BodySkimSpan) * Swerve * BodySkimLift * Config.StepLiftLegs * LegCm - FMath::Max(FVector::DotProduct(Foot.Want, Frame.Up) * UnitCm, 0.0);
			Lift = FMath::Max(Lift, 0.0);
			Lift = FMath::Min(Lift, Foot.Lift + BodyLiftRise * LegCm * Dt);
		}
		// Jamais coupée net : un pas interrompu redescend à la vitesse d'un pied qui se pose
		Foot.Lift = FMath::Max(Lift, Foot.Lift - BodyLiftFall * LegCm * Dt);
		FeetWorld[I] = Wanted + Foot.Err + FVector(0.0, 0.0, Foot.Lift);
		Foot.bSeen = true;
	}
}

void FBSBodyPose::Solve(const FBSBodyInput& In, double Dt, TArray<FBSPoseBone>& Locals)
{
	const double WantFeet = Config.bFeet && In.bGround && In.Kind != EBSBodyClip::Full ? In.Weight : 0.0;
	FeetWeight = FeetWeight + FMath::Clamp(WantFeet - FeetWeight, -Dt / 0.12, Dt / 0.12);
	if (Dip > 1e-3) { Shift(Locals, Pelvis, Frame.Up * -Dip); }
	if (FeetWeight <= 0.0 || Legs.Num() == 0)
	{
		return;
	}
	struct FGoal
	{
		FVector Tip, Ankle, Knee;
		FBSPoseQuat Rot;
	};
	const FBSPoseQuat ToMesh = (In.Mesh.Rot.Inverse() * In.Flat.Rot).Normalized();
	TArray<FGoal> Goals;
	double Need = 0.0;
	for (int32 I = 0; I < Legs.Num(); ++I)
	{
		const FBSBodyLeg& Leg = Legs[I];
		const FFoot& Foot = Feet[I];
		FGoal& Goal = Goals.AddDefaulted_GetRef();
		const FVector Free = Skeleton.Global(Locals, Leg.ContactBone()).ToParent(Leg.Tip);
		const double Part = FeetWeight * Foot.Held;
		Goal.Tip = Free + (In.Mesh.ToLocal(FeetWorld[I]) - Free) * Part;
		const FBSPoseQuat Twist = ToMesh * FBSPoseQuat::AroundAxis(Frame.Up, Foot.YawErr);
		const FBSPoseBone Now = Skeleton.Global(Locals, Leg.Foot >= 0 ? Leg.Foot : Leg.Shin);
		Goal.Knee = ToMesh.Rotate(FBSPoseQuat::AroundAxis(Frame.Up, Foot.YawErr * 0.7).Rotate(Foot.Knee + Frame.Forward * (Leg.Length * 0.12)));
		Goal.Ankle = Goal.Tip;
		if (Leg.Foot >= 0)
		{
			Goal.Rot = FBSPoseQuat::Slerp(Now.Rot, Twist * Foot.Rot, Part);
			if (Foot.bContact && In.Ground.IsValidIndex(I) && In.Ground[I].bValid)
			{
				// Semelle à plat sur la pente
				FBSPoseQuat Slope = FBSPoseQuat::Arc(FVector(0.0, 0.0, 1.0), In.Ground[I].Normal.GetSafeNormal());
				const double Angle = FBSPoseQuat::Angle(FBSPoseQuat(), Slope);
				const double Flat = Part * (Angle > Config.SlopeDeg * BodyRad ? Config.SlopeDeg * BodyRad / Angle : 1.0);
				Slope = FBSPoseQuat::Slerp(FBSPoseQuat(), Slope, Flat);
				Goal.Rot = (In.Mesh.Rot.Inverse() * Slope * In.Mesh.Rot * Goal.Rot).Normalized();
			}
			Goal.Ankle = Goal.Tip + Goal.Rot.Rotate(Now.Rot.Inverse().Rotate(Now.Pos - Free));
		}
		if (Part > 0.5 && (Foot.bContact || LegWeight < 0.5))
		{
			// De combien le bassin doit descendre pour que la jambe atteigne ce pied
			const FVector Hip = Skeleton.Global(Locals, Leg.Thigh).Pos;
			const FVector To = Goal.Ankle - Hip;
			const double Down = -FVector::DotProduct(To, Frame.Up);
			const double Flat = (To + Frame.Up * Down).Size();
			const double Long = Leg.Length * 0.985;
			const double Room = Flat < Long ? std::sqrt(Long * Long - Flat * Flat) : 0.0;
			Need = FMath::Max(Need, FMath::Min(Down - Room, static_cast<double>(Config.DropLegs) * Leg.Length));
		}
	}
	// En course, le bassin s'assoit une fois pour toutes au lieu de plonger à chaque pas
	Drop = Drop + (Need - Drop) * BSBodyMath::Follow(Need > Drop ? 24.0 - 15.0 * LegWeight : 9.0 - 6.5 * LegWeight, Dt);
	if (Drop > 1e-3) { Shift(Locals, Pelvis, Frame.Up * (-Drop * FeetWeight)); }

	for (int32 I = 0; I < Legs.Num(); ++I)
	{
		const FBSBodyLeg& Leg = Legs[I];
		FGoal& Goal = Goals[I];
		if (Feet[I].Held <= 0.0) { continue; }
		if (Leg.Foot < 0)
		{
			// Sans os de pied, le bout du tibia fait le contact
			BodyReach(Skeleton, Locals, Leg.Thigh, Leg.Shin, Leg.Tip, Goal.Tip, Goal.Knee);
			continue;
		}
		const FVector Hip = Skeleton.Global(Locals, Leg.Thigh).Pos;
		const double Long = Leg.Length * 0.99;
		if ((Goal.Ankle - Hip).Size() > Long)
		{
			// Encore trop loin : le talon se lève autour de la pointe, comme à la poussée
			const FVector From = Goal.Ankle - Goal.Tip;
			const FBSPoseQuat Raise = FBSPoseQuat::Arc(From.GetSafeNormal(), (Hip - Goal.Tip).GetSafeNormal());
			double Low = 0.0;
			double High = FMath::Min(1.0, 65.0 * BodyRad / FMath::Max(FBSPoseQuat::Angle(FBSPoseQuat(), Raise), 1e-3));
			for (int32 K = 0; K < 8; ++K)
			{
				const double Half = (Low + High) * 0.5;
				const bool bShort = (Goal.Tip + FBSPoseQuat::Slerp(FBSPoseQuat(), Raise, Half).Rotate(From) - Hip).Size() <= Long;
				(bShort ? High : Low) = Half;
			}
			const FBSPoseQuat Heel = FBSPoseQuat::Slerp(FBSPoseQuat(), Raise, High);
			Goal.Ankle = Goal.Tip + Heel.Rotate(From);
			Goal.Rot = (Heel * Goal.Rot).Normalized();
		}
		BodyReach(Skeleton, Locals, Leg.Thigh, Leg.Shin, Locals[Leg.Foot].Pos, Goal.Ankle, Goal.Knee);
		Locals[Leg.Foot].Rot = (Skeleton.Global(Locals, Leg.Shin).Rot.Inverse() * Goal.Rot).Normalized();
	}
}
