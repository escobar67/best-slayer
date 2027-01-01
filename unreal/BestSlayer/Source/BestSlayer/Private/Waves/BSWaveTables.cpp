#include "Waves/BSWaveTables.h"

#include "Progression/BSGameRng.h"
#include "Progression/BSProgressionNum.h"

namespace
{
	/** Lecture d'une clé de premier niveau de arena_waves.json, ou de sa version propre à la carte (bloc remplacé en entier). */
	struct FBSWaveSource
	{
		const FBSFlatJson& WavesJson;
		const FBSFlatJson& MapsJson;
		FString Overrides;

		bool IsOverridden(const FString& Top) const
		{
			if (Overrides.IsEmpty())
			{
				return false;
			}
			const FString K = FBSFlatJson::Key(Overrides, Top);
			return MapsJson.Has(K) || MapsJson.HasObject(K);
		}
		const FBSFlatJson& Json(const FString& Top) const { return IsOverridden(Top) ? MapsJson : WavesJson; }
		FString Path(const FString& Top) const { return IsOverridden(Top) ? FBSFlatJson::Key(Overrides, Top) : Top; }
		FString Path(const FString& Top, const FString& Field) const { return FBSFlatJson::Key(Path(Top), Field); }

		double Num(const FString& Top, double Default) const { return Read(Json(Top), Path(Top), Default); }
		int32 Int(const FString& Top, int32 Default) const { return static_cast<int32>(Num(Top, Default)); }
		double Num(const FString& Top, const FString& Field, double Default) const { return Read(Json(Top), Path(Top, Field), Default); }
		int32 Int(const FString& Top, const FString& Field, int32 Default) const { return static_cast<int32>(Num(Top, Field, Default)); }
		bool Bool(const FString& Top, const FString& Field, bool bDefault) const { return Json(Top).BoolOr(Path(Top, Field), bDefault); }

		/** Réglage multiplié par la difficulté : seulement s'il est écrit, et pas s'il vient de la carte (posée après). */
		double Scaled(const FString& Top, double Default, double Mult) const
		{
			const bool bScale = WavesJson.Has(Top) && !IsOverridden(Top);
			return Num(Top, Default) * (bScale ? Mult : 1.0);
		}

		static double Read(const FBSFlatJson& J, const FString& Key, double Default)
		{
			float V = 0.f;
			return J.Number(Key, V) ? BSProgressionNum::Exact(V) : Default;
		}
	};

	TArray<FBSWaveValue> ReadWaveValues(const FBSFlatJson& J, const FString& Prefix)
	{
		TArray<FBSWaveValue> Out;
		for (const FString& Id : FBSWaveTables::ChildIds(J, Prefix))
		{
			FBSWaveValue V;
			V.Id = Id;
			V.Value = FBSWaveSource::Read(J, FBSFlatJson::Key(Prefix, Id), 0.0);
			Out.Add(V);
		}
		return Out;
	}

	TArray<FVector2D> ReadWavePoints(const FBSFlatJson& J, const FString& Prefix)
	{
		TArray<FVector2D> Out;
		const int32 N = J.ArrayNum(Prefix);
		for (int32 i = 0; i < N; ++i)
		{
			const FString K = FBSFlatJson::Key(Prefix, i);
			if (J.Has(FBSFlatJson::Key(K, 0)) && J.Has(FBSFlatJson::Key(K, 1)))
			{
				Out.Add(FVector2D(FBSWaveSource::Read(J, FBSFlatJson::Key(K, 0), 0.0), FBSWaveSource::Read(J, FBSFlatJson::Key(K, 1), 0.0)));
			}
		}
		return Out;
	}

	/** Vague jamais atteinte : ce type ne vient pas dans cette partie. */
	constexpr int32 NeverWave = 100000;

