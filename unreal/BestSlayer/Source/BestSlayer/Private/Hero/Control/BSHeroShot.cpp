#include "Hero/Control/BSHeroShot.h"

namespace
{
	/** « Jamais » pour une échéance : bien au-delà de toute tenue. */
	constexpr float ShotForeverS = 1.0e9f;

	void ShotReadPlan(const FBSFlatJson& Json, const FString& Prefix, FBSHeroShotPlan& Out)
	{
		const auto At = [&Prefix](const TCHAR* Field) { return FBSFlatJson::Key(Prefix, FString(Field)); };
		const TArray<FBSHeroTrackKey> Keys = FBSHeroEntranceRules::ReadTrack(Json, At(TEXT("keys")));
		if (Keys.Num() > 0)
		{
			Out.Keys = Keys;
		}
		FString Frame;
		if (Json.Text(At(TEXT("frame")), Frame))
		{
			Out.bCameraFrame = Frame == TEXT("camera");
		}
		Out.BlendInS = Json.NumberOr(At(TEXT("blend_in_s")), Out.BlendInS);
		Out.DriftDegS = Json.NumberOr(At(TEXT("drift_deg_s")), Out.DriftDegS);
		Out.ReturnAtS = Json.NumberOr(At(TEXT("return_at")), Out.ReturnAtS);
		Out.ReturnS = Json.NumberOr(At(TEXT("return_s")), Out.ReturnS);
		const FString Shake = At(TEXT("shake"));
		const int32 Count = Json.ArrayNum(Shake);
		if (Count > 0)
		{
			Out.Shake.Reset();
		}
		for (int32 I = 0; I < Count; ++I)
		{
			const FString Key = FBSFlatJson::Key(Shake, I);
			FBSHeroShotShake& Event = Out.Shake.AddDefaulted_GetRef();
			Event.T = Json.NumberOr(FBSFlatJson::Key(Key, FString(TEXT("t"))), 0.f);
			Event.Amount = Json.NumberOr(FBSFlatJson::Key(Key, FString(TEXT("amount"))), 0.f);
			Event.DecayS = Json.NumberOr(FBSFlatJson::Key(Key, FString(TEXT("decay_s"))), 0.3f);
		}
	}

	float ShotApproach(float K, float Dt)
	{
		return 1.f - FMath::Exp(-K * Dt);
	}
}

float FBSHeroShotPlan::LastKeyS() const
{
	float Last = 0.f;
	for (const FBSHeroTrackKey& K : Keys)
	{
		Last = FMath::Max(Last, K.T);
	}
	return Last;
}

