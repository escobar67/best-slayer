#include "UI/BSHudModels.h"
#include "Core/BSLangue.h"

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
	const float SafeMax = FMath::Max(Max, 1.f);
	const float Ratio = FMath::Clamp(Current / SafeMax, 0.f, 1.f);
	if (!bInitialised)
	{
		// Premier relevé : pas de traînée ni d'éclat à l'apparition du HUD
		bInitialised = true;
		HpRatio = Ratio;
		Trail = Ratio;
	}
	else
	{
		if (FMath::Abs(Max - MaxHp) > 0.0001f && MaxHp > 0.f)
		{
			// Le maximum change (carte « +PV max ») : la traînée garde ses PV sur la nouvelle échelle, sans éclat
			Trail = FMath::Clamp(Trail * MaxHp / SafeMax, 0.f, 1.f);
		}
		if (Current < Cur - 0.0001f)
		{
			// Perte de vie (en PV, pas en part : un maximum qui grandit n'est pas un coup)
			const float Loss = (Cur - Current) / SafeMax;
			Trail = FMath::Max(Trail, FMath::Clamp(Cur / SafeMax, 0.f, 1.f));
			Gap = Trail - Ratio;
			SmallLoss += Loss;
			SinceLoss = 0.f;
			if (SmallLoss >= Tuning.HitMinShare)
			{
				// Coup net : la traînée tient l'ancienne valeur, puis fond (perte en deux temps, hud.gd) ; éclat, secousse
				LastHit = SmallLoss * SafeMax;
				LostFrom = FMath::Min(Ratio + SmallLoss, 1.f);
				LostTo = Ratio;
				SmallLoss = 0.f;
				Held = 0.f;
				SinceHit = 0.f;
				++HitCount;
			}
		}
		else if (Current > Cur + 0.0001f)
		{
			// Soin : la traînée encore au-dessus continue de fondre depuis où elle était
			Trail = FMath::Max(Trail, Ratio);
			SinceHeal = 0.f;
		}
	}
	HpRatio = Ratio;
	Cur = Current;
	MaxHp = Max;

	Held += Dt;
	SinceHit += Dt;
	SinceHeal += Dt;
	SinceLoss += Dt;
	if (SinceLoss > 0.5f)
	{
		SmallLoss = 0.f;
	}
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
	if (bReduceMotion)
	{
		return 0.5f * (Tuning.PulseMin + Tuning.PulseMax);
	}
	return BSHudMath::PulseAlpha(PulseT, Tuning.PulsePeriod, Tuning.PulseMin, Tuning.PulseMax);
}

// --- Palette daltonienne -----------------------------------------------------------------------------------------

namespace
{
	FBSRgb Hex(uint32 V)
	{
		return FBSRgb{((V >> 16) & 0xFF) / 255.f, ((V >> 8) & 0xFF) / 255.f, (V & 0xFF) / 255.f};
	}
}

FBSDangerPalette::FBSDangerPalette()
{
	// feedback.json > colorblind (2026-12-21) : corps à corps, tirs, feu, foudre, Faille
	const uint32 B[RoleCount] = {0xE0331F, 0x6CFF4F, 0xFF8A1F, 0x3FA8FF, 0x9B4DFF};
	const uint32 M[3][RoleCount] = {
		{0xFFB000, 0x4F8BFF, 0xFE6100, 0xEAF2FF, 0x8F5BD9},
		{0xFFC20A, 0x3E7CFF, 0xE66100, 0xEAF2FF, 0x9A6BE0},
		{0xF0203A, 0x3BE87A, 0xFF7FBF, 0xF2F2F2, 0x7D2BB5}};
	for (int32 R = 0; R < RoleCount; ++R)
	{
		Base[R] = Hex(B[R]);
		for (int32 K = 0; K < 3; ++K)
		{
			Modes[K][R] = Hex(M[K][R]);
		}
	}
}

int32 FBSDangerPalette::RoleOf(const FBSRgb& C) const
{
	int32 Best = -1;
	float BestD = Tolerance;
	for (int32 R = 0; R < RoleCount; ++R)
	{
		const float D = FMath::Sqrt(FMath::Square(C.R - Base[R].R) + FMath::Square(C.G - Base[R].G) + FMath::Square(C.B - Base[R].B));
		if (D <= BestD)
		{
			BestD = D;
			Best = R;
		}
	}
	return Best;
}

FBSRgb FBSDangerPalette::Adapt(const FBSRgb& C, EBSColorblindMode Mode) const
{
	if (Mode == EBSColorblindMode::None)
	{
		return C;
	}
	const int32 Role = RoleOf(C);
	return Role < 0 ? C : Modes[static_cast<int32>(Mode) - 1][Role];
}

// --- Barre du boss -----------------------------------------------------------------------------------------------

TArray<float> FBSBossBarModel::PhaseAnchors(const TArray<float>& Thresholds)
{
	// Tri par insertion, du plus haut au plus bas (deux ou trois seuils au plus)
	TArray<float> Out;
	for (float T : Thresholds)
	{
		if (T <= 0.f || T >= 1.f)
		{
			continue;
		}
		int32 At = 0;
		while (At < Out.Num() && Out[At] >= T)
		{
			++At;
		}
		Out.Insert(T, At);
	}
	return Out;
}

float FBSBossBarModel::FillRatio(float Elapsed, float InFillTime)
{
	if (InFillTime <= 0.f)
	{
		return 1.f;
	}
	const float T = FMath::Clamp(Elapsed / InFillTime, 0.f, 1.f);
	return 1.f - (1.f - T) * (1.f - T) * (1.f - T);
}