	/**
	 * type_unlock_shuffle : les vagues d'ouverture de ces types s'échangent entre eux selon la graine de la partie. Rien n'est
	 * pris aux flux des vagues : la même graine, partie reprise comprise, donne le même ordre.
	 * modes.<mode>.newcomer_waves : leurs vagues dans ce mode ; s'il y en a moins que de types, les derniers ne viennent pas.
	 */
	void ShuffleWaveNewcomers(const FBSWaveSource& Src, uint64 Seed, FBSWaveTables& Out)
	{
		const FString Key = TEXT("type_unlock_shuffle");
		TArray<int32> Rows;
		for (const FString& Id : Src.Json(Key).Texts(Src.Path(Key)))
		{
			for (int32 Row = 0; Row < Out.TypeUnlock.Num(); ++Row)
			{
				if (Out.TypeUnlock[Row].Id == Id)
				{
					Out.Newcomers.Add(Id);
					Rows.Add(Row);
				}
			}
		}
		const FString Own = FBSFlatJson::Key(FBSFlatJson::Key(TEXT("modes"), Out.Mode.Id), TEXT("newcomer_waves"));
		const int32 Given = Src.WavesJson.ArrayNum(Own);
		if (Given > 0)
		{
			Rows.Sort([&Out](int32 A, int32 B) { return Out.TypeUnlock[A].Value < Out.TypeUnlock[B].Value; });
			for (int32 i = 0; i < Rows.Num(); ++i)
			{
				Out.TypeUnlock[Rows[i]].Value = i < Given ? FMath::Max(Src.WavesJson.IntOr(FBSFlatJson::Key(Own, i), 1), 1) : NeverWave;
			}
		}
		uint64 Draw = Seed != 0 ? FBSRngStreams::DeriveSeed(Seed, TEXT("bestiaire")) : 0;
		for (int32 i = Rows.Num() - 1; i > 0 && Draw != 0; --i)
		{
			const int32 Other = static_cast<int32>(Draw % static_cast<uint64>(i + 1));
			Draw /= static_cast<uint64>(i + 1);
			const double Kept = Out.TypeUnlock[Rows[i]].Value;
			Out.TypeUnlock[Rows[i]].Value = Out.TypeUnlock[Rows[Other]].Value;
			Out.TypeUnlock[Rows[Other]].Value = Kept;
		}
	}

	TArray<FBSWavePortalStep> ReadPortalSteps(const FBSFlatJson& J, const FString& Prefix)
	{
		TArray<FBSWavePortalStep> Out;
		const int32 N = J.ArrayNum(Prefix);
		for (int32 i = 0; i < N; ++i)
		{
			const FString K = FBSFlatJson::Key(Prefix, i);
			FBSWavePortalStep S;
			S.FromWave = J.IntOr(FBSFlatJson::Key(K, TEXT("from_wave")), 1);
			S.ActiveMin = J.IntOr(FBSFlatJson::Key(K, TEXT("active_min")), -1);
			S.ActiveMax = J.IntOr(FBSFlatJson::Key(K, TEXT("active_max")), -1);
			S.MaxVisible = J.IntOr(FBSFlatJson::Key(K, TEXT("max_visible")), -1);
			Out.Add(S);
		}
		return Out;
	}

	void ReadWaveGates(const FBSWaveSource& Src, FBSWaveTables& Out)
	{
		const FString G = TEXT("gates");
		FBSWaveGateTuning& T = Out.Gates;
		T.bEnabled = Src.Bool(G, TEXT("enabled"), false);
		T.Count = Src.Int(G, TEXT("count"), 1);
		T.LateFromWave = Src.Int(G, TEXT("late_from_wave"), 999);
		T.CountLate = Src.Int(G, TEXT("count_late"), T.Count);
		T.CoopCount = Src.Int(G, TEXT("coop_count"), 0);
		T.RiftCount = Src.Int(G, TEXT("rift_count"), -1);
		T.RiftCountLate = Src.Int(G, TEXT("rift_count_late"), -1);
		T.RiftLateFromWave = Src.Int(G, TEXT("rift_late_from_wave"), 999);
		T.MaxCount = Src.Int(G, TEXT("max_count"), 4);
		T.MinSeparation = Src.Num(G, TEXT("min_separation"), 0.0);
		T.MaxGapDeg = Src.Num(G, TEXT("max_gap_deg"), 360.0);
		T.PickAttempts = Src.Int(G, TEXT("pick_attempts"), 1);
		T.PickHeroClearance = Src.Num(G, TEXT("pick_hero_clearance"), 0.0);
		T.Spread = Src.Num(G, TEXT("spread"), 3.0);
		T.Attempts = Src.Int(G, TEXT("attempts"), 10);
	}

