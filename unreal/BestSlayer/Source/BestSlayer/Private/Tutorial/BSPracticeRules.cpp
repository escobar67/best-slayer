#include "Tutorial/BSPracticeRules.h"

#include "Enemies/BSBestiaryLines.h"
#include "Core/BSLangue.h"

namespace BSPracticeRulesDetail
{
	static const int32 DamageSteps[] = {1, 3, 10};
	static constexpr int32 NumDamageSteps = 3;
}

bool FBSPracticeMeter::Tick(float Dt, int64 TotalDealt)
{
	Clock += Dt;
	if (Clock < 1.f)
	{
		return false;
	}
	Clock = FMath::Min(Clock - 1.f, 1.f);
	Samples.Add(TotalDealt);
	if (Samples.Num() > WindowS + 1)
	{
		Samples.RemoveAt(0);
	}
	const int32 Span = Samples.Num() - 1;
	Dps = Span > 0 ? static_cast<int32>(FMath::Max<int64>(Samples[Span] - Samples[0], 0) / Span) : 0;
	return true;
}

void FBSPracticeMeter::Reset(int64 TotalDealt)
{
	Samples.Reset();
	Samples.Add(TotalDealt);
	Clock = 0.f;
	Dps = 0;
}

FString BSPractice::Source()
{
	return FString(TEXT("practice"));
}

TArray<FString> BSPractice::FoeOrder()
{
	return {TEXT("arpenteur"), TEXT("bourdon"), TEXT("glaneur")};
}

FString BSPractice::FoeLabel(const FString& TypeId)
{
	FString Title, Rule;
	return BSBestiaryLines::Line(TypeId, Title, Rule) ? FString(BSLangue::Tr(Title)) : TypeId;
}

TArray<FString> BSPractice::BossOrder()
{
	return {TEXT("contremaitre"), TEXT("mere_crachat"), TEXT("grand_recycleur"), TEXT("astrarique")};
}

int32 BSPractice::DamageStep(int32 Current, int32 Step)
{
	using namespace BSPracticeRulesDetail;
	for (int32 I = 0; I < NumDamageSteps; ++I)
	{
		if (DamageSteps[I] == Current)
		{
			return DamageSteps[(I + (Step < 0 ? NumDamageSteps - 1 : 1)) % NumDamageSteps];
		}
	}
	return DamageSteps[0];
}

TArray<FBSPracticeMod> BSPractice::Modifiers(const FBSPracticeCheats& Cheats)
{
	TArray<FBSPracticeMod> Out;
	if (Cheats.DamageMult != 1)
	{
		const float Mult = static_cast<float>(Cheats.DamageMult);
		Out.Add(FBSPracticeMod{TEXT("damage_mult"), Mult});
		Out.Add(FBSPracticeMod{TEXT("skill_damage_mult"), Mult});
	}
	if (Cheats.bFastCooldowns)
	{
		Out.Add(FBSPracticeMod{TEXT("skill_cooldown_mult"), FastCooldownMult});
		Out.Add(FBSPracticeMod{TEXT("dash_cooldown_mult"), FastCooldownMult});
		Out.Add(FBSPracticeMod{TEXT("attack_cooldown_mult"), FastCooldownMult});
	}
	return Out;
}

int32 BSPractice::XpToNextLevel(int32 Xp, int32 Needed)
{
	return FMath::Max(Needed - Xp, 1);
}

float BSPractice::BossEdge(const FBSFlatJson& Maps, const FBSFlatJson& Waves, const FString& MapId, float HalfSizeM)
{
	const FString Key(TEXT("boss_arena_edge"));
	const FString OfMap = FBSFlatJson::Key(FBSFlatJson::Key(FBSFlatJson::Key(FString(TEXT("maps")), MapId), FString(TEXT("arena_overrides"))), Key);
	return Maps.NumberOr(OfMap, Waves.NumberOr(Key, HalfSizeM + 3.f));
}

void BSPractice::KeepOnGround(float GroundHalfM, float& HalfSizeM, float& BossEdgeM)
{
	if (GroundHalfM > 0.f)
	{
		HalfSizeM = FMath::Min(HalfSizeM, GroundHalfM);
		BossEdgeM = FMath::Min(BossEdgeM, GroundHalfM);
	}
}

float BSPractice::SpawnEdge(float BossEdgeM, float HalfSizeM)
{
	return FMath::Max(FMath::Min(BossEdgeM, HalfSizeM) - SpawnMarginM, 0.f);
}

bool BSPractice::Available(bool bShipping)
{
	return !bShipping;
}

FVector2D BSPractice::AddPoint(const FVector2D& Wanted, const FVector2D& Hero, float ClearM, float EdgeM)
{
	const double Edge = static_cast<double>(EdgeM);
	const double Clear = static_cast<double>(ClearM);
	const auto Inside = [Edge](const FVector2D& At) { return FVector2D(FMath::Clamp(At.X, -Edge, Edge), FMath::Clamp(At.Y, -Edge, Edge)); };
	const FVector2D Kept = Inside(Wanted);
	const FVector2D Away = Kept - Hero;
	if (Away.Size() >= Clear)
	{
		return Kept;
	}
	const FVector2D Way = Away.Size() > 0.1 ? Away * (1.0 / Away.Size()) : FVector2D(1.0, 0.0);
	// Du même côté, puis en face, puis vers le centre : la première place que le mur ne ramène pas sur le héros
	const FVector2D ToMiddle = Hero.Size() > 0.1 ? Hero * (-1.0 / Hero.Size()) : FVector2D(0.0, 1.0);
	for (const FVector2D& Dir : {Way, Way * -1.0, ToMiddle})
	{
		const FVector2D At = Inside(Hero - Dir * -Clear);
		if ((At - Hero).Size() >= Clear - 0.01)
		{
			return At;
		}
	}
	return Inside(Hero - ToMiddle * -Clear);
}