void FBSHeroShotConfig::Load(const FBSFlatJson& Hero, const FBSFlatJson& Feedback)
{
	*this = FBSHeroShotConfig();
	const FBSFlatJson Common = FBSHeroEntranceRules::Sub(Feedback, TEXT("sequence_camera"));
	const FBSFlatJson Own = FBSHeroEntranceRules::Sub(Hero, TEXT("entrance.camera"));
	WallMarginM = Common.NumberOr(TEXT("wall_margin"), WallMarginM);
	WallOutK = Common.NumberOr(TEXT("wall_out_k"), WallOutK);
	MinHeightM = Common.NumberOr(TEXT("min_height"), MinHeightM);
	FollowK = Common.NumberOr(TEXT("follow_k"), FollowK);
	CutDistM = Common.NumberOr(TEXT("cut_dist"), CutDistM);
	InputReturnS = Common.NumberOr(TEXT("input_return_s"), InputReturnS);
	ReducedAmount = Common.NumberOr(TEXT("reduced.amount"), ReducedAmount);
	ReducedMaxBlendInS = Common.NumberOr(TEXT("reduced.max_blend_in_s"), ReducedMaxBlendInS);
	AllyMaxDistM = Common.NumberOr(TEXT("coop.ally_max_dist"), AllyMaxDistM);
	AllyWeight = Common.NumberOr(TEXT("coop.ally_weight"), AllyWeight);
	AllyFit = Common.NumberOr(TEXT("coop.fit"), AllyFit);
	AllyClearDeg = Common.NumberOr(TEXT("coop.ally_clear_deg"), AllyClearDeg);
	AllyYawK = Common.NumberOr(TEXT("coop.ally_yaw_k"), AllyYawK);
	Grade.bValid = Common.HasObject(TEXT("death_grade"));
	Grade.Saturation = Common.NumberOr(TEXT("death_grade.saturation"), Grade.Saturation);
	Grade.Vignette = Common.NumberOr(TEXT("death_grade.vignette"), Grade.Vignette);
	Grade.Tint = Common.TextOr(TEXT("death_grade.tint"), Grade.Tint);
	Grade.TintMix = Common.NumberOr(TEXT("death_grade.tint_mix"), Grade.TintMix);
	Grade.FadeInS = Common.NumberOr(TEXT("death_grade.fade_in_s"), Grade.FadeInS);
	Grade.FadeOutS = Common.NumberOr(TEXT("death_grade.fade_out_s"), Grade.FadeOutS);
	if (!Hero.HasObject(TEXT("entrance")))
	{
		return;
	}
	for (int32 I = 0; I < 4; ++I)
	{
		const FString Name(FBSHeroEntranceRules::PhaseName(static_cast<EBSHeroPhase>(I)));
		const bool bOwn = Own.HasObject(Name);
		const FBSFlatJson& Json = bOwn ? Own : Common;
		const FString Prefix = bOwn ? Name : FString(TEXT("defaults.")) + Name;
		ShotReadPlan(Json, Prefix, Solo[I]);
		Coop[I] = Solo[I];
		ShotReadPlan(Json, Prefix + TEXT(".coop"), Coop[I]);
	}
}

bool FBSHeroShotConfig::Resolve(EBSHeroPhase Phase, EBSHeroShotMode Mode, bool bCoop, FBSHeroShotPlan& Out) const
{
	if (Mode == EBSHeroShotMode::Off || Phase == EBSHeroPhase::None)
	{
		return false;
	}
	Out = bCoop ? Coop[static_cast<int32>(Phase)] : Solo[static_cast<int32>(Phase)];
	if (Mode == EBSHeroShotMode::Reduced)
	{
		Out.Shake.Reset();
		Out.DriftDegS = 0.f;
		Out.bCameraFrame = true;
		Out.BlendInS = FMath::Min(Out.BlendInS, ReducedMaxBlendInS);
	}
	return Out.IsValid();
}

FBSHeroShotValues FBSHeroShotRules::Sample(const FBSHeroShotPlan& Plan, float T, const FBSHeroShotValues& Game)
{
	const auto Track = [&Plan, T](EBSHeroTrack Field, float Default) { return FBSHeroEntranceRules::Track(Plan.Keys, T, Field, Default); };
	FBSHeroShotValues Out;
	Out.Yaw = Track(EBSHeroTrack::Yaw, Game.Yaw) + Plan.DriftDegS * FMath::Max(T - Plan.LastKeyS(), 0.f);
	Out.Elev = FMath::Clamp(Track(EBSHeroTrack::Elev, Game.Elev), -ElevMaxDeg, ElevMaxDeg);
	Out.Dist = Track(EBSHeroTrack::Dist, Game.Dist);
	Out.AimUp = Track(EBSHeroTrack::AimUp, Game.AimUp);
	Out.AimFwd = Track(EBSHeroTrack::AimFwd, Game.AimFwd);
	Out.AimSide = Track(EBSHeroTrack::AimSide, Game.AimSide);
	Out.Follow = Track(EBSHeroTrack::Follow, Game.Follow);
	Out.Roll = Track(EBSHeroTrack::Roll, Game.Roll);
	Out.Fov = Track(EBSHeroTrack::Fov, Game.Fov);
	return Out;
}