	/** `modes.<id>.rhythm` : remplace les clés de vague de ce mode. Ce que la carte écrit elle-même reste à elle. */
	void ReadWaveRhythm(const FBSWaveSource& Src, double BudgetMult, double AliveMult, FBSWaveTables& Out)
	{
		const FString Root = FBSFlatJson::Key(FBSFlatJson::Key(TEXT("modes"), Out.Mode.Id), TEXT("rhythm"));
		FBSWaveRhythm& R = Out.Rhythm;
		R.PlainBase = Out.BudgetBase;
		R.PlainGrowth = Out.BudgetGrowth;
		R.PlainGrowthLate = Out.BudgetGrowthLate;
		const FBSFlatJson& J = Src.WavesJson;
		if (!J.HasObject(Root)) { return; }
		const auto Own = [&](const TCHAR* Name, double Now, double Mult = 1.0)
		{
			const FString K = FBSFlatJson::Key(Root, Name);
			return J.Has(K) && !Src.IsOverridden(Name) ? FBSWaveSource::Read(J, K, 0.0) * Mult : Now;
		};
		Out.BudgetBase = Own(TEXT("budget_base"), Out.BudgetBase, BudgetMult);
		Out.BudgetGrowth = Own(TEXT("budget_growth"), Out.BudgetGrowth, BudgetMult);
		Out.BudgetGrowthLate = Own(TEXT("budget_growth_late"), Out.BudgetGrowthLate, BudgetMult);
		Out.MaxAliveStart = Own(TEXT("max_alive_start"), Out.MaxAliveStart, AliveMult);
		Out.MaxAliveEnd = Own(TEXT("max_alive_end"), Out.MaxAliveEnd, AliveMult);
		Out.MaxAliveRampMinutes = Own(TEXT("max_alive_ramp_minutes"), Out.MaxAliveRampMinutes);
		Out.BreakTime = Own(TEXT("break_time"), Out.BreakTime);
		Out.CoopBreakBase = Own(TEXT("coop_break_base"), Out.CoopBreakBase);
		Out.EliteTailShare = Own(TEXT("elite_tail_share"), Out.EliteTailShare);
		R.HealthPower = Own(TEXT("health_power"), 0.0);
		R.DamagePower = Own(TEXT("damage_power"), 0.0);
		R.EliteHealth = Own(TEXT("elite_health"), 1.0);
		R.RefillBelow = Own(TEXT("refill_below"), 0.0);
		R.RefillInterval = Own(TEXT("refill_interval"), Out.GroupInterval);
		R.TailCount = static_cast<int32>(Own(TEXT("tail_count"), 0.0));
		R.TailSeconds = Own(TEXT("tail_seconds"), 0.0);
		R.LessonBreak = Own(TEXT("lesson_break"), 0.0);
		R.ForgeGrace = Own(TEXT("forge_grace"), 0.0);
	}

	void ReadWavePortals(const FBSWaveSource& Src, FBSWaveTables& Out)
	{
		const FString R = TEXT("rotating_gates");
		const FBSFlatJson& J = Src.Json(R);
		FBSWavePortalTuning& T = Out.Portals;
		T.bEnabled = Src.Bool(R, TEXT("enabled"), false);
		T.ActiveMin = Src.Int(R, TEXT("active_min"), 2);
		T.ActiveMax = Src.Int(R, TEXT("active_max"), 3);
		T.MaxVisible = Src.Int(R, TEXT("max_visible"), 3);
		T.MaxCount = Src.Int(R, TEXT("max_count"), Out.Gates.MaxCount);
		T.EndlessMaxCount = Src.Int(R, TEXT("endless_max_count"), T.MaxCount);
		T.GroupsPerGate = Src.Int(R, TEXT("groups_per_gate"), 3);
		T.WarnTime = Src.Num(R, TEXT("warn_time"), 1.0);
		T.CloseTime = Src.Num(R, TEXT("close_time"), 0.5);
		T.MaxLife = Src.Num(R, TEXT("max_life"), 14.0);
		T.MaxLifeJitter = Src.Num(R, TEXT("max_life_jitter"), 0.0);
		T.HeroMinDistance = Src.Num(R, TEXT("hero_min_distance"), 7.0);
		T.HeroWaitDistance = Src.Num(R, TEXT("hero_wait_distance"), 7.0);
		T.BlockedCloseTime = Src.Num(R, TEXT("blocked_close_time"), 4.0);
		T.StallFallbackTime = Src.Num(R, TEXT("stall_fallback_time"), 6.0);
		T.MinSeparation = Src.Num(R, TEXT("min_separation"), 0.0);
		T.ByWave = ReadPortalSteps(J, Src.Path(R, TEXT("by_wave")));
		T.EndlessByWave = ReadPortalSteps(J, Src.Path(R, TEXT("endless_by_wave")));
		T.EndlessPoints = ReadWavePoints(J, Src.Path(R, TEXT("endless_gate_points")));
	}