int32 FBSBossBarModel::MarkersPassed(float Ratio, const TArray<float>& InAnchors)
{
	int32 N = 0;
	for (float A : InAnchors)
	{
		if (Ratio <= A + 0.0005f)
		{
			++N;
		}
	}
	return N;
}

const TCHAR* FBSBossBarModel::Roman(int32 N)
{
	static const TCHAR* Table[] = {TEXT("I"), TEXT("II"), TEXT("III"), TEXT("IV"), TEXT("V"), TEXT("VI"), TEXT("VII"), TEXT("VIII"), TEXT("IX"), TEXT("X")};
	return Table[FMath::Clamp(N, 1, 10) - 1];
}

void FBSBossBarModel::Start(const TArray<float>& Thresholds, float IntroS, float RevealS)
{
	bActive = true;
	MarkerAnchors = PhaseAnchors(Thresholds);
	BurstAge.Reset();
	for (int32 I = 0; I < MarkerAnchors.Num(); ++I)
	{
		BurstAge.Add(1.0e9f);
	}
	const float Reveal = FMath::Clamp(RevealS, 0.f, FMath::Max(IntroS, 0.f));
	FillTime = FMath::Max((IntroS - Reveal) * Tuning.BossFillShare, 0.f);
	FillElapsed = -Reveal;
	StaggerValue = 0.f;
	StaggerMax = 1.f;
	StunShown = false;
	HealthRatio = 1.f;
	ShownRatio = FillTime > 0.f || Reveal > 0.f ? 0.f : 1.f;
	Trail = ShownRatio;
	HoldLeft = 0.f;
	SinceHit = 1.0e9f;
	PhaseNum = 1;
	bGuardClosed = false;
	GuardShown = 0.f;
	OpenLeft = 0.f;
}

FString FBSBossBarModel::GuardLabel() const
{
	if (OpenLeft > 0.f)
	{
		return BS_TR("OUVERTE ! FRAPPE");
	}
	if (GuardShown <= 0.01f)
	{
		return FString();
	}
	// Sans zéro en trop : 0,1
	const int32 Hundredths = FMath::RoundToInt(FMath::Clamp(GuardMult, 0.f, 1.f) * 100.f);
	FString Share = FString::FromInt(Hundredths / 100);
	if (Hundredths % 100 != 0)
	{
		Share += BSLangue::Comma();
		Share += FString::FromInt(Hundredths % 100 / 10);
		if (Hundredths % 10 != 0) { Share += FString::FromInt(Hundredths % 10); }
	}
	return BS_SAY("PROTÉGÉE · DÉGÂTS ×%s", Share);
}

void FBSBossBarModel::Update(float Current, float Max, float Dt)
{
	if (!bActive)
	{
		return;
	}
	const float R = FMath::Clamp(Current / FMath::Max(Max, 1.f), 0.f, 1.f);
	if (R < HealthRatio - 0.0001f)
	{
		SinceHit = 0.f;
		// Arrêt sur image, ralenti, retour de la caméra : le morceau perdu attend qu'on le regarde
		const bool bHeavy = StunShown && HealthRatio - R >= BossHeavyShare && !IsFilling();
		if (bHeavy) { SinceHeavy = 0.f; }
		HoldLeft = FMath::Max(HoldLeft, bHeavy ? BossHeavyS * 0.7f : Tuning.BossTrailHold);
	}
	HealthRatio = R;
	SinceHeavy += Dt;
	SinceHit += Dt;
	OpenLeft = FMath::Max(OpenLeft - Dt, 0.f);
	if (GuardShown > 0.5f && !bGuardClosed)
	{
		OpenLeft = Tuning.BossGuardOpenS; // il s'ouvre : la barre éclate, c'est le moment de frapper
	}
	const float GuardStep = Tuning.BossGuardFadeS > 0.f ? Dt / Tuning.BossGuardFadeS : 1.f;
	GuardShown = FMath::Clamp(GuardShown + (bGuardClosed ? GuardStep : -GuardStep), 0.f, 1.f);
	for (float& Age : BurstAge)
	{
		Age += Dt;
	}
	if (IsFilling())
	{
		FillElapsed += Dt;
		ShownRatio = FMath::Min(FillRatio(FillElapsed, FillTime), HealthRatio);
		Trail = ShownRatio;
		return;
	}
	ShownRatio = HealthRatio;
	if (Trail <= HealthRatio)
	{
		Trail = HealthRatio;
		HoldLeft = 0.f;
	}
	else if (HoldLeft > 0.f)
	{
		HoldLeft = FMath::Max(HoldLeft - Dt, 0.f);
	}
	else
	{
		Trail = FMath::Max(Trail - Tuning.BossTrailSpeed * Dt, HealthRatio);
	}
	const int32 Passed = MarkersPassed(HealthRatio, MarkerAnchors);
	while (PhaseNum < Passed + 1)
	{
		if (BurstAge.IsValidIndex(PhaseNum - 1))
		{
			BurstAge[PhaseNum - 1] = 0.f;
		}
		++PhaseNum;
	}
}

void FBSBossBarModel::SetStagger(float Value, float Maximum)
{
	StaggerValue = FMath::Max(Value, 0.f);
	StaggerMax = FMath::Max(Maximum, 0.001f);
	if (StunShown && StaggerValue <= 0.f)
	{
		StunShown = false;
	}
}

void FBSBossBarModel::SetStunned()
{
	StunShown = true;
}

float FBSBossBarModel::MarkerBurst(int32 Index) const
{
	return BurstAge.IsValidIndex(Index) ? BSHudMath::FlashAlpha(BurstAge[Index], Tuning.BossMarkerBurstS) : 0.f;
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
	if (BannerKind == EBSBannerKind::BossPhase)
	{
		return Tuning.PhaseCardSeconds;
	}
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