FBSHeroShotValues FBSHeroShotRules::Reduce(const FBSHeroShotValues& Values, const FBSHeroShotValues& Game, float Amount)
{
	const float K = FMath::Clamp(Amount, 0.f, 1.f);
	FBSHeroShotValues Out = Values;
	Out.Yaw = 0.f;
	Out.Roll = 0.f;
	Out.Elev = FMath::Lerp(Game.Elev, Values.Elev, K);
	Out.Dist = FMath::Lerp(Game.Dist, Values.Dist, K);
	Out.AimUp = FMath::Lerp(Game.AimUp, Values.AimUp, K);
	Out.AimFwd = FMath::Lerp(Game.AimFwd, Values.AimFwd, K);
	Out.AimSide = FMath::Lerp(Game.AimSide, Values.AimSide, K);
	Out.Fov = FMath::Lerp(Game.Fov, Values.Fov, K);
	return Out;
}

FVector FBSHeroShotRules::Forward(float YawDeg)
{
	const float A = FMath::DegreesToRadians(YawDeg);
	return FVector(FMath::Cos(A), FMath::Sin(A), 0.0);
}

FVector FBSHeroShotRules::Right(float YawDeg)
{
	const float A = FMath::DegreesToRadians(YawDeg);
	return FVector(-FMath::Sin(A), FMath::Cos(A), 0.0);
}

FVector FBSHeroShotRules::AimPoint(const FVector& Anchor, float RefYawDeg, const FBSHeroShotValues& Values, const FVector& Follow)
{
	return Anchor + FVector(0.0, 0.0, Values.AimUp) + Forward(RefYawDeg) * Values.AimFwd + Right(RefYawDeg) * Values.AimSide + Follow;
}

FVector FBSHeroShotRules::Orbit(const FVector& Aim, float RefYawDeg, float YawDeg, float ElevDeg, float Dist)
{
	const FVector H = Forward(RefYawDeg - YawDeg) * -1.0;
	const float E = FMath::DegreesToRadians(FMath::Clamp(ElevDeg, -ElevMaxDeg, ElevMaxDeg));
	return Aim + (H * FMath::Cos(E) + FVector(0.0, 0.0, FMath::Sin(E))) * FMath::Max(Dist, 0.05f);
}

FBSPoseQuat FBSHeroShotRules::Look(const FVector& From, const FVector& To, float RollDeg)
{
	const FVector Dir = (To - From).Size() < 0.001 ? FVector(1.0, 0.0, 0.0) : (To - From).GetSafeNormal();
	return (FBSPoseQuat::LookAlong(Dir, FVector(0.0, 0.0, 1.0))
		* FBSPoseQuat::AroundAxis(FVector(1.0, 0.0, 0.0), static_cast<double>(FMath::DegreesToRadians(RollDeg)))).Normalized();
}

FBSHeroShotView FBSHeroShotRules::Blend(const FBSHeroShotView& A, const FBSHeroShotView& B, float W)
{
	if (W <= 0.f || W >= 1.f)
	{
		return W <= 0.f ? A : B;
	}
	FBSHeroShotView Out;
	Out.PosM = A.PosM + (B.PosM - A.PosM) * W;
	Out.Rot = FBSPoseQuat::Slerp(A.Rot, B.Rot, static_cast<double>(W));
	Out.FovDeg = FMath::Lerp(A.FovDeg, B.FovDeg, W);
	return Out;
}

bool FBSHeroShotRules::IsCut(const FBSHeroShotView& Before, const FBSHeroShotView& Now, float Dt)
{
	// Le recul d'ultime de Sévère, mouvement le plus vif du jeu, fait environ 85 m/s
	const double JumpM = static_cast<double>(FMath::Max(2.f, 110.f * Dt));
	return (Now.PosM - Before.PosM).SizeSquared() > JumpM * JumpM;
}