	FBSWaveSpecial ReadWaveSpecial(const FBSFlatJson& J, const FString& Prefix, const FString& Id)
	{
		FBSWaveSpecial S;
		S.Id = Id;
		S.Label = J.TextOr(FBSFlatJson::Key(Prefix, TEXT("label")), TEXT(""));
		S.Sub = J.TextOr(FBSFlatJson::Key(Prefix, TEXT("sub")), TEXT(""));
		S.Requires = J.TextOr(FBSFlatJson::Key(Prefix, TEXT("requires")), TEXT(""));
		S.MinWave = J.IntOr(FBSFlatJson::Key(Prefix, TEXT("min_wave")), 0);
		S.BudgetMult = FBSWaveSource::Read(J, FBSFlatJson::Key(Prefix, TEXT("budget_mult")), 1.0);
		S.AliveMult = FBSWaveSource::Read(J, FBSFlatJson::Key(Prefix, TEXT("alive_mult")), 1.0);
		S.ExtraElites = J.IntOr(FBSFlatJson::Key(Prefix, TEXT("extra_elites")), 0);
		S.bElitesFirst = J.BoolOr(FBSFlatJson::Key(Prefix, TEXT("elites_first")), false);
		const FString TypesKey = FBSFlatJson::Key(Prefix, TEXT("types"));
		S.bHasTypes = J.HasObject(TypesKey);
		S.Types = ReadWaveValues(J, TypesKey);
		const FString ShareKey = FBSFlatJson::Key(Prefix, TEXT("share"));
		S.bHasShare = J.HasObject(ShareKey);
		S.Share = ReadWaveValues(J, ShareKey);
		return S;
	}

	bool ReadWaveMode(const FBSFlatJson& J, const FString& Wanted, FBSWaveMode& Out)
	{
		Out.Id = Wanted;
		if (Wanted.IsEmpty() || !J.HasObject(FBSFlatJson::Key(TEXT("modes"), Wanted)))
		{
			Out.Id = J.TextOr(TEXT("default_mode"), TEXT("complete"));
		}
		const FString M0 = FBSFlatJson::Key(TEXT("modes"), Out.Id);
		if (!J.HasObject(M0))
		{
			return false;
		}
		Out.FinalWave = J.IntOr(FBSFlatJson::Key(M0, TEXT("final_wave")), 8);
		Out.FinalBossDeadline = FBSWaveSource::Read(J, FBSFlatJson::Key(M0, TEXT("final_boss_deadline")), 0.0);
		Out.bEndless = J.BoolOr(FBSFlatJson::Key(M0, TEXT("endless")), false);
		for (const float V : J.Numbers(FBSFlatJson::Key(M0, TEXT("mid_boss_times"))))
		{
			Out.MidBossTimes.Add(BSProgressionNum::Exact(V));
		}
		for (const float V : J.Numbers(FBSFlatJson::Key(M0, TEXT("mid_boss_after_waves"))))
		{
			Out.MidBossAfterWaves.Add(static_cast<int32>(V));
		}
		return true;
	}
}

