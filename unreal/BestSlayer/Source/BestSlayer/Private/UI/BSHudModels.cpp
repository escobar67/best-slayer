#include "UI/BSHudModels.h"

#include <cmath>

// --- Formules ----------------------------------------------------------------------------------------------------

EBSHpBand BSHudMath::HpBand(float Ratio, float Low, float Mid)
{
	if (Ratio > Mid)
	{
		return EBSHpBand::High;
	}
	return Ratio > Low ? EBSHpBand::Mid : EBSHpBand::Low;
}

bool BSHudMath::LowHealthAlert(float Ratio, float Low)
{
	return Ratio > 0.f && Ratio <= Low;
}

int32 BSHudMath::HpShown(float Value)
{
	return FMath::CeilToInt(FMath::Max(Value, 0.f) - 0.0001f);
}

float BSHudMath::TrailStep(float Trail, float Current, float Gap, float Held, float Dt, float Hold, float Fade)
{
	if (Trail <= Current)
	{
		return Current;
	}
	if (Held < Hold)
	{
		return Trail;
	}
	const float Speed = FMath::Max(Gap, 0.0001f) / FMath::Max(Fade, 0.0001f);
	return FMath::Max(Current, Trail - Speed * Dt);
}

float BSHudMath::PulseAlpha(float T, float Period, float MinA, float MaxA)
{
	const float Phase = 0.5f - 0.5f * FMath::Cos(2.f * PI * T / FMath::Max(Period, 0.01f));
	return MinA + (MaxA - MinA) * Phase;
}

float BSHudMath::FlashAlpha(float Age, float Duration)
{
	if (Age < 0.f || Duration <= 0.f)
	{
		return 0.f;
	}
	return FMath::Clamp(1.f - Age / Duration, 0.f, 1.f);
}

int32 BSHudMath::CooldownSeconds(float SecondsLeft, float MinS)
{
	if (SecondsLeft <= MinS)
	{
		return -1;
	}
	return FMath::CeilToInt(SecondsLeft - 0.0001f);
}

float BSHudMath::ClampSetting(float V, float Lo, float Hi)
{
	return FMath::Clamp(V, Lo, Hi);
}

float BSHudMath::EaseOut(float T)
{
	const float U = 1.f - FMath::Clamp(T, 0.f, 1.f);
	return 1.f - U * U * U;
}

// --- Barre de vie ------------------------------------------------------------------------------------------------

void FBSHealthBarModel::Update(float Current, float Max, float Dt)
{
	const float Ratio = FMath::Clamp(Current / FMath::Max(Max, 1.f), 0.f, 1.f);
	if (!bInitialised)
	{
		// Premier relevé : pas de traînée ni d'éclat à l'apparition du HUD
		bInitialised = true;
		HpRatio = Ratio;
		Trail = Ratio;
	}
	else if (Ratio < HpRatio - 0.00001f)
	{
		// Coup reçu : la traînée garde l'ancienne valeur, puis fond (perte en deux temps, hud.gd)
		Trail = FMath::Max(Trail, HpRatio);
		Gap = Trail - Ratio;
		Held = 0.f;
		SinceHit = 0.f;
	}
	else if (Ratio > HpRatio + 0.00001f)
	{
		Trail = Ratio;
		SinceHeal = 0.f;
	}
	HpRatio = Ratio;
	Cur = Current;
	MaxHp = Max;

	Held += Dt;
	SinceHit += Dt;
	SinceHeal += Dt;
	Trail = BSHudMath::TrailStep(Trail, HpRatio, Gap, Held, Dt, Tuning.TrailHold, Tuning.TrailFade);
	// La pulsation repart du creux à chaque passage en vie basse : pas de bord déjà au maximum à l'entrée
	PulseT = IsLow() ? PulseT + Dt : 0.f;
}

float FBSHealthBarModel::LowPulse() const
{
	if (!IsLow())
	{
		return 0.f;
	}
	return BSHudMath::PulseAlpha(PulseT, Tuning.PulsePeriod, Tuning.PulseMin, Tuning.PulseMax);
}

// --- Vague -------------------------------------------------------------------------------------------------------

