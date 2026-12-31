// Règles pures d'une partie : portage de src/gameplay/match/match_math.gd, boss_rules.gd et wave_manager.gd (boss).

#include "Match/BSMatchRules.h"

#include "Hero/Common/BSFlatJson.h"
#include "Progression/BSGameRng.h"
#include "Progression/BSProgressionNum.h"

#include <limits>

namespace
{
	constexpr double MatchFar = std::numeric_limits<double>::max();

	double MatchMinDist(const FVector2D& P, const TArray<FVector2D>& Points)
	{
		double Best = MatchFar;
		for (const FVector2D& Q : Points)
		{
			Best = FMath::Min(Best, (P - Q).Size());
		}
		return Best;
	}

	/** Égalité à une marge relative près (is_equal_approx de Godot). */
	bool MatchSame(double A, double B)
	{
		return A == B || FMath::Abs(A - B) < FMath::Max(1.0e-5 * FMath::Abs(A), 1.0e-5);
	}

	/** Lit un texte obligatoire. */
	FString MatchRuleText(const FBSFlatJson& Json, const FString& Key, TArray<FString>& Errors)
	{
		FString Out;
		if (!Json.Text(Key, Out))
		{
			Errors.Add(FString(TEXT("arena_waves.json > ")) + Key);
		}
		return Out;
	}
}

bool FBSMatchConfig::Load(const FBSFlatJson& ArenaWaves, const FString& ModeId, const FString& DifficultyId, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	*this = FBSMatchConfig();
	const FBSFlatReader R(ArenaWaves, TEXT("arena_waves.json"), OutErrors);

	Mode.Id = ModeId.IsEmpty() ? MatchRuleText(ArenaWaves, TEXT("default_mode"), OutErrors) : ModeId;
	Difficulty = DifficultyId.IsEmpty() ? MatchRuleText(ArenaWaves, TEXT("default_difficulty"), OutErrors) : DifficultyId;
	const FString ModeKey = FString(TEXT("modes.")) + Mode.Id;
	const FString DiffKey = FString(TEXT("difficulties.")) + Difficulty;
	if (!ArenaWaves.HasObject(ModeKey))
	{
		OutErrors.Add(FString(TEXT("arena_waves.json > ")) + ModeKey);
	}
	if (!ArenaWaves.HasObject(DiffKey))
	{
		OutErrors.Add(FString(TEXT("arena_waves.json > ")) + DiffKey);
	}
	if (OutErrors.Num() > ErrorsBefore)
	{
		return false;
	}
	auto M = [&ModeKey](const TCHAR* Field) { return FBSFlatJson::Key(ModeKey, FString(Field)); };
	Mode.Label = ArenaWaves.TextOr(M(TEXT("label")), Mode.Id);
	Mode.FinalWave = R.Int(M(TEXT("final_wave")));
	Mode.FinalBoss = MatchRuleText(ArenaWaves, M(TEXT("final_boss")), OutErrors);
	Mode.MidBossPool = ArenaWaves.Texts(M(TEXT("mid_boss_pool")));
	Mode.MidBossHealth = ArenaWaves.Numbers(M(TEXT("mid_boss_health")));
	Mode.MidBossDamageMult = ArenaWaves.Numbers(M(TEXT("mid_boss_damage_mult")));
	Mode.FinalBossPool = ArenaWaves.Texts(M(TEXT("final_boss_pool")));
	TArray<FString> Everyone = Mode.FinalBossPool;
	for (const FString& Id : Mode.MidBossPool)
	{
		if (!Everyone.Contains(Id)) { Everyone.Add(Id); }
	}
	// Un boss choisi au menu peut être hors du tirage du mode : ses valeurs à lui se lisent quand même
	for (const FString& Id : ArenaWaves.Texts(TEXT("modes.complete.final_boss_pool")))
	{
		if (!Everyone.Contains(Id)) { Everyone.Add(Id); }
	}
	for (const FString& Id : Everyone)
	{
		const auto Own = [&](const TCHAR* Field, TMap<FString, float>& Into)
		{
			const float Value = R.Opt(FBSFlatJson::Key(M(Field), Id), 0.f);
			if (Value > 0.f) { Into.Add(Id, Value); }
		};
		Own(TEXT("final_boss_health"), Mode.FinalBossHealth);
		Own(TEXT("final_boss_damage_mult"), Mode.FinalBossDamageMult);
		Own(TEXT("mid_boss_health_share"), Mode.MidBossHealthShare);
		const float Cap = R.Opt(FBSFlatJson::Key(DiffKey + TEXT(".boss_stagger_cap"), Id), 0.f);
		if (Cap > 0.f) { BossStaggerCap.Add(Id, Cap); }
	}
	Mode.EnrageStart = R.Opt(M(TEXT("enrage_start")), 0.f);
	// Un mode qui a une rage doit en donner la pente et le plafond
	Mode.EnragePerMinute = Mode.EnrageStart > 0.f ? R.Num(M(TEXT("enrage_per_minute"))) : 0.f;
	Mode.EnrageMax = Mode.EnrageStart > 0.f ? R.Num(M(TEXT("enrage_max"))) : 1.f;
	Mode.HardCap = R.Opt(M(TEXT("hard_cap")), 0.f);
	Mode.WaveMinutes = R.Opt(M(TEXT("wave_minutes")), 0.f);
	Mode.RageAfterFinal = R.Opt(M(TEXT("rage_after_final")), 0.f);

	SoloRespawns = R.Int(DiffKey + TEXT(".respawns"));
	BossHealthMult = R.Opt(DiffKey + TEXT(".boss_health_mult"), 1.f);
	BossDamageMult = R.Opt(DiffKey + TEXT(".boss_damage_mult"), 1.f);
	BossPatienceMult = R.Opt(DiffKey + TEXT(".boss_patience_mult"), 1.f);
	BossRiposteCooldownMult = R.Opt(DiffKey + TEXT(".boss_riposte_cooldown_mult"), 1.f);
	BossRecoverMult = R.Opt(DiffKey + TEXT(".boss_recover_mult"), 1.f);
	BossHitCap = R.Opt(DiffKey + TEXT(".boss_hit_cap"), 0.f);
	bBossChains = R.OptBool(DiffKey + TEXT(".boss_chains"), false);
	RespawnDelay = R.Num(TEXT("respawn_delay"));
	RespawnInvulnerability = R.Num(TEXT("respawn_invulnerability"));
	CoopBase = R.Num(TEXT("coop_respawn.base"));
	CoopPerMinute = R.Num(TEXT("coop_respawn.per_minute"));
	CoopMax = R.Num(TEXT("coop_respawn.max"));
	CoopDifficultyMult = R.Opt(FString(TEXT("coop_respawn.difficulty_mult.")) + Difficulty, 1.f);
	bCoopAutoRespawn = R.OptBool(FString(TEXT("coop_respawn.auto_respawn.")) + Difficulty, true);
	Revive.Time = R.Num(TEXT("revive.time"));
	Revive.TimeGrowth = R.Num(TEXT("revive.time_growth"));
	Revive.TimeMax = R.Num(TEXT("revive.time_max"));
	Revive.Radius = R.Num(TEXT("revive.radius"));
	Revive.Health = R.Num(TEXT("revive.health"));
	Revive.Invuln = R.Num(TEXT("revive.invuln"));
	Revive.HitPause = R.Num(TEXT("revive.hit_pause"));
	Revive.PhaseLock = R.Num(TEXT("revive.phase_lock"));
	ArenaHalfSize = R.Num(TEXT("arena_half_size"));
	BossArenaEdge = ArenaHalfSize + 3.f;
	ArenaRadius = R.Opt(TEXT("arena_radius"), 0.f);
	return OutErrors.Num() == ErrorsBefore;
}