const FBSWaveSpecial* FBSWaveTables::FindSpecial(const FString& Id) const
{
	for (const FBSWaveSpecial& S : Specials)
	{
		if (S.Id == Id)
		{
			return &S;
		}
	}
	return nullptr;
}

double FBSWaveTables::ValueOf(const TArray<FBSWaveValue>& Table, const FString& Id, double Default)
{
	for (const FBSWaveValue& V : Table)
	{
		if (V.Id == Id)
		{
			return V.Value;
		}
	}
	return Default;
}

bool FBSWaveTables::HasValue(const TArray<FBSWaveValue>& Table, const FString& Id)
{
	for (const FBSWaveValue& V : Table)
	{
		if (V.Id == Id)
		{
			return true;
		}
	}
	return false;
}

TArray<FString> FBSWaveTables::ChildIds(const FBSFlatJson& Json, const FString& Prefix)
{
	const FString Dotted = Prefix + TEXT(".");
	const int32 Start = Dotted.Len();
	TArray<FString> Out;
	for (const FBSFlatJson::FEntry& E : Json.Entries)
	{
		if (!E.Key.StartsWith(Dotted))
		{
			continue;
		}
		const TCHAR* Chars = *E.Key;
		int32 End = Start;
		while (End < E.Key.Len() && Chars[End] != TCHAR('.'))
		{
			++End;
		}
		const FString Id = E.Key.Mid(Start, End - Start);
		if (!Out.Contains(Id))
		{
			Out.Add(Id);
		}
	}
	Out.Sort([](const FString& A, const FString& B) { return BSProgressionNum::Less(A, B); });
	return Out;
}

TArray<FString> FBSWaveTables::DifficultyIds(const FBSFlatJson& Waves)
{
	return ChildIds(Waves, TEXT("difficulties"));
}

