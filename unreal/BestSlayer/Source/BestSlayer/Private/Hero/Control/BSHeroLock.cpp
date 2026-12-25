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
	/** Au-delà (degrés/s), la cible n'a pas tourné : elle a sauté ou le joueur l'a traversée. */
	constexpr float LockJumpDegS = 600.f;
}

void FBSHeroLockConfig::Load(const FBSFlatJson& Json, TArray<FString>& OutErrors)
{
	struct FLine { const TCHAR* Key; float* To; };
	const FLine Lines[] = {
		{TEXT("lock.range_m"), &RangeM}, {TEXT("lock.keep_m"), &KeepM}, {TEXT("lock.cone_deg"), &ConeDeg}, {TEXT("lock.hidden_s"), &HiddenS},
		{TEXT("lock.next_delay_s"), &NextDelayS}, {TEXT("lock.next_cone_deg"), &NextConeDeg}, {TEXT("lock.distance_weight"), &DistanceWeight},
		{TEXT("lock.big_bonus"), &BigBonus}, {TEXT("lock.turn_k"), &TurnK}, {TEXT("lock.max_deg_s"), &MaxDegS}, {TEXT("lock.calm_deg_s"), &CalmDegS},
		{TEXT("lock.rival_deg_s"), &RivalDegS}, {TEXT("lock.near_m"), &NearM}, {TEXT("lock.near_share"), &NearShare},
		{TEXT("lock.follow_share"), &FollowShare}, {TEXT("lock.follow_k"), &FollowK}, {TEXT("lock.big_far_pitch_deg"), &BigFarPitchDeg},
		{TEXT("lock.big_near_m"), &BigNearM}, {TEXT("lock.big_far_m"), &BigFarM}, {TEXT("lock.pause_deg_s"), &PauseDegS}, {TEXT("lock.pause_s"), &PauseS}, {TEXT("lock.return_s"), &ReturnS},
		{TEXT("lock.release_again_s"), &ReleaseAgainS}, {TEXT("lock.home_k"), &HomeK}, {TEXT("lock.home_deg_s"), &HomeDegS},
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
	const float Up = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Foe.At.Z - View.Pivot.Z), Away));
	if (Foe.HeightM >= C.BigHeightM)
	{
		const float Far = FMath::Clamp((Away / 100.f - C.BigNearM) / FMath::Max(C.BigFarM - C.BigNearM, 0.1f), 0.f, 1.f);
		OutPitchDeg = C.BigPitchDeg + (FMath::Clamp(Up, C.BigPitchDeg, C.BigFarPitchDeg) - C.BigPitchDeg) * Far * Far * (3.f - 2.f * Far);
		return;
	}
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
	bHoming = false;
	bHasWant = false;
	Follow = 0.f;
	// Le geste en cours a servi, ou n'était pas pour le verrouillage : la main se repose avant de compter à nouveau
	Swipe = 0.f;
	bMouseReady = false;
	MouseRestS = 0.f;
	AskedWay = 0;
	ServedWay = 0;
	bStickReady = false;
	StickS = -1.f;
}

void FBSHeroLock::Release()
{
	Target = 0;
	bHoming = false;
	WaitS = 0.f;
	Grip = 0.f;
	HiddenS = 0.f;
	Swipe = 0.f;
	StickS = -1.f;
	Lean = 0.f;
}

int32 FBSHeroLock::MouseWay(const FBSHeroLockConfig& C, float YawDeg, float Dt)
{
	MouseRestS = FMath::Abs(YawDeg) > C.PauseDegS * Dt ? 0.f : MouseRestS + Dt;
	AskedS -= Dt;
	if (AskedS <= 0.f) { AskedWay = 0; }
	if (MouseRestS > 0.f) { ServedS -= Dt; }
	if (ServedS <= 0.f) { ServedWay = 0; }
	if (ServedWay != 0)
	{
		BackDeg = FMath::Max(BackDeg * FMath::Exp(-C.SwipeK * Dt) - YawDeg * static_cast<float>(ServedWay), 0.f);
		if (BackDeg >= C.SwipeDeg)
		{
			// La main revient, elle ne demande rien : ce mouvement-là ne compte pas, le prochain oui
			ServedWay = 0;
			Swipe = 0.f;
			bMouseReady = false;
			return 0;
		}
	}
	if (!bMouseReady)
	{
		bMouseReady = MouseRestS >= C.PauseS - 1e-4f;
		return 0;
	}
	Swipe = Swipe * FMath::Exp(-C.SwipeK * Dt) + YawDeg;
	return FMath::Abs(Swipe) < C.SwipeDeg ? 0 : (Swipe > 0.f ? 1 : -1);
}

void FBSHeroLock::NoteServed(const FBSHeroLockConfig& C, int32 Way)
{
	ServedWay = Way;
	ServedS = C.ReturnS;
	BackDeg = 0.f;
}