float FBSHeroShotRules::AllyClearYaw(const FVector& CamDir, const FVector& AllyDir, float ClearDeg, float Prefer)
{
	const FVector Cam(CamDir.X, CamDir.Y, 0.0);
	const FVector Ally(AllyDir.X, AllyDir.Y, 0.0);
	if (Ally.Size() < 0.01 || Cam.Size() < 0.0001)
	{
		return 0.f;
	}
	// Lacet des plans : vers la droite du héros, donc à rebours de l'angle X → Y du monde
	const float CamAngle = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Cam.Y), static_cast<float>(Cam.X)));
	const float AllyAngle = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Ally.Y), static_cast<float>(Ally.X)));
	const float Diff = FMath::UnwindDegrees(AllyAngle - CamAngle);
	const float Clear = FMath::Clamp(ClearDeg, 0.f, 180.f);
	if (FMath::Abs(Diff) >= Clear)
	{
		return 0.f;
	}
	float Side = FMath::Sign(Diff);
	if (FMath::Abs(Diff) < 5.f && Prefer != 0.f)
	{
		Side = FMath::Sign(Prefer);
	}
	else if (Side == 0.f)
	{
		Side = 1.f;
	}
	return Side * Clear - Diff;
}

float FBSHeroShotRules::AdvanceBlend(float S, float Dt, float Remaining, float ReturnS)
{
	if (Remaining <= 0.f)
	{
		return 1.f;
	}
	if (Remaining > ReturnS || Dt <= 0.f)
	{
		return S;
	}
	return FMath::Clamp(S + (1.f - S) * FMath::Min(Dt / Remaining, 1.f), 0.f, 1.f);
}

FVector2D FBSHeroShotRules::ShakeOffset(const TArray<FBSHeroShotShake>& Events, float T, float Scale)
{
	float X = 0.f;
	float Y = 0.f;
	for (const FBSHeroShotShake& E : Events)
	{
		const float Dt = T - E.T;
		const float Decay = FMath::Max(E.DecayS, 0.02f);
		if (Dt < 0.f || Dt > Decay * 4.f || Scale <= 0.f)
		{
			continue;
		}
		const float A = E.Amount * FMath::Exp(-Dt / Decay) * Scale;
		X += (FMath::Sin(Dt * 71.f) * 0.6f + FMath::Sin(Dt * 43.f) * 0.4f) * A;
		Y += (FMath::Sin(Dt * 59.f + 1.3f) * 0.7f + FMath::Sin(Dt * 37.f) * 0.3f) * A;
	}
	return FVector2D(X, Y);
}

int32 FBSHeroSequenceCamera::Load(const FBSFlatJson& Hero, const FBSFlatJson& Feedback)
{
	Config.Load(Hero, Feedback);
	int32 Ready = 0;
	for (const FBSHeroShotPlan& One : Config.Solo) { Ready += One.IsValid() ? 1 : 0; }
	return Ready;
}

bool FBSHeroSequenceCamera::Begin(EBSHeroPhase InPhase, EBSHeroShotMode Mode, bool bCoop, const FBSHeroShotInput& In, FBSHeroShotTrace Trace)
{
	HoldGrade(InPhase == EBSHeroPhase::Death);
	FBSHeroShotPlan Next;
	if (!Config.Resolve(InPhase, Mode, bCoop, Next))
	{
		ReturnIn(Config.InputReturnS);
		return false;
	}
	const bool bWasActive = IsActive();
	From = bWasActive ? View : In.GameView;
	Plan = Next;
	if (bWasActive && (StartAnchor - In.HeroPosM).Size() > Config.CutDistM)
	{
		// Réapparition loin du corps : coupe franche, même cadrage au nouvel endroit
		Plan.BlendInS = 0.f;
	}
	StartAnchor = In.HeroPosM;
	Phase = InPhase;
	bReduced = Mode == EBSHeroShotMode::Reduced;
	T = 0.f;
	Since = 0.f;
	S = 0.f;
	DeadlineS = -1.f;
	WallDistM = -1.f;
	AllyYawDeg = 0.f;
	RefYawDeg = Plan.bCameraFrame ? In.CameraYawDeg : In.HeroYawDeg;
	Update(0.f, In, Trace);
	return IsActive();
}

