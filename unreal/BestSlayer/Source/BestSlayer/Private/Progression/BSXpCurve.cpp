#include "Progression/BSXpCurve.h"

#include "Hero/Common/BSFlatJson.h"
#include "Progression/BSProgressionNum.h"

bool FBSXpCurve::Load(const FBSFlatJson& Progression, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	const FBSFlatReader R(Progression, TEXT("progression.json"), OutErrors);
	XpBase = R.Int(TEXT("xp_base"));
	XpGrowth = R.Int(TEXT("xp_growth"));
	XpLateGrowth = R.OptInt(TEXT("xp_late_growth"), 0);
	XpKnee = R.OptInt(TEXT("xp_knee"), 5);
	MaxLevel = R.OptInt(TEXT("max_level"), 30);
	TierMinutes = Progression.Numbers(TEXT("xp_tier_minutes"));
	TierValues = Progression.Numbers(TEXT("xp_tier_values"));
	LevelBonusHealth = R.Opt(TEXT("level_bonus_health"), LevelBonusHealth);
	LevelBonusDamageAdd = R.Opt(TEXT("level_bonus_damage_add"), LevelBonusDamageAdd);
	ShareDistanceM = R.Opt(TEXT("xp_share_distance"), ShareDistanceM);
	ShareFraction = R.Opt(TEXT("xp_share_fraction"), ShareFraction);
	DownedShare = R.Opt(TEXT("xp_downed_share"), DownedShare);
	PickupRadiusM = R.Opt(TEXT("pickup_radius"), PickupRadiusM);
	GemMagnetAccel = R.Opt(TEXT("gem_magnet_accel"), GemMagnetAccel);
	GemMagnetMaxSpeed = R.Opt(TEXT("gem_magnet_max_speed"), GemMagnetMaxSpeed);
	if (OutErrors.Num() == Before && (XpBase <= 0 || XpGrowth < 0 || XpLateGrowth < 0))
	{
		// Un coût nul donnerait tous les niveaux d'un coup
		OutErrors.Add(TEXT("progression.json > xp_base : doit être positif (et xp_growth, xp_late_growth ≥ 0)"));
	}
	return OutErrors.Num() == Before;
}

int32 FBSXpCurve::Cost(int32 Level) const
{
	return XpBase + XpGrowth * (Level - 1) + XpLateGrowth * FMath::Max(0, Level - XpKnee);
}

int32 FBSXpCurve::Cumulative(int32 Level) const
{
	int32 Total = 0;
	for (int32 L = 1; L <= Level; ++L) { Total += Cost(L); }
	return Total;
}

float FBSXpCurve::ValueTier(float Minutes) const
{
	float Tier = 1.f;
	for (int32 i = 0; i < TierMinutes.Num(); ++i)
	{
		if (Minutes >= TierMinutes[i]) { Tier = TierValues.IsValidIndex(i) ? TierValues[i] : static_cast<float>(i + 1); }
	}
	return Tier;
}

FBSXpGain FBSXpCurve::Add(int32 Level, int32 Xp, int32 Amount) const
{
	FBSXpGain G;
	G.Level = Level;
	G.Xp = Xp + FMath::Max(Amount, 0);
	while (G.Level < MaxLevel && G.Xp >= Cost(G.Level))
	{
		G.Xp -= Cost(G.Level);
		++G.Level;
		++G.LevelsGained;
	}
	if (G.Level >= MaxLevel) { G.Xp = 0; }
	return G;
}

TArray<int32> FBSXpCurve::Shares(int32 Picker, const TArray<FBSXpReceiver>& Heroes, int32 Value) const
{
	TArray<int32> Out;
	for (int32 i = 0; i < Heroes.Num(); ++i) { Out.Add(0); }
	if (!Heroes.IsValidIndex(Picker) || Value <= 0)
	{
		return Out;
	}
	const double Reach = static_cast<double>(ShareDistanceM) * 100.0;
	const int32 Part = BSProgressionNum::Round(static_cast<double>(Value) * static_cast<double>(FMath::Clamp(ShareFraction, 0.f, 1.f)));
	for (int32 i = 0; i < Heroes.Num(); ++i)
	{
		if (i == Picker)
		{
			Out[i] = Value;
			continue;
		}
		if (!Heroes[i].bAlive)
		{
			// À terre il ne peut pas se rapprocher : la distance ne compte pas
			Out[i] = BSProgressionNum::Round(static_cast<double>(Value) * static_cast<double>(FMath::Clamp(DownedShare, 0.f, 1.f)));
			continue;
		}
		const double Dx = Heroes[i].At.X - Heroes[Picker].At.X;
		const double Dy = Heroes[i].At.Y - Heroes[Picker].At.Y;
		if (Dx * Dx + Dy * Dy <= Reach * Reach) { Out[i] = Part; }
	}
	return Out;
}
