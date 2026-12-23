#include "Hero/Control/BSHeroCameraRules.h"

void FBSHeroCameraConfig::Load(const FBSFlatJson& Controller, const FBSFlatJson& Feedback, TArray<FString>& OutErrors)
{
	const FBSFlatReader R(Controller, TEXT("hero_controller.json"), OutErrors);
	DistanceM = R.Num(TEXT("camera.distance"));
	PivotHeightM = R.Num(TEXT("camera.pivot_height"));
	PitchDeg = R.Num(TEXT("camera.pitch_deg"));
	ShoulderOffsetM = R.Num(TEXT("camera.shoulder_offset"));
	ShoulderMarginM = R.Num(TEXT("camera.shoulder_wall_margin"));
	ShoulderK = R.Num(TEXT("camera.shoulder_k"));
	ProbeRadiusM = R.Num(TEXT("camera.probe_radius"));

	const FString Root = Feedback.HasObject(TEXT("hero_readability.camera_crowd")) ? TEXT("hero_readability") : TEXT("");
	const FString Crowd = FBSFlatJson::Key(Root, FString(TEXT("camera_crowd")));
	bCrowd = Feedback.HasObject(Crowd) && Feedback.BoolOr(FBSFlatJson::Key(Root, FString(TEXT("enabled"))), true);
	if (!bCrowd)
	{
		return;
	}
	const FBSFlatReader F(Feedback, TEXT("feedback.json"), OutErrors);
	auto Num = [&F, &Crowd](const TCHAR* Field) { return F.Num(FBSFlatJson::Key(Crowd, FString(Field))); };
	CrowdRadiusM = Num(TEXT("radius"));
	CrowdStart = Num(TEXT("start"));
	CrowdFull = Num(TEXT("full"));
	CrowdExtraDistanceM = Num(TEXT("extra_distance"));
	CrowdExtraPitchDeg = Num(TEXT("extra_pitch_deg"));
	CrowdShoulderCenter = Num(TEXT("shoulder_center"));
	CrowdRiseK = Num(TEXT("rise_k"));
	CrowdFallK = Num(TEXT("fall_k"));
	CrowdHoldS = Num(TEXT("hold_s"));
	RescanMoveM = Feedback.NumberOr(FBSFlatJson::Key(Root, FString(TEXT("rescan_move_m"))), 0.f);
}

float FBSHeroCameraRules::ShoulderTarget(float Offset, float Part, float Free, float Margin)
{
	const float Want = Offset * FMath::Clamp(Part, 0.f, 1.f);
	return Want <= 0.f ? 0.f : FMath::Clamp(FMath::Min(Want, Free - Margin), 0.f, Want);
}

float FBSHeroCameraRules::ShoulderStep(float Current, float Target, float K, float Dt)
{
	return Target < Current ? Target : FMath::Lerp(Current, Target, 1.f - FMath::Exp(-K * Dt));
}

float FBSHeroCameraRules::CrowdWeight(const FVector& Hero, const TArray<FVector>& Enemies, float Radius, float Start, float Full)
{
	if (Radius <= 0.f || Full <= Start)
	{
		return 0.f;
	}
	float Score = 0.f;
	for (const FVector& P : Enemies)
	{
		const float Dist = static_cast<float>(FVector(P.X - Hero.X, P.Y - Hero.Y, 0.0).Size());
		Score += FMath::Max(1.f - Dist / Radius, 0.f);
	}
	return FMath::Clamp((Score - Start) / (Full - Start), 0.f, 1.f);
}

float FBSHeroCameraRules::Smooth(float Current, float Target, float RiseK, float FallK, float Dt)
{
	return FMath::Lerp(Current, Target, 1.f - FMath::Exp(-(Target > Current ? RiseK : FallK) * Dt));
}

bool FBSHeroCameraRules::NeedsScan(int32 Frame, int32 Every, const FVector& LastPos, const FVector& Pos, float MoveDist)
{
	return Every <= 1 || Frame % Every == 0
		|| (MoveDist > 0.f && (Pos - LastPos).SizeSquared() > static_cast<double>(MoveDist) * static_cast<double>(MoveDist));
}

float FBSHeroCameraRules::PitchAssist(float UserPitchDeg, float AddDeg, float MinDeg, float MaxDeg)
{
	return FMath::Clamp(UserPitchDeg + AddDeg, MinDeg, MaxDeg) - UserPitchDeg;
}