void FBSHeroSequenceCamera::ReturnIn(float Seconds)
{
	if (IsActive())
	{
		const float End = T + FMath::Max(Seconds, 0.01f);
		DeadlineS = DeadlineS < 0.f ? End : FMath::Min(DeadlineS, End);
	}
}

void FBSHeroSequenceCamera::OnRespawned()
{
	HoldGrade(false);
	if (Phase == EBSHeroPhase::Death)
	{
		ReturnIn(Config.InputReturnS * 2.f);
	}
}

float FBSHeroSequenceCamera::Remaining(const FBSHeroShotInput& In) const
{
	if (Phase == EBSHeroPhase::Arrival)
	{
		return In.LockS;
	}
	float End = DeadlineS < 0.f ? ShotForeverS : DeadlineS;
	if (Phase != EBSHeroPhase::Death)
	{
		End = FMath::Min(End, (Plan.ReturnAtS >= 0.f ? Plan.ReturnAtS : Plan.LastKeyS()) + Plan.ReturnS);
	}
	return End - T;
}

bool FBSHeroSequenceCamera::Tick(float Dt, const FBSHeroShotInput& In, FBSHeroShotTrace Trace)
{
	const bool bUp = GradeTarget > Grade;
	const float Step = Dt / FMath::Max(bUp ? Config.Grade.FadeInS : Config.Grade.FadeOutS, 0.01f);
	Grade = bUp ? FMath::Min(Grade + Step, GradeTarget) : FMath::Max(Grade - Step, GradeTarget);
	if (IsActive())
	{
		Update(Dt, In, Trace);
	}
	return IsActive();
}

void FBSHeroSequenceCamera::Update(float Dt, const FBSHeroShotInput& In, FBSHeroShotTrace Trace)
{
	T = In.SequenceTimeS >= 0.f ? In.SequenceTimeS : T + Dt;
	Since += Dt;
	const bool bBackUp = Phase == EBSHeroPhase::Respawn || Phase == EBSHeroPhase::Revive;
	if (bBackUp && DeadlineS < 0.f && In.bActing)
	{
		ReturnIn(Config.InputReturnS);
	}
	S = FBSHeroShotRules::AdvanceBlend(S, Dt, Remaining(In), Plan.ReturnS);
	if (Phase == EBSHeroPhase::Arrival && In.LockS > 0.f)
	{
		S = FMath::Min(S, FBSHeroShotRules::HoldBeforeLock);
	}
	FBSHeroShotView Shot = ShotView(Dt, In, Trace);
	if (Since < Plan.BlendInS)
	{
		Shot = FBSHeroShotRules::Blend(From, Shot, FBSHeroEntranceRules::Curve(EBSHeroEase::InOut, Since / Plan.BlendInS));
	}
	View = FBSHeroShotRules::Blend(Shot, In.GameView, GetHandoff());
	if (S >= 1.f)
	{
		View = In.GameView;
		Phase = EBSHeroPhase::None;
	}
}