bool FBSWaveTables::Build(const FBSFlatJson& Waves, const FBSFlatJson& Enemies, const FBSFlatJson& Maps,
	const FBSWaveSelection& Selection, FBSWaveTables& Out, TArray<FString>& OutErrors)
{
	Out = FBSWaveTables();
	const int32 ErrorsBefore = OutErrors.Num();

	// Difficulté (difficulty_rules.gd > resolve, apply)
	const FString DiffRoot = TEXT("difficulties");
	Out.Difficulty = Selection.Difficulty;
	if (Out.Difficulty.IsEmpty() || !Waves.HasObject(FBSFlatJson::Key(DiffRoot, Out.Difficulty)))
	{
		Out.Difficulty = Waves.TextOr(TEXT("default_difficulty"), TEXT("normal"));
	}
	const FString Level = FBSFlatJson::Key(DiffRoot, Out.Difficulty);
	const double BudgetMult = FBSWaveSource::Read(Waves, FBSFlatJson::Key(Level, TEXT("budget_mult")), 1.0);
	const double AliveMult = FBSWaveSource::Read(Waves, FBSFlatJson::Key(Level, TEXT("alive_mult")), 1.0);
	Out.EnemyHealthMult = FBSWaveSource::Read(Waves, FBSFlatJson::Key(Level, TEXT("enemy_health_mult")), 1.0);
	Out.EnemyDamageMult = FBSWaveSource::Read(Waves, FBSFlatJson::Key(Level, TEXT("enemy_damage_mult")), 1.0);

	// Carte (map_catalog.gd > arena_cfg)
	FString Overrides;
	if (!Selection.Map.IsEmpty() && Maps.HasObject(FBSFlatJson::Key(TEXT("maps"), Selection.Map)))
	{
		Out.Map = Selection.Map;
		Overrides = FBSFlatJson::Key(FBSFlatJson::Key(TEXT("maps"), Selection.Map), TEXT("arena_overrides"));
	}
	const FBSWaveSource Src{Waves, Maps, Overrides};

	if (!ReadWaveMode(Waves, Selection.Mode, Out.Mode))
	{
		OutErrors.Add(TEXT("arena_waves.json > modes : aucun mode lisible"));
	}

	Out.PrepTime = Src.Num(TEXT("prep_time"), 5.0);
	Out.WaveDuration = Src.Num(TEXT("wave_duration"), 65.0);
	Out.BreakTime = Src.Num(TEXT("break_time"), 6.0);
	const FString Coop = TEXT("coop_break");
	Out.bCoopBreak = Src.Json(Coop).HasObject(Src.Path(Coop));
	Out.CoopBreakBase = Src.Num(Coop, TEXT("base"), Out.BreakTime);
	Out.CoopBreakHoldMax = Src.Num(Coop, TEXT("hold_max"), 45.0);

	Out.BudgetBase = Src.Scaled(TEXT("budget_base"), 12.0, BudgetMult);
	Out.BudgetGrowth = Src.Scaled(TEXT("budget_growth"), 1.3, BudgetMult);
	Out.BudgetGrowthLate = Src.Scaled(TEXT("budget_growth_late"), 0.0, BudgetMult);
	Out.LateFromWave = Src.Int(TEXT("late_from_wave"), 999);
	Out.HealthGrowth = Src.Num(TEXT("health_growth_per_wave"), 0.12);
	Out.HealthGrowthLate = Src.Num(TEXT("health_growth_late"), 0.0);
	Out.DamageGrowth = Src.Num(TEXT("damage_growth_per_wave"), 0.0);
	Out.CoopScalePerPlayer = Src.Num(TEXT("coop_scale_per_player"), 0.6);
	Out.CoopHealthPerPlayer = Src.Num(TEXT("coop_health_per_player"), 0.0);
	Out.CoopSecondAffixPerPlayer = Src.Num(TEXT("coop_second_affix_per_player"), 0.0);

	Out.EliteFromWave = Src.Int(TEXT("elite_from_wave"), 3);
	Out.EliteBase = Src.Num(TEXT("elite_base"), 0.45);
	Out.EliteGrowth = Src.Num(TEXT("elite_growth"), 0.03);
	Out.EliteTailShare = Src.Num(TEXT("elite_tail_share"), 0.4);

	Out.MaxAliveStart = Src.Scaled(TEXT("max_alive_start"), 6.0, AliveMult);
	Out.MaxAliveEnd = Src.Scaled(TEXT("max_alive_end"), 30.0, AliveMult);
	Out.MaxAliveRampMinutes = Src.Num(TEXT("max_alive_ramp_minutes"), 20.0);
	Out.MaxAliveCap = Src.Int(TEXT("max_alive_cap"), 60);

	Out.SpecialFromWave = Src.Int(TEXT("special_from_wave"), 4);
	Out.SpecialChance = Src.Num(TEXT("special_chance"), 0.25);
	Out.SpecialPity = Src.Int(TEXT("special_pity"), 5);

	Out.GroupSizeMax = Src.Int(TEXT("group_size_max"), 4);
	Out.GroupInterval = Src.Num(TEXT("group_interval"), 0.7);
	Out.GroupRadius = Src.Num(TEXT("group_radius"), 1.4);
	Out.GroupAttempts = Src.Int(TEXT("group_attempts"), 6);
	Out.SpawnRingMin = Src.Num(TEXT("spawn_ring_min"), 9.0);
	Out.SpawnRingMax = Src.Num(TEXT("spawn_ring_max"), 22.0);
	Out.SpawnMinDistance = Src.Num(TEXT("spawn_min_distance"), 8.0);
	Out.SpawnHazardDistance = Src.Num(TEXT("spawn_hazard_distance"), 4.0);
	Out.SpawnAttempts = Src.Int(TEXT("spawn_attempts"), 25);
	Out.BossAddMinDistance = Src.Num(TEXT("boss_add_min_distance"), 0.0);
	Out.BossFrontAttempts = Src.Int(TEXT("boss_front_attempts"), 10);
	Out.BossFrontHalfAngle = Src.Num(TEXT("boss_front_half_angle"), 0.42);
	Out.MarkerTime = Src.Num(TEXT("marker_time"), 0.6);
	Out.MarkerEliteScale = Src.Num(TEXT("marker_elite_scale"), 1.8);

	Out.ClearanceRadius = Src.Num(TEXT("spawn_clearance_radius"), 0.5);
	Out.ClearanceHeight = Src.Num(TEXT("spawn_clearance_height"), 1.8);
	Out.SpawnViewHeight = Src.Num(TEXT("spawn_view_height"), 1.5);
	Out.FreeProbeHeight = Src.Num(TEXT("spawn_free_probe_height"), 0.5);
	Out.GroundTolerance = Src.Num(TEXT("spawn_ground_tolerance"), 0.15);
	Out.GroundMinNormalY = Src.Num(TEXT("spawn_ground_min_normal_y"), 0.98);

	Out.ArenaRadius = Src.Num(TEXT("arena_radius"), 0.0);
	Out.ArenaHalfSize = Src.Num(TEXT("arena_half_size"), 27.0);
	Out.EscapeMargin = Src.Num(TEXT("escape_margin"), 4.0);
	Out.EscapeDelay = Src.Num(TEXT("escape_delay"), 2.0);

	const FString Sound = TEXT("spawn_sound");
	Out.bGroupSound = Src.Bool(Sound, TEXT("enabled"), false);
	Out.GroupSoundMinGap = Src.Num(Sound, TEXT("min_gap"), 0.6);
	Out.GroupSoundMergeRadius = Src.Num(Sound, TEXT("merge_radius"), 6.0);

	const FString Rift0 = TEXT("rift");
	Out.Rift.BudgetMult = FMath::Max(Src.Num(Rift0, TEXT("budget_mult"), 1.0), 0.0);
	Out.Rift.HealthMult = Src.Num(Rift0, TEXT("health_mult"), 1.0);
	Out.Rift.DamageMult = Src.Num(Rift0, TEXT("damage_mult"), 1.0);
	Out.Rift.EliteBonus = Src.Num(Rift0, TEXT("elite_bonus"), 0.0);
	Out.Rift.DecisionTime = Src.Num(Rift0, TEXT("decision_time"), 0.0);

	ReadWaveRhythm(Src, BudgetMult, AliveMult, Out);
	ReadWaveGates(Src, Out);
	ReadWavePortals(Src, Out);
	Out.GatePoints = ReadWavePoints(Src.Json(TEXT("gate_points")), Src.Path(TEXT("gate_points")));

	const FString Weights = TEXT("type_weights");
	Out.TypeWeights = ReadWaveValues(Src.Json(Weights), Src.Path(Weights));
	Out.TypeUnlock = ReadWaveValues(Src.Json(TEXT("type_unlock_wave")), Src.Path(TEXT("type_unlock_wave")));
	Out.TypeMaxShare = ReadWaveValues(Src.Json(TEXT("type_max_share")), Src.Path(TEXT("type_max_share")));
	ShuffleWaveNewcomers(Src, Selection.Seed, Out);
	const FString SpecialRoot = Src.Path(TEXT("specials"));
	const FBSFlatJson& SpecialJson = Src.Json(TEXT("specials"));
	for (const FString& Id : ChildIds(SpecialJson, SpecialRoot))
	{
		Out.Specials.Add(ReadWaveSpecial(SpecialJson, FBSFlatJson::Key(SpecialRoot, Id), Id));
	}
	if (Out.TypeWeights.Num() == 0)
	{
		OutErrors.Add(TEXT("arena_waves.json > type_weights : absent"));
	}

	for (const FString& Id : ChildIds(Enemies, TEXT("types")))
	{
		if (Selection.AvailableTypes.Num() > 0 && !Selection.AvailableTypes.Contains(Id))
		{
			Out.MissingTypes.Add(Id);
			continue;
		}
		FBSWaveValue V;
		V.Id = Id;
		V.Value = FBSWaveSource::Read(Enemies, FBSFlatJson::Key(FBSFlatJson::Key(TEXT("types"), Id), TEXT("cost")), 1.0);
		if (V.Value <= 0.0)
		{
			OutErrors.Add(FString(TEXT("enemies.json > types > ")) + Id + TEXT(" > cost : doit être positif"));
			continue;
		}
		Out.TypeCosts.Add(V);
	}
	if (Out.TypeCosts.Num() == 0)
	{
		OutErrors.Add(TEXT("enemies.json > types : aucun type utilisable"));
	}
	Out.Affixes = ChildIds(Enemies, TEXT("elite.affixes"));
	return OutErrors.Num() == ErrorsBefore;
}
