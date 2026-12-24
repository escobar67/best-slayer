#include "Hero/Control/BSHeroLock.h"

namespace
{
	double LockFlatCm(const FBSLockView& View, const FVector& At)
	{
		return FMath::Sqrt((At.X - View.Pivot.X) * (At.X - View.Pivot.X) + (At.Y - View.Pivot.Y) * (At.Y - View.Pivot.Y));
	}

	float LockYawTo(const FBSLockView& View, const FVector& At)
	{
		return static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(At.Y - View.Pivot.Y, At.X - View.Pivot.X)));
	}

	float LockOffDeg(const FBSLockView& View, const FBSLockFoe& Foe)
	{
		return static_cast<float>(FMath::UnwindDegrees(LockYawTo(View, Foe.At) - View.YawDeg));
	}

	float LockAwayM(const FBSLockView& View, const FBSLockFoe& Foe) { return static_cast<float>(LockFlatCm(View, Foe.At)) / 100.f; }

	/** L'épaule ne tourne jamais le regard de plus que cela : collée au héros, la cible passe un peu à gauche du centre. */
	constexpr float LockShoulderMaxSin = 0.3f;
	/** Tangage de repos au contact, où viser le corps ferait plonger la caméra. */
	constexpr float LockRestPitchDeg = -10.f;
	constexpr float LockFlatFromM = 5.f;
	/** Prise qui se referme et se relâche (1/s). */
	constexpr float LockGripS = 8.f;
}

void FBSHeroLockConfig::Load(const FBSFlatJson& Json, TArray<FString>& OutErrors)
{
	struct FLine { const TCHAR* Key; float* To; };
	const FLine Lines[] = {
		{TEXT("lock.range_m"), &RangeM}, {TEXT("lock.keep_m"), &KeepM}, {TEXT("lock.cone_deg"), &ConeDeg}, {TEXT("lock.hidden_s"), &HiddenS},
		{TEXT("lock.next_delay_s"), &NextDelayS}, {TEXT("lock.next_cone_deg"), &NextConeDeg}, {TEXT("lock.distance_weight"), &DistanceWeight},
		{TEXT("lock.big_bonus"), &BigBonus}, {TEXT("lock.turn_k"), &TurnK}, {TEXT("lock.max_deg_s"), &MaxDegS}, {TEXT("lock.calm_deg_s"), &CalmDegS},
		{TEXT("lock.rival_deg_s"), &RivalDegS}, {TEXT("lock.near_m"), &NearM}, {TEXT("lock.near_share"), &NearShare},
		{TEXT("lock.pitch_min_deg"), &PitchMinDeg}, {TEXT("lock.pitch_max_deg"), &PitchMaxDeg}, {TEXT("lock.big_pitch_deg"), &BigPitchDeg},
		{TEXT("lock.big_height_m"), &BigHeightM}, {TEXT("lock.lean_deg"), &LeanDeg}, {TEXT("lock.lean_k"), &LeanK}, {TEXT("lock.swipe_deg"), &SwipeDeg},
		{TEXT("lock.swipe_k"), &SwipeK}, {TEXT("lock.release_deg"), &ReleaseDeg}, {TEXT("lock.stick_on"), &StickOn}, {TEXT("lock.stick_off"), &StickOff},
		{TEXT("lock.stick_release_s"), &StickReleaseS}, {TEXT("lock.switch_s"), &SwitchS}, {TEXT("lock.aim_deg"), &AimDeg}, {TEXT("lock.shake_share"), &ShakeShare}};
	// Clé propre à Unreal : absente, le jeu est celui de Godot
	bOn = Json.Has(FString(TEXT("lock.range_m")));
	for (const FLine& Line : Lines)
	{
		if (!Json.Number(FString(Line.Key), *Line.To) && bOn) { OutErrors.Add(FString(TEXT("hero_controller.json > ")) + Line.Key + TEXT(" : clé absente")); }
	}
}

int32 FBSHeroLock::Best(const FBSHeroLockConfig& C, const FBSLockView& View, const TArray<FBSLockFoe>& Foes, float ConeDeg)
{
	int32 Found = -1;
	float Lowest = 0.f;
	for (int32 I = 0; I < Foes.Num(); ++I)
	{
		const float Off = FMath::Abs(LockOffDeg(View, Foes[I]));
		const float Away = LockAwayM(View, Foes[I]);
		if (!Foes[I].bSeen || Off > ConeDeg || Away > C.RangeM) { continue; }
		const float Score = Off / FMath::Max(ConeDeg, 1.f) + C.DistanceWeight * Away / FMath::Max(C.RangeM, 1.f) - (Foes[I].bBig ? C.BigBonus : 0.f);
		if (Found < 0 || Score < Lowest)
		{
			Found = I;
			Lowest = Score;
		}
	}
	return Found;
}