namespace BSMatchRules
{
	int32 ToTicks(float Seconds)
	{
		return FMath::Max(FMath::RoundToInt(Seconds * static_cast<float>(TicksPerSecond)), 0);
	}

	int32 AdvanceRespawn(int32 RemainingTicks, bool bOfferOpen)
	{
		return bOfferOpen ? RemainingTicks : FMath::Max(RemainingTicks - 1, 0);
	}

	float CoopRespawnSeconds(float TMinutes, const FBSMatchConfig& Cfg)
	{
		if (!Cfg.bCoopAutoRespawn)
		{
			return -1.f;
		}
		return FMath::Min(Cfg.CoopBase + Cfg.CoopPerMinute * FMath::Max(TMinutes, 0.f), Cfg.CoopMax) * Cfg.CoopDifficultyMult;
	}

	int32 NextStreak(int32 Streak, double LastKill, double Now)
	{
		return Streak > 0 && !StreakExpired(LastKill, Now) ? Streak + 1 : 1;
	}

	bool StreakExpired(double LastKill, double Now)
	{
		return Now - LastKill > static_cast<double>(StreakGap);
	}

	float StreakDamageBonus(int32 Streak)
	{
		return FMath::Min(static_cast<float>(FMath::Max(Streak, 0) / 10) * 0.01f, 0.1f);
	}

	double ProgressMinutes(double PaceClock, int32 Wave, const FBSMatchModeRules& Mode)
	{
		return FMath::Max(PaceClock / 60.0, static_cast<double>(FMath::Max(Wave - 1, 0)) * static_cast<double>(Mode.WaveMinutes));
	}