FBSWaveLine FBSWaveHudModel::MakeLine(EBSHudPhase Phase, int32 Wave, int32 FinalWave, float Countdown)
{
	FBSWaveLine L;
	L.Wave = Wave;
	L.Total = FinalWave;
	const int32 Secs = Countdown >= 0.f ? FMath::CeilToInt(Countdown - 0.0001f) : -1;
	switch (Phase)
	{
	case EBSHudPhase::Prep:
		L.Kind = EBSWaveLineKind::Prepare;
		L.Seconds = Secs;
		break;
	case EBSHudPhase::Wave:
		L.Kind = Wave > 0 ? EBSWaveLineKind::Wave : EBSWaveLineKind::Prepare;
		break;
	case EBSHudPhase::Break:
		// La pause qui suit la dernière vague mène au boss final
		L.Kind = Wave >= FinalWave ? EBSWaveLineKind::BreakFinal : EBSWaveLineKind::BreakNext;
		L.Seconds = FMath::Max(Secs, 0);
		break;
	case EBSHudPhase::Boss:
		L.Kind = EBSWaveLineKind::Boss;
		break;
	default:
		L.Kind = EBSWaveLineKind::Hidden;
		break;
	}
	return L;
}

void FBSWaveHudModel::Update(EBSHudPhase Phase, int32 Wave, int32 FinalWave, float Countdown, float Dt)
{
	BannerAge += Dt;
	SinceLineChange += Dt;
	const FBSWaveLine Next = MakeLine(Phase, Wave, FinalWave, Countdown);
	// Seul un changement de genre ou de vague fait briller la ligne (pas chaque seconde du compte à rebours)
	if (Next.Kind != CurrentLine.Kind || Next.Wave != CurrentLine.Wave)
	{
		SinceLineChange = bHasPhase ? 0.f : 1.0e9f;
	}
	CurrentLine = Next;

	if (bHasPhase)
	{
		if (Phase == EBSHudPhase::Wave && (LastPhase != EBSHudPhase::Wave || Wave != LastWave) && Wave > 0)
		{
			StartBanner(Wave >= FinalWave ? EBSBannerKind::LastWave : EBSBannerKind::WaveStart, Wave);
		}
		else if (Phase == EBSHudPhase::Boss && LastPhase != EBSHudPhase::Boss)
		{
			StartBanner(EBSBannerKind::BossIncoming, Wave);
		}
		else if (Phase == EBSHudPhase::Victory && LastPhase != EBSHudPhase::Victory)
		{
			StartBanner(EBSBannerKind::Victory, Wave);
		}
		else if (Phase == EBSHudPhase::Defeat && LastPhase != EBSHudPhase::Defeat)
		{
			StartBanner(EBSBannerKind::Defeat, Wave);
		}
	}
	else if (Phase == EBSHudPhase::Wave && Wave > 0)
	{
		// HUD ouvert en pleine vague (rechargement) : la bannière est montrée quand même
		StartBanner(Wave >= FinalWave ? EBSBannerKind::LastWave : EBSBannerKind::WaveStart, Wave);
	}
	bHasPhase = true;
	LastPhase = Phase;
	LastWave = Wave;
}

void FBSWaveHudModel::StartBanner(EBSBannerKind Kind, int32 Wave)
{
	BannerKind = Kind;
	BannerWave = Wave;
	BannerAge = 0.f;
}

float FBSWaveHudModel::BannerSeconds() const
{
	return BannerKind == EBSBannerKind::BossIncoming ? Tuning.BossBannerSeconds : Tuning.WaveBannerSeconds;
}

FBSBannerState FBSWaveHudModel::Banner() const
{
	FBSBannerState S;
	const float Life = BannerSeconds();
	// Victoire et défaite : la bannière reste (l'écran de fin, plus tard, la recouvre)
	const bool bStays = BannerKind == EBSBannerKind::Victory || BannerKind == EBSBannerKind::Defeat;
	if (BannerKind == EBSBannerKind::None || (!bStays && BannerAge >= Life))
	{
		return S;
	}
	S.Kind = BannerKind;
	S.Wave = BannerWave;
	const float In = Tuning.BannerPopS > 0.f ? BSHudMath::EaseOut(BannerAge / Tuning.BannerPopS) : 1.f;
	const float Out = bStays ? 1.f : FMath::Clamp((Life - BannerAge) / FMath::Max(Tuning.BannerFadeS, 0.001f), 0.f, 1.f);
	S.Alpha = FMath::Min(In, Out);
	S.Scale = Tuning.BannerPopScale + (1.f - Tuning.BannerPopScale) * In;
	return S;
}

// --- Fondu sous les cartes ---------------------------------------------------------------------------------------

void FBSHudFadeModel::Update(bool bOfferOpen, float Dt)
{
	if (bOfferOpen)
	{
		Value = Tuning.OfferFadeOutS > 0.f ? FMath::Max(Value - Dt / Tuning.OfferFadeOutS, 0.f) : 0.f;
	}
	else
	{
		Value = Tuning.OfferFadeInS > 0.f ? FMath::Min(Value + Dt / Tuning.OfferFadeInS, 1.f) : 1.f;
	}
}