float FBSHeroCameraRules::UserPitch(float ViewPitchDeg, float AddedDeg, float MinDeg, float MaxDeg)
{
	return FMath::Clamp(ViewPitchDeg - AddedDeg, MinDeg, MaxDeg);
}

float FBSHeroCameraRules::TakeShare(float& Remaining, float K, float Dt)
{
	const float Share = FMath::Abs(Remaining) < 0.01f ? Remaining : Remaining * (1.f - FMath::Exp(-K * Dt));
	Remaining -= Share;
	return Share;
}

void FBSHeroCrowdPull::Step(float Target, const FBSHeroCameraConfig& Config, float Dt)
{
	if (Target >= Weight)
	{
		BelowS = 0.f;
	}
	else
	{
		BelowS += Dt;
		if (BelowS < Config.CrowdHoldS)
		{
			return;
		}
	}
	Weight = FBSHeroCameraRules::Smooth(Weight, Target, Config.CrowdRiseK, Config.CrowdFallK, Dt);
}

void FBSHeroCastConfig::Load(const FBSFlatJson& Hero)
{
	bValid = Hero.TextOr(TEXT("vfx.style"), TEXT("aaa")) == TEXT("aaa") && Hero.HasObject(TEXT("vfx.aaa.ult_camera"));
	if (!bValid)
	{
		return;
	}
	auto Read = [&Hero](const TCHAR* Field, float Default) { return Hero.NumberOr(FString(TEXT("vfx.aaa.ult_camera.")) + Field, Default); };
	ZoomFovDeg = Read(TEXT("zoom_fov_deg"), ZoomFovDeg);
	ZoomDistanceM = Read(TEXT("zoom_distance"), ZoomDistanceM);
	SnapFovDeg = Read(TEXT("snap_fov_deg"), SnapFovDeg);
	SnapDistanceM = Read(TEXT("snap_distance"), SnapDistanceM);
	SnapS = FMath::Max(Read(TEXT("snap_s"), SnapS), 0.01f);
	SettleS = FMath::Max(Read(TEXT("settle_s"), SettleS), 0.01f);
	MaxHoldS = Read(TEXT("max_hold_s"), MaxHoldS);
}

void FBSHeroCastCamera::Begin(float InWindupS, const FBSHeroCastConfig& InConfig)
{
	Config = InConfig;
	WindupS = FMath::Max(InWindupS, 0.05f);
	Time = 0.f;
	Phase = EPhase::In;
}

void FBSHeroCastCamera::Release()
{
	if (Phase != EPhase::In) { return; } // vague sans préparation, ou deuxième vague : pas de nouveau recul
	From = Current();
	Time = 0.f;
	Phase = EPhase::Out;
}

void FBSHeroCastCamera::Cancel()
{
	Phase = EPhase::Idle;
	Time = 0.f;
}

FVector2D FBSHeroCastCamera::Tick(float Dt)
{
	if (Phase == EPhase::Idle)
	{
		return FVector2D::ZeroVector;
	}
	Time += Dt;
	if (Phase == EPhase::In && Time > WindupS + Config.MaxHoldS)
	{
		Release();
	}
	if (Phase == EPhase::Out && Time >= Config.SnapS + Config.SettleS)
	{
		Cancel();
	}
	return Current();
}

FVector2D FBSHeroCastCamera::Current() const
{
	if (Phase == EPhase::In)
	{
		return OffsetIn(Time);
	}
	if (Phase == EPhase::Idle)
	{
		return FVector2D::ZeroVector;
	}
	const FVector2D Wide(static_cast<double>(Config.SnapFovDeg), static_cast<double>(Config.SnapDistanceM));
	if (Time < Config.SnapS)
	{
		// Départ brutal : l'éjection se lit en une ou deux images
		const double W = 1.0 - static_cast<double>(FMath::Pow(1.f - Time / Config.SnapS, 3.f));
		return FVector2D(From.X + (Wide.X - From.X) * W, From.Y + (Wide.Y - From.Y) * W);
	}
	const float Left = 1.f - FMath::Clamp((Time - Config.SnapS) / Config.SettleS, 0.f, 1.f);
	return Wide * static_cast<double>(Left * Left);
}

FVector2D FBSHeroCastCamera::OffsetIn(float AtS) const
{
	const float U = FMath::Clamp(AtS / WindupS, 0.f, 1.f);
	const double Z = static_cast<double>(U * U * (3.f - 2.f * U));
	return FVector2D(static_cast<double>(Config.ZoomFovDeg) * Z, static_cast<double>(Config.ZoomDistanceM) * Z);
}