FBSHeroLock::EEvent FBSHeroLock::Gesture(const FBSHeroLockConfig& C, const FBSLockHands& Hands, const FBSLockView& View, const TArray<FBSLockFoe>& Foes, int32 At, float Dt)
{
	SwitchLeftS = FMath::Max(SwitchLeftS - Dt, 0.f);
	const int32 Flick = MouseWay(C, static_cast<float>(Hands.Mouse.X), Dt);
	const float StickX = static_cast<float>(Hands.Stick.X);
	int32 Push = 0;
	if (FMath::Abs(StickX) >= C.StickOn)
	{
		if (bStickReady)
		{
			Push = StickX > 0.f ? 1 : -1;
			StickS = 0.f;
			bStickReady = false;
		}
		else if (StickS >= 0.f) { StickS += Dt; }
	}
	else if (FMath::Abs(StickX) <= C.StickOff)
	{
		bStickReady = true;
		StickS = -1.f;
	}
	const int32 Way = Hands.Step != 0 ? Hands.Step : (Flick != 0 ? Flick : Push);
	if (Way != 0 && SwitchLeftS <= 0.f)
	{
		if (const int32 Next = Beside(C, View, Foes, At, Way); Next >= 0)
		{
			Take(Foes[Next].Id, View);
			SwitchLeftS = C.SwitchS;
			if (Hands.Step == 0 && Flick != 0) { NoteServed(C, Flick); }
			return EEvent::Switched;
		}
	}
	if (Flick != 0) { NoteServed(C, Flick); }
	// Personne de ce côté et le joueur insiste, par un second grand geste ou un stick tenu : il reprend la caméra
	bool bInsists = StickS >= C.StickReleaseS;
	if (Flick != 0 && FMath::Abs(Swipe) >= C.ReleaseDeg)
	{
		bInsists = bInsists || AskedWay == Flick;
		AskedWay = Flick;
		AskedS = C.ReleaseAgainS;
		Swipe = 0.f;
		bMouseReady = false;
	}
	if (!bInsists) { return EEvent::None; }
	Release();
	return EEvent::Lost;
}

void FBSHeroLock::Turn(const FBSHeroLockConfig& C, const FBSLockView& View, const FBSLockFoe& Foe, float Dt)
{
	float WantYaw = 0.f;
	float WantPitch = 0.f;
	LookAt(C, View, Foe, WantYaw, WantPitch);
	WantPitch = FMath::Clamp(WantPitch + Lean, C.PitchMinDeg - C.LeanDeg, C.PitchMaxDeg + C.LeanDeg);
	const float Near = FMath::Clamp(LockAwayM(View, Foe) / FMath::Max(C.NearM, 0.1f), C.NearShare, 1.f);
	const float Limit = FMath::Min(View.bCalm ? C.CalmDegS : C.MaxDegS, Foe.bRival ? C.RivalDegS : C.MaxDegS);
	const float Rate = bHasWant && Dt > 0.f ? static_cast<float>(FMath::UnwindDegrees(WantYaw - LastWant)) / Dt : 0.f;
	Follow += ((FMath::Abs(Rate) > LockJumpDegS ? 0.f : Rate * C.FollowShare) - Follow) * (1.f - FMath::Exp(-C.FollowK * Dt));
	LastWant = WantYaw;
	bHasWant = true;
	YawOff.Value = static_cast<float>(FMath::UnwindDegrees(View.YawDeg + Follow * Dt - WantYaw));
	PitchOff.Value = View.PitchDeg - WantPitch;
	const float Fastest = Limit * Near;
	YawOff.Step(0.f, C.TurnK, Fastest, Dt);
	PitchOff.Step(0.f, C.TurnK, Fastest * 0.5f, Dt);
	const float Moved = static_cast<float>(FMath::UnwindDegrees(WantYaw + YawOff.Value - View.YawDeg));
	Yaw = static_cast<float>(FMath::UnwindDegrees(View.YawDeg + FMath::Clamp(Moved, -Limit * Dt, Limit * Dt)));
	Pitch = WantPitch + PitchOff.Value;
}

void FBSHeroLock::Home(const FBSHeroLockConfig& C, const FBSLockHands& Hands, const FBSLockView& View, float Dt)
{
	const float Fastest = FMath::Min(C.HomeDegS, View.bCalm ? C.CalmDegS : C.HomeDegS);
	const bool bHand = Hands.Stick.Size() > static_cast<double>(C.StickOff) || Hands.Mouse.Size() > static_cast<double>(C.PauseDegS * Dt);
	YawOff.Value = static_cast<float>(FMath::UnwindDegrees(View.YawDeg - HomeYaw));
	PitchOff.Value = View.PitchDeg - LockRestPitchDeg;
	if (bHand || (FMath::Abs(YawOff.Value) < 0.3f && FMath::Abs(PitchOff.Value) < 0.3f))
	{
		bHoming = false;
		return;
	}
	YawOff.Step(0.f, C.HomeK, Fastest, Dt);
	PitchOff.Step(0.f, C.HomeK, Fastest * 0.5f, Dt);
	Yaw = static_cast<float>(FMath::UnwindDegrees(HomeYaw + YawOff.Value));
	Pitch = LockRestPitchDeg + PitchOff.Value;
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
		if (!Hands.bPressed)
		{
			if (bHoming) { Home(C, Hands, View, Dt); }
			return EEvent::None;
		}
		const int32 First = Best(C, View, Foes, C.ConeDeg);
		if (First < 0)
		{
			// Le cap du héros à l'appui : il tourne avec la caméra quand il court, le suivre ne finirait jamais
			bHoming = true;
			HomeYaw = View.FacingDeg;
			YawOff.Speed = 0.f;
			PitchOff.Speed = 0.f;
			Home(C, Hands, View, Dt);
			return EEvent::Homing;
		}
		Take(Foes[First].Id, View);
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