int32 FBSHeroLock::Beside(const FBSHeroLockConfig& C, const FBSLockView& View, const TArray<FBSLockFoe>& Foes, int32 From, int32 Way)
{
	const float Start = From >= 0 && From < Foes.Num() ? LockOffDeg(View, Foes[From]) : 0.f;
	int32 Found = -1;
	float Nearest = 0.f;
	for (int32 I = 0; I < Foes.Num(); ++I)
	{
		if (I == From || !Foes[I].bSeen || LockAwayM(View, Foes[I]) > C.RangeM) { continue; }
		const float Off = LockOffDeg(View, Foes[I]);
		const float Gap = (Off - Start) * static_cast<float>(Way);
		// Dans la prise seulement : un coup de stick ne fait jamais faire demi-tour
		if (FMath::Abs(Off) > C.NextConeDeg || Gap <= 0.f) { continue; }
		// À angle presque égal, la plus proche du héros
		const float Score = Gap + LockAwayM(View, Foes[I]) * 0.5f;
		if (Found < 0 || Score < Nearest)
		{
			Found = I;
			Nearest = Score;
		}
	}
	return Found;
}

void FBSHeroLock::LookAt(const FBSHeroLockConfig& C, const FBSLockView& View, const FBSLockFoe& Foe, float& OutYawDeg, float& OutPitchDeg)
{
	// Calculé depuis l'attache du bras, pas depuis l'objectif : la caméra ne court pas après sa propre place
	const float Away = FMath::Max(static_cast<float>(LockFlatCm(View, Foe.At)), 1.f);
	const float Side = FMath::Clamp(View.ShoulderCm / Away, -LockShoulderMaxSin, LockShoulderMaxSin);
	OutYawDeg = LockYawTo(View, Foe.At) - FMath::RadiansToDegrees(FMath::Asin(Side));
	if (Foe.HeightM >= C.BigHeightM)
	{
		OutPitchDeg = C.BigPitchDeg;
		return;
	}
	const float Up = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Foe.At.Z - View.Pivot.Z), Away));
	const float Share = FMath::Clamp(Away / 100.f / LockFlatFromM, 0.f, 1.f);
	OutPitchDeg = FMath::Clamp(LockRestPitchDeg + (Up - LockRestPitchDeg) * Share, C.PitchMinDeg, C.PitchMaxDeg);
}

void FBSHeroLock::Take(int32 Id, const FBSLockView& View)
{
	if (Target == 0)
	{
		Yaw = View.YawDeg;
		Pitch = View.PitchDeg;
		YawOff.Speed = 0.f;
		PitchOff.Speed = 0.f;
		Lean = 0.f;
	}
	Target = Id;
	Grip = 0.f;
	HiddenS = 0.f;
	WaitS = 0.f;
	Swipe = 0.f;
}

void FBSHeroLock::Release()
{
	Target = 0;
	WaitS = 0.f;
	Grip = 0.f;
	HiddenS = 0.f;
	Swipe = 0.f;
	StickS = 0.f;
	Lean = 0.f;
}

FBSHeroLock::EEvent FBSHeroLock::Gesture(const FBSHeroLockConfig& C, const FBSLockHands& Hands, const FBSLockView& View, const TArray<FBSLockFoe>& Foes, int32 At, float Dt)
{
	SwitchLeftS = FMath::Max(SwitchLeftS - Dt, 0.f);
	Swipe = Swipe * FMath::Exp(-C.SwipeK * Dt) + static_cast<float>(Hands.Mouse.X);
	const float StickX = static_cast<float>(Hands.Stick.X);
	const bool bPushed = FMath::Abs(StickX) >= C.StickOn;
	int32 Way = Hands.Step;
	if (Way == 0 && FMath::Abs(Swipe) >= C.SwipeDeg) { Way = Swipe > 0.f ? 1 : -1; }
	if (Way == 0 && bPushed && bStickReady) { Way = StickX > 0.f ? 1 : -1; }
	if (bPushed) { bStickReady = false; }
	else if (FMath::Abs(StickX) <= C.StickOff) { bStickReady = true; }
	StickS = bPushed ? StickS + Dt : 0.f;
	if (Way != 0 && SwitchLeftS <= 0.f)
	{
		if (const int32 Next = Beside(C, View, Foes, At, Way); Next >= 0)
		{
			Take(Foes[Next].Id, View);
			SwitchLeftS = C.SwitchS;
			StickS = 0.f;
			return EEvent::Switched;
		}
	}
	// Personne de ce côté et le joueur insiste : c'est lui qui tient la caméra
	if (FMath::Abs(Swipe) >= C.ReleaseDeg || StickS >= C.StickReleaseS)
	{
		Release();
		return EEvent::Lost;
	}
	return EEvent::None;
}

