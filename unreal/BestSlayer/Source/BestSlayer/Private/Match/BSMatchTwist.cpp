#include "Match/BSMatchTwist.h"

#include "Progression/BSMutators.h"
#include "Waves/BSWaveTables.h"

FBSMatchTwist FBSMatchTwist::From(const FBSMutatorSet& Set)
{
	FBSMatchTwist Out;
	Out.Break = Set.HookProduct(TEXT("wave_break_mult"));
	Out.Budget = Set.HookProduct(TEXT("wave_budget_mult"));
	Out.Alive = Set.HookProduct(TEXT("wave_alive_mult"));
	Out.FoeHealth = Set.HookProduct(TEXT("enemy_health_mult"));
	Out.BossHealth = Set.HookProduct(TEXT("boss_tough_mult"));
	Out.Xp = Set.HookProduct(TEXT("enemy_xp_mult"));
	Out.EliteAdd = Set.HookSum(TEXT("elite_add"));
	Out.EliteFrom = FMath::RoundToInt(static_cast<float>(Set.Hook(TEXT("elite_from_wave"), 0.0)));
	Out.Gates = FMath::RoundToInt(static_cast<float>(Set.Hook(TEXT("wave_gates"), 0.0)));
	Out.GroupAdd = FMath::RoundToInt(static_cast<float>(Set.HookSum(TEXT("wave_group_add"))));
	Out.bNoLives = Set.HasHook(TEXT("no_lives"));
	const auto Whole = [&Set](const TCHAR* Name) { return FMath::RoundToInt(static_cast<float>(Set.Hook(Name, 0.0))); };
	Out.bElitePairs = Set.HasHook(TEXT("elite_pairs"));
	Out.RelayEvery = Whole(TEXT("relay_every"));
	Out.GuardStart = Whole(TEXT("boss_guard"));
	Out.GuardPhase = Whole(TEXT("boss_guard_phase"));
	Out.GuardSide = Set.Hook(TEXT("boss_guard_side_m"), Out.GuardSide);
	Out.LastWordEvery = Whole(TEXT("last_word_every"));
	Out.bEarlyLessons = Set.HasHook(TEXT("early_lessons"));
	Out.RiftChance = Set.Hook(TEXT("rift_chance"), 0.0);
	Out.RiftMax = Whole(TEXT("rift_max"));
	return Out;
}

void FBSMatchTwist::Apply(FBSWaveTables& Tables) const
{
	Tables.BreakTime *= Break;
	Tables.Rhythm.LessonBreak *= Break;
	Tables.CoopBreakBase *= Break;
	Tables.BudgetBase *= Budget;
	Tables.BudgetGrowth *= Budget;
	Tables.BudgetGrowthLate *= Budget;
	// La référence suit : un mutateur qui ajoute des ennemis ajoute aussi leur XP et leur butin
	Tables.Rhythm.PlainBase *= Budget;
	Tables.Rhythm.PlainGrowth *= Budget;
	Tables.Rhythm.PlainGrowthLate *= Budget;
	// MaxAliveCap reste : c'est la limite de l'image par seconde, pas une règle de jeu
	Tables.MaxAliveStart *= Alive;
	Tables.MaxAliveEnd *= Alive;
	Tables.EnemyHealthMult *= FoeHealth;
	Tables.EliteBase += EliteAdd;
	if (EliteFrom > 0) { Tables.EliteFromWave = FMath::Min(Tables.EliteFromWave, EliteFrom); }
	Tables.bElitePairs |= bElitePairs;
	Tables.GroupSizeMax += GroupAdd;
	if (Gates > 0)
	{
		FBSWaveGateTuning& G = Tables.Gates;
		G.Count = FMath::Min(G.Count, Gates);
		G.CountLate = FMath::Min(G.CountLate, Gates);
		G.CoopCount = FMath::Min(G.CoopCount, Gates);
		G.RiftCount = FMath::Min(G.RiftCount, Gates);
		G.RiftCountLate = FMath::Min(G.RiftCountLate, Gates);
	}
}

int32 FBSMatchTwist::KillXp(int32 Base, double& Carry, double Share) const
{
	if (Xp == 1.0 && Share == 1.0) { return Base; }
	Carry += static_cast<double>(Base) * Xp * Share;
	const int32 Out = FMath::FloorToInt(static_cast<float>(Carry + 1.0e-6));
	Carry -= static_cast<double>(Out);
	return Out;
}