	float EnrageMultiplier(double PaceClock, const FBSMatchModeRules& Mode, double FinalFrom)
	{
		const double From = Mode.RageAfterFinal > 0.f && FinalFrom >= 0.0 ? FinalFrom + static_cast<double>(Mode.RageAfterFinal) : static_cast<double>(Mode.EnrageStart);
		if (Mode.EnrageStart <= 0.f || PaceClock < From)
		{
			return 1.f;
		}
		const float Minutes = static_cast<float>((PaceClock - From) / 60.0);
		return FMath::Min(1.f + Mode.EnragePerMinute * Minutes, Mode.EnrageMax);
	}

	EBSMatchOutcome ResolveTick(bool bFinalBossDead, bool bDefeatCondition)
	{
		if (bFinalBossDead)
		{
			return EBSMatchOutcome::Victory;
		}
		return bDefeatCondition ? EBSMatchOutcome::Defeat : EBSMatchOutcome::None;
	}

	TArray<FVector2D> RespawnCandidates(const FBSMatchConfig& Cfg)
	{
		// Marge de 3 m au bord : même grille que match_server.gd > safe_point
		constexpr double Margin = 3.0;
		const double H = static_cast<double>(Cfg.ArenaHalfSize) - Margin;
		const double Steps[] = {-H, -H / 2.0, 0.0, H / 2.0, H};
		TArray<FVector2D> Out;
		for (const double X : Steps)
		{
			for (const double Z : Steps)
			{
				const FVector2D P(X, Z);
				if (Cfg.ArenaRadius <= 0.f || P.Size() <= static_cast<double>(Cfg.ArenaRadius) - Margin)
				{
					Out.Add(P);
				}
			}
		}
		return Out;
	}

	int32 ChooseSafePoint(const TArray<FVector2D>& Candidates, const TArray<FVector2D>& Enemies,
		const TArray<FVector2D>& Hazards, const TArray<FVector2D>& Allies)
	{
		int32 Best = -1;
		double BestScore = MatchFar;
		for (int32 i = 0; i < Candidates.Num(); ++i)
		{
			const FVector2D& P = Candidates[i];
			if (MatchMinDist(P, Enemies) < static_cast<double>(SafeEnemyDist) || MatchMinDist(P, Hazards) < static_cast<double>(SafeHazardDist))
			{
				continue;
			}
			// Les candidats sont lus dans l'ordre : à égalité, le premier reste
			const double Score = Allies.IsEmpty() ? P.Size() : MatchMinDist(P, Allies);
			if (Best < 0 || (Score < BestScore && !MatchSame(Score, BestScore)))
			{
				BestScore = Score;
				Best = i;
			}
		}
		if (Best >= 0)
		{
			return Best;
		}
		double Farthest = -1.0;
		for (int32 i = 0; i < Candidates.Num(); ++i)
		{
			const double D = MatchMinDist(Candidates[i], Enemies);
			if (Best < 0 || (D > Farthest && !MatchSame(D, Farthest)))
			{
				Farthest = D;
				Best = i;
			}
		}
		return Best;
	}

	FString PickMidBoss(const TArray<FString>& Pool, const TArray<FString>& Used, FBSGameRng& Rng)
	{
		TArray<FString> Fresh;
		for (const FString& Id : Pool)
		{
			if (!Used.Contains(Id))
			{
				Fresh.Add(Id);
			}
		}
		if (Fresh.IsEmpty())
		{
			Fresh = Pool;
		}
		if (Fresh.IsEmpty())
		{
			return FString();
		}
		// L'ordre des données ne change pas le tirage
		Fresh.Sort([](const FString& A, const FString& B) { return BSProgressionNum::Less(A, B); });
		return Fresh[Rng.PickIndex(Fresh.Num())];
	}

	FBSMidBossPick MidBossSlot(int32 Index, const FBSMatchModeRules& Mode, const TArray<FString>& Used, FBSGameRng& Rng)
	{
		FBSMidBossPick Out;
		Out.Id = PickMidBoss(Mode.MidBossPool, Used, Rng);
		if (Mode.MidBossHealth.IsValidIndex(Index))
		{
			Out.Health = Mode.MidBossHealth[Index];
		}
		if (Mode.MidBossDamageMult.IsValidIndex(Index))
		{
			Out.DamageMult = Mode.MidBossDamageMult[Index];
		}
		const float* Share = Mode.MidBossHealthShare.Find(Out.Id);
		Out.Health *= Share ? *Share : 1.f;
		return Out;
	}

	FString FinalBossFor(const FBSMatchModeRules& Mode, const TArray<FString>& FinalPool, uint64 MasterSeed)
	{
		if (Mode.FinalBoss != TEXT("random"))
		{
			return Mode.FinalBoss;
		}
		FBSGameRng Rng(FBSRngStreams::DeriveSeed(MasterSeed, TEXT("final_boss")));
		const TArray<FString>& Pool = Mode.FinalBossPool.Num() > 0 ? Mode.FinalBossPool : FinalPool;
		const int32 Index = Rng.PickIndex(Pool.Num());
		return Pool.IsValidIndex(Index) ? Pool[Index] : FString();
	}
}