void FBSHeroLock::Turn(const FBSHeroLockConfig& C, const FBSLockView& View, const FBSLockFoe& Foe, float Dt)
{
	float WantYaw = 0.f;
	float WantPitch = 0.f;
	LookAt(C, View, Foe, WantYaw, WantPitch);
	WantPitch = FMath::Clamp(WantPitch + Lean, C.PitchMinDeg - C.LeanDeg, C.PitchMaxDeg + C.LeanDeg);
	const float Near = FMath::Clamp(LockAwayM(View, Foe) / FMath::Max(C.NearM, 0.1f), C.NearShare, 1.f);
	const float Fastest = FMath::Min(View.bCalm ? C.CalmDegS : C.MaxDegS, Foe.bRival ? C.RivalDegS : C.MaxDegS) * Near;
	YawOff.Value = static_cast<float>(FMath::UnwindDegrees(View.YawDeg - WantYaw));
	PitchOff.Value = View.PitchDeg - WantPitch;
	YawOff.Step(0.f, C.TurnK, Fastest, Dt);
	PitchOff.Step(0.f, C.TurnK, Fastest * 0.5f, Dt);
	Yaw = static_cast<float>(FMath::UnwindDegrees(WantYaw + YawOff.Value));
	Pitch = WantPitch + PitchOff.Value;
}

FBSHeroLock::EEvent FBSHeroLock::Step(const FBSHeroLockConfig& C, int32 Mode, bool bNext, const FBSLockHands& Hands, const FBSLockView& View,
	const TArray<FBSLockFoe>& Foes, float Dt)
{
	const bool bHadOne = IsOn() || IsWaiting();
	if (!C.bOn || Mode == 2 || (bHadOne && Mode == 1 && !Hands.bHeld) || (bHadOne && Mode == 0 && Hands.bPressed))
	{
		Release();
		return bHadOne ? EEvent::Lost : EEvent::None;
	}
	if (!bHadOne)
	{
		if (!Hands.bPressed) { return EEvent::None; }
		const int32 First = Best(C, View, Foes, C.ConeDeg);
		if (First < 0) { return EEvent::Refused; }
		Take(Foes[First].Id, View);
		// Le geste en cours au moment de la prise n'est pas un changement de cible
		bStickReady = FMath::Abs(static_cast<float>(Hands.Stick.X)) <= C.StickOff;
		SwitchLeftS = C.SwitchS;
		Turn(C, View, Foes[First], Dt);
		return EEvent::Took;
	}
	if (IsWaiting())
	{
		WaitS -= Dt;
		if (WaitS > 0.f) { return EEvent::None; }
		WaitS = 0.f;
		const int32 After = Best(C, View, Foes, C.NextConeDeg);
		if (After < 0)
		{
			Release();
			return EEvent::Lost;
		}
		Take(Foes[After].Id, View);
		return EEvent::Switched;
	}
	int32 At = -1;
	for (int32 I = 0; I < Foes.Num(); ++I) { if (Foes[I].Id == Target) { At = I; } }
	if (At < 0)
	{
		// Tombée (ou partie) : on la voit finir avant de tourner la tête
		Release();
		WaitS = bNext ? FMath::Max(C.NextDelayS, 0.001f) : 0.f;
		return bNext ? EEvent::None : EEvent::Lost;
	}
	const EEvent Moved = Gesture(C, Hands, View, Foes, At, Dt);
	if (Moved == EEvent::Lost) { return Moved; }
	if (Moved == EEvent::Switched)
	{
		for (int32 I = 0; I < Foes.Num(); ++I) { if (Foes[I].Id == Target) { At = I; } }
	}
	const FBSLockFoe& Foe = Foes[At];
	HiddenS = Foe.bSeen ? 0.f : HiddenS + Dt;
	if (HiddenS >= C.HiddenS || LockAwayM(View, Foe) > C.KeepM)
	{
		Release();
		return EEvent::Lost;
	}
	const float WantGrip = 1.f - HiddenS / FMath::Max(C.HiddenS, 0.01f);
	Grip += FMath::Clamp(WantGrip - Grip, -LockGripS * Dt, LockGripS * Dt);
	const float Nudge = static_cast<float>(Hands.Mouse.Y);
	Lean = FMath::Clamp(Lean * FMath::Exp(-C.LeanK * Dt) + Nudge, -C.LeanDeg, C.LeanDeg);
	Turn(C, View, Foe, Dt);
	return Moved;
}