FBSHeroShotView FBSHeroSequenceCamera::ShotView(float Dt, const FBSHeroShotInput& In, FBSHeroShotTrace Trace)
{
	FBSHeroShotValues V = FBSHeroShotRules::Sample(Plan, T, In.GameValues);
	if (bReduced)
	{
		V = FBSHeroShotRules::Reduce(V, In.GameValues, Config.ReducedAmount);
	}
	FVector Want = In.BodyOffsetM * V.Follow;
	if (Phase == EBSHeroPhase::Death && In.bHasPelvis)
	{
		// aim_fwd suppose une chute en avant ; le bassin dit où le corps est vraiment tombé
		Want = FVector(In.PelvisOffsetM.X, In.PelvisOffsetM.Y, Want.Z);
		V.AimFwd = 0.f;
	}
	Follow = Dt <= 0.f ? Want : Follow + (Want - Follow) * ShotApproach(Config.FollowK, Dt);
	const FVector Anchor = In.HeroPosM;
	const double AllyDist = (In.AllyPosM - Anchor).Size();
	const bool bAlly = Phase == EBSHeroPhase::Death && In.bHasAlly && AllyDist < Config.AllyMaxDistM;
	float Ref = RefYawDeg;
	if (Phase == EBSHeroPhase::Death)
	{
		// Jamais l'allié entre l'objectif et le corps : le repère du plan tourne pour le laisser sur le côté
		const FVector CamDir = FBSHeroShotRules::Forward(Ref - V.Yaw) * -1.0;
		const float Turn = bAlly ? FBSHeroShotRules::AllyClearYaw(CamDir, In.AllyPosM - Anchor, Config.AllyClearDeg, AllyYawDeg) : 0.f;
		AllyYawDeg = Dt <= 0.f ? Turn : FMath::Lerp(AllyYawDeg, Turn, ShotApproach(Config.AllyYawK, Dt));
		Ref -= AllyYawDeg;
	}
	FVector Aim = FBSHeroShotRules::AimPoint(Anchor, Ref, V, Follow);
	float Dist = V.Dist;
	if (bAlly)
	{
		// Corps et allié dans le cadre : le joueur voit qu'on peut venir le relever
		const FVector Mid = (Anchor + In.AllyPosM) * 0.5;
		Aim = Aim + (FVector(Mid.X, Mid.Y, Aim.Z) - Aim) * Config.AllyWeight;
		Dist = FMath::Max(Dist, static_cast<float>(AllyDist) * Config.AllyFit);
	}
	FBSHeroShotView Out;
	Out.PosM = AvoidWalls(Aim, FBSHeroShotRules::Orbit(Aim, Ref, V.Yaw, V.Elev, Dist), Anchor, Dt, Trace);
	Out.Rot = FBSHeroShotRules::Look(Out.PosM, Aim, V.Roll);
	Out.FovDeg = V.Fov;
	const FVector2D Shake = FBSHeroShotRules::ShakeOffset(Plan.Shake, T, In.ShakeScale);
	if (!(Shake.X == 0.0 && Shake.Y == 0.0))
	{
		const double Deg = 3.14159265358979 / 180.0;
		Out.Rot = (Out.Rot * FBSPoseQuat::AroundAxis(FVector(0.0, 0.0, -1.0), Shake.X * Deg)
			* FBSPoseQuat::AroundAxis(FVector(0.0, -1.0, 0.0), Shake.Y * Deg)).Normalized();
	}
	return Out;
}

FVector FBSHeroSequenceCamera::AvoidWalls(const FVector& Aim, const FVector& Pos, const FVector& Anchor, float Dt, FBSHeroShotTrace Trace)
{
	const float Full = static_cast<float>((Pos - Aim).Size());
	const FVector Dir = (Pos - Aim).GetSafeNormal();
	const float Hit = Trace(Aim, Pos + Dir * Config.WallMarginM);
	const float Allowed = Hit < 0.f ? Full : FMath::Min(Full, FMath::Max(Hit - Config.WallMarginM, 0.3f));
	// Rentre tout de suite, ressort doucement : pas de pompage
	WallDistM = WallDistM < 0.f || Allowed < WallDistM || Dt <= 0.f ? Allowed : FMath::Lerp(WallDistM, Allowed, ShotApproach(Config.WallOutK, Dt));
	FVector Out = Aim + Dir * FMath::Min(Full, WallDistM);
	Out.Z = FMath::Max(static_cast<float>(Out.Z), static_cast<float>(Anchor.Z) + Config.MinHeightM);
	return Out;
}
