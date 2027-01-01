#include "Vfx/BSAaaHit.h"

bool FBSAaaHitConfig::Load(const FBSFlatJson& Feedback, const FBSFlatJson& Enemies, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	const auto Num = [&OutErrors](const FBSFlatJson& J, const TCHAR* Key)
	{
		float V = 0.f;
		if (!J.Number(Key, V))
		{
			OutErrors.Add(Key);
		}
		return V;
	};
	const auto Hex = [&Feedback, &OutErrors](const TCHAR* Key)
	{
		FString Text;
		FBSRgb C;
		if (!Feedback.Text(Key, Text) || !BSVfxMath::ParseHex(Text, C))
		{
			OutErrors.Add(Key);
			return FLinearColor(1.f, 1.f, 1.f);
		}
		return BSVfxMath::ToLinear(C);
	};
	HoldS = Num(Feedback, TEXT("flash.hold_ms")) / 1000.f;
	DecayS = Num(Feedback, TEXT("flash.decay_ms")) / 1000.f;
	CritTime = Num(Feedback, TEXT("flash.crit_time_mult"));
	Peak = Hex(TEXT("flash.peak_color"));
	Hurt = Hex(TEXT("flash.hero_hurt"));
	Burn = BSVfxMath::ToLinear(FBSRgb{1.f, 0.5f, 0.1f}); // `hero_hurt.gd > on_damage`, coup doux
	HurtS = Num(Feedback, TEXT("flash.enemy_s"));
	const auto RimNum = [&](const TCHAR* Key) { return Num(Feedback, *(FString(TEXT("rim")) + Key)); };
	TimeMult = RimNum(TEXT(".hit_time_mult"));
	Strength = RimNum(TEXT(".hit_strength"));
	CritStrength = RimNum(TEXT(".crit_strength"));
	Emission = RimNum(TEXT(".hit_emission"));
	CritEmission = RimNum(TEXT(".crit_emission"));
	Sharpness = RimNum(TEXT(".hit_sharpness"));
	Tint = RimNum(TEXT(".hit_tint"));
	ReachCm = Feedback.NumberOr(TEXT("rim.hit_reach_cm"), 0.f);
	ReachPart = Feedback.NumberOr(TEXT("rim.hit_reach_part"), 0.f);
	Far = Feedback.NumberOr(TEXT("rim.hit_far"), 1.f);
	Hit = Hex(TEXT("rim.hit_color"));
	SquashLight = Num(Feedback, TEXT("hit_common.squash.light"));
	SquashHeavy = Num(Feedback, TEXT("hit_common.squash.heavy"));
	SquashInS = Num(Feedback, TEXT("hit_common.squash.in_s"));
	SquashBackS = Num(Feedback, TEXT("hit_common.squash.back_s"));
	Rigid = Feedback.Texts(TEXT("hit_common.squash.rigid"));
	EliteRim = Num(Enemies, TEXT("elite.visual.rim"));
	return OutErrors.Num() == Before;
}

FBSAaaFlash FBSAaaFlash::Hit(const FBSAaaHitConfig& Config, const FLinearColor& AttackColor, bool bCrit, float Mix, bool bPeak, bool bRimOnly)
{
	FBSAaaFlash F;
	const float Time = bCrit ? Config.CritTime : 1.f;
	F.Age = 0.f;
	F.HoldS = bPeak ? Config.HoldS * Time : 0.f;
	F.DecayS = FMath::Max(Config.DecayS * Time, 0.01f);
	F.Strength = (bCrit ? Config.CritStrength : Config.Strength) * Mix;
	F.Emission = bRimOnly ? 0.f : (bCrit ? Config.CritEmission : Config.Emission) * Mix;
	F.Tail = BSVfxMath::Mix(AttackColor, Config.Hit, Config.Tint);
	F.Peak = bPeak ? Config.Peak : F.Tail;
	return F;
}

FBSAaaFlash FBSAaaFlash::Hurt(const FBSAaaHitConfig& Config, bool bBurn, float Mix)
{
	FBSAaaFlash F;
	F.Age = 0.f;
	F.HoldS = Config.HoldS;
	F.DecayS = FMath::Max(Config.HurtS - Config.HoldS, 0.01f);
	F.Strength = Config.CritStrength * Mix;
	F.Emission = FBSAaaHitConfig::HurtBody * Mix;
	F.Peak = F.Tail = bBurn ? Config.Burn : Config.Hurt;
	return F;
}

float FBSAaaFlash::Level(float T, float Hold, float Decay)
{
	if (T < 0.f)
	{
		return 0.f;
	}
	if (T <= Hold)
	{
		return 1.f;
	}
	const float U = (T - Hold) / FMath::Max(Decay, 0.001f);
	const float End = FMath::Pow(2.f, -10.f);
	return U >= 1.f ? 0.f : (FMath::Pow(2.f, -10.f * U) - End) / (1.f - End);
}

FLinearColor FBSAaaFlash::Color() const
{
	const float K = Now();
	return BSVfxMath::Mix(Tail, Peak, K * K);
}

void FBSAaaSquash::Hit(float Amount, float NewInS, float NewBackS)
{
	const float Current = Now();
	Top = FMath::Clamp(FMath::Max(Current, Amount), 0.f, Max);
	From = Current;
	InS = FMath::Max(NewInS, 0.001f);
	BackS = FMath::Max(NewBackS, 0.001f);
	Age = 0.f;
}

float FBSAaaSquash::Now() const
{
	if (!IsAlive())
	{
		return 0.f;
	}
	if (Age < InS)
	{
		return FMath::Lerp(From, Top, FMath::Sin(Age / InS * PI * 0.5f));
	}
	const float U = (Age - InS) / BackS;
	return Top * (1.f - U) * (1.f - U);
}

FVector FBSAaaSquash::ScaleFor(float Amount)
{
	const float A = FMath::Clamp(Amount, 0.f, Max);
	const float Wide = 1.f / FMath::Sqrt(1.f - A);
	return FVector(Wide, Wide, 1.f - A);
}

FVector FBSAaaSquash::HeroScale(const FVector& Start, float AgeS)
{
	const float U = FMath::Clamp(AgeS / HeroBackS, 0.f, 1.f) - 1.f;
	constexpr float Over = 1.70158f;
	const float K = U * U * ((Over + 1.f) * U + Over) + 1.f;
	return FVector(1, 1, 1) * static_cast<double>(K) + Start * static_cast<double>(1.f - K);
}
