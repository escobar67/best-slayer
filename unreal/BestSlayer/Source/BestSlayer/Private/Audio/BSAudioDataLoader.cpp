#include "Audio/BSAudioDataLoader.h"

#include "Data/BSGameDataLoader.h"
#include "Data/BSGamePaths.h"
#include "Dom/JsonObject.h"
#include "Misc/Paths.h"

namespace
{
	float NumOr(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, float Default)
	{
		double V = 0.0;
		return Obj.IsValid() && Obj->TryGetNumberField(Key, V) ? static_cast<float>(V) : Default;
	}

	/** Liste de nombres, dans l'ordre ; un rang est une liste dans la liste. */
	void Numbers(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, TArray<float>& Out)
	{
		Out.Reset();
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (!Obj.IsValid() || !Obj->TryGetArrayField(Key, List) || List == nullptr) { return; }
		for (const TSharedPtr<FJsonValue>& Value : *List)
		{
			const TArray<TSharedPtr<FJsonValue>>* Row = nullptr;
			double V = 0.0;
			if (!Value.IsValid()) { continue; }
			if (Value->TryGetArray(Row) && Row != nullptr)
			{
				for (const TSharedPtr<FJsonValue>& Cell : *Row) { if (Cell.IsValid() && Cell->TryGetNumber(V)) { Out.Add(static_cast<float>(V)); } }
			}
			else if (Value->TryGetNumber(V)) { Out.Add(static_cast<float>(V)); }
		}
	}

	bool BoolOr(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, bool Default)
	{
		bool V = false;
		return Obj.IsValid() && Obj->TryGetBoolField(Key, V) ? V : Default;
	}

	FString StrOr(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, const FString& Default)
	{
		FString V;
		return Obj.IsValid() && Obj->TryGetStringField(Key, V) ? V : Default;
	}

	TSharedPtr<FJsonObject> ObjOf(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key)
	{
		const TSharedPtr<FJsonObject>* Found = nullptr;
		return Obj.IsValid() && Obj->TryGetObjectField(Key, Found) && Found != nullptr ? *Found : nullptr;
	}

	/** Tableau de 3 nombres (couches) ; laissé tel quel s'il manque ou n'a pas 3 éléments. */
	void Floats3(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, float Out[3])
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (Obj.IsValid() && Obj->TryGetArrayField(Key, Arr) && Arr != nullptr && Arr->Num() >= 3)
		{
			for (int32 I = 0; I < 3; ++I)
			{
				Out[I] = static_cast<float>((*Arr)[I]->AsNumber());
			}
		}
	}

	void Strings(const TSharedPtr<FJsonValue>& Value, TArray<FString>& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (Value.IsValid() && Value->TryGetArray(Arr) && Arr != nullptr)
		{
			for (const TSharedPtr<FJsonValue>& V : *Arr)
			{
				Out.Add(V->AsString());
			}
		}
	}

	/** Table « clé → texte », clés de documentation (« _… ») ignorées. */
	void StringTable(const TSharedPtr<FJsonObject>& Obj, FBSStringTable& Out)
	{
		if (!Obj.IsValid())
		{
			return;
		}
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Obj->Values)
		{
			FString V;
			if (!Pair.Key.StartsWith(TEXT("_")) && Pair.Value.IsValid() && Pair.Value->TryGetString(V))
			{
				Out.Set(Pair.Key, V);
			}
		}
	}

	/** `tempo` et `end_themes` d'audio.json, puis ceux de music_score par-dessus (thème par thème ; end_themes en bloc). */
	void TempoAndEnds(const TSharedPtr<FJsonObject>& Music, FBSMusicConfig& Out)
	{
		if (const TSharedPtr<FJsonObject> Tempo = ObjOf(Music, TEXT("tempo")))
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Tempo->Values)
			{
				const TSharedPtr<FJsonObject>* T = nullptr;
				if (Pair.Key.StartsWith(TEXT("_")) || !Pair.Value->TryGetObject(T) || T == nullptr)
				{
					continue;
				}
				const int32 Known = Out.Tempo.IndexOfByPredicate([&Pair](const FBSTempo& E) { return E.Theme == Pair.Key; });
				FBSTempo& Entry = Known != INDEX_NONE ? Out.Tempo[Known] : Out.Tempo.AddDefaulted_GetRef();
				Entry.Theme = Pair.Key;
				Entry.Bpm = NumOr(*T, TEXT("bpm"), Out.Bpm);
				Entry.BeatsPerBar = FMath::RoundToInt(NumOr(*T, TEXT("beats_per_bar"), static_cast<float>(Out.BeatsPerBar)));
			}
		}
		if (const TSharedPtr<FJsonObject> End = ObjOf(Music, TEXT("end_themes")))
		{
			Out.EndVictory = StrOr(End, TEXT("victory"), FString());
			Out.EndDefeat = StrOr(End, TEXT("defeat"), FString());
			Out.EndDraw = StrOr(End, TEXT("draw"), FString());
		}
	}

	void ListTable(const TSharedPtr<FJsonObject>& Obj, FBSStringListTable& Out)
	{
		if (!Obj.IsValid())
		{
			return;
		}
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Obj->Values)
		{
			if (Pair.Key.StartsWith(TEXT("_")))
			{
				continue;
			}
			TArray<FString> List;
			Strings(Pair.Value, List);
			Out.Set(Pair.Key, List);
		}
	}

	void FloatTable(const TSharedPtr<FJsonObject>& Obj, FBSFloatTable& Out)
	{
		if (!Obj.IsValid())
		{
			return;
		}
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Obj->Values)
		{
			double V = 0.0;
			if (!Pair.Key.StartsWith(TEXT("_")) && Pair.Value.IsValid() && Pair.Value->TryGetNumber(V))
			{
				Out.Set(Pair.Key, static_cast<float>(V));
			}
		}
	}

	/** Sections propres à Unreal, éteintes tant que leur clé manque (audio_cues.json > audio_overlay). */
	void ParseWorldSound(const TSharedPtr<FJsonObject>& Overlay, FBSAudioConfig& Out)
	{
		if (const TSharedPtr<FJsonObject> V = ObjOf(Overlay, TEXT("voices")))
		{
			Out.HeroVoices.bOn = BoolOr(V, TEXT("on"), false);
			Out.HeroVoices.ChainS = NumOr(V, TEXT("chain_s"), Out.HeroVoices.ChainS);
			Out.HeroVoices.EffortMinS = NumOr(V, TEXT("effort_min_s"), Out.HeroVoices.EffortMinS);
			Out.HeroVoices.EffortMaxS = NumOr(V, TEXT("effort_max_s"), Out.HeroVoices.EffortMaxS);
		}
		if (const TSharedPtr<FJsonObject> R = ObjOf(Overlay, TEXT("ready")))
		{
			Out.Ready.MinS = NumOr(R, TEXT("min_s"), 0.f);
			Out.Ready.QuietS = NumOr(R, TEXT("quiet_s"), 0.f);
			Out.Ready.GapS = NumOr(R, TEXT("gap_s"), 0.f);
			Out.Ready.SoftDb = NumOr(R, TEXT("soft_db"), Out.Ready.SoftDb);
		}
		if (const TSharedPtr<FJsonObject> L = ObjOf(Overlay, TEXT("low_life_filter")))
		{
			Out.LowLife.Hz = NumOr(L, TEXT("hz"), 0.f);
			Out.LowLife.PushShare = FMath::Clamp(NumOr(L, TEXT("push_share"), Out.LowLife.PushShare), 0.f, 1.f);
			Out.LowLife.MusicDb = FMath::Min(NumOr(L, TEXT("music_db"), Out.LowLife.MusicDb), 0.f);
			Out.LowLife.RampS = FMath::Max(NumOr(L, TEXT("ramp_s"), Out.LowLife.RampS), 0.05f);
		}
		if (const TSharedPtr<FJsonObject> H = ObjOf(Overlay, TEXT("hurt_levels")))
		{
			Out.Hurt.bOn = true;
			Out.Hurt.Light = NumOr(H, TEXT("light"), Out.Hurt.Light);
			Out.Hurt.Heavy = NumOr(H, TEXT("heavy"), Out.Hurt.Heavy);
		}
		if (const TSharedPtr<FJsonObject> N = ObjOf(Overlay, TEXT("near_miss")))
		{
			Out.NearMiss.bOn = true;
			Out.NearMiss.StartM = NumOr(N, TEXT("start_m"), Out.NearMiss.StartM);
			Out.NearMiss.WindowS = NumOr(N, TEXT("window_s"), Out.NearMiss.WindowS);
			Out.NearMiss.ShotM = NumOr(N, TEXT("shot_m"), Out.NearMiss.ShotM);
			FloatTable(ObjOf(N, TEXT("reach_m")), Out.NearMiss.Reach);
		}
		if (const TSharedPtr<FJsonObject> P = ObjOf(Overlay, TEXT("music_push")))
		{
			FBSMusicPushRules& R = Out.MusicPush;
			R.bOn = true;
			R.P1Db = NumOr(P, TEXT("p1_db"), R.P1Db);
			R.P2Db = NumOr(P, TEXT("p2_db"), R.P2Db);
			R.AttackMs = NumOr(P, TEXT("attack_ms"), R.AttackMs);
			R.HoldMs = NumOr(P, TEXT("hold_ms"), R.HoldMs);
			R.ReleaseMs = NumOr(P, TEXT("release_ms"), R.ReleaseMs);
			R.BudgetDbS = NumOr(P, TEXT("budget_db_s"), R.BudgetDbS);
			R.BudgetS = FMath::Max(NumOr(P, TEXT("budget_s"), R.BudgetS), 0.1f);
			FloatTable(ObjOf(P, TEXT("events")), R.Events);
		}
		if (const TSharedPtr<FJsonObject> P = ObjOf(Overlay, TEXT("fx_push")))
		{
			FBSFxPushRules& R = Out.FxPush;
			R.bOn = true;
			R.NearM = NumOr(P, TEXT("near_m"), R.NearM);
			R.P1Db = NumOr(P, TEXT("p1_db"), R.P1Db);
			R.P2Db = NumOr(P, TEXT("p2_db"), R.P2Db);
			R.P3Db = NumOr(P, TEXT("p3_db"), R.P3Db);
			R.P4Db = NumOr(P, TEXT("p4_db"), R.P4Db);
			R.AttackMs = NumOr(P, TEXT("attack_ms"), R.AttackMs);
			R.HoldMs = NumOr(P, TEXT("hold_ms"), R.HoldMs);
			R.ReleaseMs = NumOr(P, TEXT("release_ms"), R.ReleaseMs);
			R.PunchMs = NumOr(P, TEXT("punch_ms"), R.PunchMs);
			R.BudgetS = NumOr(P, TEXT("budget_s"), R.BudgetS);
			R.BudgetOverS = NumOr(P, TEXT("budget_over_s"), R.BudgetOverS);
			R.MineDb = NumOr(P, TEXT("mine_db"), R.MineDb);
			R.CrowdNear = FMath::RoundToInt(NumOr(P, TEXT("crowd_near"), static_cast<float>(R.CrowdNear)));
			R.CrowdDb = NumOr(P, TEXT("crowd_db"), R.CrowdDb);
			R.CrowdFrom = NumOr(P, TEXT("crowd_from"), R.CrowdFrom);
			R.CrowdFull = NumOr(P, TEXT("crowd_full"), R.CrowdFull);
			FloatTable(ObjOf(P, TEXT("events")), R.Events);
		}
		if (const TSharedPtr<FJsonObject> D = ObjOf(Overlay, TEXT("danger")))
		{
			FBSDangerRules& R = Out.Danger;
			R.bOn = true;
			R.FullCount = FMath::Max(FMath::RoundToInt(NumOr(D, TEXT("full_count"), static_cast<float>(R.FullCount))), 1);
			R.OtherDb = NumOr(D, TEXT("other_db"), R.OtherDb);
			R.OtherHz = NumOr(D, TEXT("other_hz"), R.OtherHz);
			R.BehindHz = NumOr(D, TEXT("behind_hz"), R.BehindHz);
			R.UnseenShare = NumOr(D, TEXT("unseen_share"), R.UnseenShare);
			R.MateM = NumOr(D, TEXT("mate_m"), R.MateM);
			R.WindowS = NumOr(D, TEXT("window_s"), R.WindowS);
			FloatTable(ObjOf(D, TEXT("reach_m")), R.Reach);
			if (const TArray<TSharedPtr<FJsonValue>>* Also = nullptr; D->TryGetArrayField(TEXT("also"), Also))
			{
				for (const TSharedPtr<FJsonValue>& Value : *Also) { R.Also.Add(Value->AsString()); }
			}
		}
		if (const TSharedPtr<FJsonObject> N = ObjOf(Overlay, TEXT("night")))
		{
			Out.Night.CompThresholdDb = NumOr(N, TEXT("threshold_db"), Out.Night.CompThresholdDb);
			Out.Night.CompRatio = NumOr(N, TEXT("ratio"), Out.Night.CompRatio);
			Out.Night.CompGainDb = NumOr(N, TEXT("gain_db"), Out.Night.CompGainDb);
		}
		if (const TSharedPtr<FJsonObject> D = ObjOf(Overlay, TEXT("master")))
		{
			Out.Master.CompThresholdDb = NumOr(D, TEXT("threshold_db"), Out.Master.CompThresholdDb);
			Out.Master.CompRatio = NumOr(D, TEXT("ratio"), Out.Master.CompRatio);
			Out.Master.CompAttackMs = NumOr(D, TEXT("attack_ms"), Out.Master.CompAttackMs);
			Out.Master.CompReleaseMs = NumOr(D, TEXT("release_ms"), Out.Master.CompReleaseMs);
		}
		if (const TSharedPtr<FJsonObject> B = ObjOf(Overlay, TEXT("bodies")))
		{
			Out.Bodies = FBSBodyRules();
			Out.Bodies.bOn = true;
			Out.Bodies.HardLandMs = NumOr(B, TEXT("hard_land_ms"), Out.Bodies.HardLandMs);
			Out.Bodies.DashMs = NumOr(B, TEXT("dash_ms"), Out.Bodies.DashMs);
			Out.Bodies.FoesMax = FMath::RoundToInt(NumOr(B, TEXT("foes_max"), 0.f));
			Out.Bodies.SeenDb = NumOr(B, TEXT("seen_db"), 0.f);
			StringTable(ObjOf(B, TEXT("floors")), Out.Bodies.Floors);
			if (const TSharedPtr<FJsonObject> Maps = ObjOf(B, TEXT("plates")))
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Maps->Values)
				{
					const TSharedPtr<FJsonObject>* One = nullptr;
					if (!Pair.Value.IsValid() || !Pair.Value->TryGetObject(One) || One == nullptr) { continue; }
					FBSFloorPlates& Iron = Out.Bodies.Plates.AddDefaulted_GetRef();
					Iron.Map = Pair.Key;
					Iron.Floor = StrOr(*One, TEXT("floor"), TEXT("metal"));
					Iron.AboveM = NumOr(*One, TEXT("above_m"), 0.f);
					TArray<float> Row;
					Numbers(*One, TEXT("mould"), Row);
					for (int32 I = 0; I + 6 < Row.Num(); I += 7) { Iron.Mould.Add({Row[I], Row[I + 1], FMath::Max(Row[I + 2], 0.01f), Row[I + 3], Row[I + 4], Row[I + 5], Row[I + 6]}); }
					Numbers(*One, TEXT("grates"), Row);
					for (int32 I = 0; I + 3 < Row.Num(); I += 4) { Iron.Grates.Add({Row[I], Row[I + 1], Row[I + 2], Row[I + 3]}); }
				}
			}
			if (const TSharedPtr<FJsonObject> All = ObjOf(B, TEXT("walkers")))
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : All->Values)
				{
					const TSharedPtr<FJsonObject>* W = nullptr;
					if (!Pair.Value.IsValid() || !Pair.Value->TryGetObject(W) || W == nullptr) { continue; }
					FBSWalkerDef& Def = Out.Bodies.Walkers.AddDefaulted_GetRef();
					Def.Id = Pair.Key;
					Def.Weight = StrOr(*W, TEXT("weight"), FString());
					Def.StrideM = FMath::Max(NumOr(*W, TEXT("stride_m"), Def.StrideM), 0.3f);
					Def.Gear = StrOr(*W, TEXT("gear"), FString());
					Def.Rustle = StrOr(*W, TEXT("rustle"), FString());
					Def.Jump = StrOr(*W, TEXT("jump"), FString());
					Def.Land = StrOr(*W, TEXT("land"), FString());
					Def.LandHard = StrOr(*W, TEXT("land_hard"), FString());
				}
			}
		}
		if (const TSharedPtr<FJsonObject> P = ObjOf(Overlay, TEXT("places")))
		{
			Out.Places = FBSPlaces();
			Out.Places.FloorDb = NumOr(P, TEXT("floor_db"), -80.f);
			Out.Places.CalmLiftDb = NumOr(P, TEXT("calm_lift_db"), 0.f);
			Out.Places.CalmMusicDb = NumOr(P, TEXT("calm_music_db"), 0.f);
			Out.Places.LiftS = FMath::Max(NumOr(P, TEXT("lift_s"), 2.5f), 0.1f);
			if (const TSharedPtr<FJsonObject> Maps = ObjOf(P, TEXT("maps")))
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Maps->Values)
				{
					const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
					if (!Pair.Value.IsValid() || !Pair.Value->TryGetArray(List) || List == nullptr) { continue; }
					Out.Places.Maps.Add(Pair.Key);
					TArray<FBSPlacePoint>& Points = Out.Places.Points.AddDefaulted_GetRef();
					for (const TSharedPtr<FJsonValue>& Value : *List)
					{
						const TSharedPtr<FJsonObject>* One = nullptr;
						if (!Value.IsValid() || !Value->TryGetObject(One) || One == nullptr) { continue; }
						FBSPlacePoint& Point = Points.AddDefaulted_GetRef();
						Point.Event = StrOr(*One, TEXT("event"), FString());
						float At[3] = {0.f, 0.f, 0.f};
						Floats3(*One, TEXT("at"), At);
						Point.At = FVector(At[0], At[1], At[2]);
						const TArray<TSharedPtr<FJsonValue>>* Every = nullptr;
						if ((*One)->TryGetArrayField(TEXT("every_s"), Every) && Every != nullptr && Every->Num() >= 2)
						{
							Point.MinS = static_cast<float>((*Every)[0]->AsNumber());
							Point.MaxS = static_cast<float>((*Every)[1]->AsNumber());
						}
					}
				}
			}
		}
	}

	void ParseEvent(const FString& Id, const TSharedPtr<FJsonObject>& Ev, FBSSoundEventDef& Out)
	{
		Out.Id = Id;
		// `files` (variantes), sinon `file` (une seule) : `audio_service.gd > _ready`
		if (Ev->HasField(TEXT("files")))
		{
			Strings(Ev->TryGetField(TEXT("files")), Out.Files);
		}
		else
		{
			const FString One = StrOr(Ev, TEXT("file"), FString());
			if (!One.IsEmpty())
			{
				Out.Files.Add(One);
			}
		}
		Out.Bus = StrOr(Ev, TEXT("bus"), FString());
		Out.VolumeDb = NumOr(Ev, TEXT("volume_db"), 0.f);
		Out.Priority = FMath::RoundToInt(NumOr(Ev, TEXT("priority"), 3.f));
		Out.Pitch = NumOr(Ev, TEXT("pitch"), 1.f);
		Out.PitchVar = NumOr(Ev, TEXT("pitch_var"), -1.f);
		double Floor = 0.0;
		Out.bHasFloorDb = Ev->TryGetNumberField(TEXT("floor_db"), Floor);
		Out.FloorDb = static_cast<float>(Floor);
		Out.LengthS = NumOr(Ev, TEXT("length_s"), 0.f);
		Out.FadeS = NumOr(Ev, TEXT("fade_s"), 0.05f);
		Out.MinIntervalS = FMath::Max(0.f, NumOr(Ev, TEXT("min_interval_s"), 0.f));
		Out.bUi = BoolOr(Ev, TEXT("ui"), false);
		Out.bLoop = BoolOr(Ev, TEXT("loop"), true);
		Out.bLocalOnly = BoolOr(Ev, TEXT("local_only"), false);
		Out.Mouth = StrOr(Ev, TEXT("mouth"), FString());
		// Le type d'abord : TryGetBoolField accepte aussi une chaîne et lit « boss » comme faux
		const TSharedPtr<FJsonValue> Duck = Ev->TryGetField(TEXT("duck"));
		if (Duck.IsValid() && Duck->Type == EJson::Boolean)
		{
			Out.Duck = Duck->AsBool() ? EBSDuckRule::Always : EBSDuckRule::None;
		}
		else if (Duck.IsValid() && Duck->Type == EJson::String)
		{
			Out.Duck = Duck->AsString() == TEXT("boss") ? EBSDuckRule::BossOnly : EBSDuckRule::None;
		}
	}
}

bool FBSAudioDataLoader::Load(const FString& DataDir, FBSAudioConfig& Out, TArray<FString>& OutErrors)
{
	const TSharedPtr<FJsonObject> Json = FBSGameDataLoader::ReadJsonFile(DataDir / TEXT("audio.json"), OutErrors);
	return Json.IsValid() && Parse(Json, Out, OutErrors);
}

bool FBSAudioDataLoader::Parse(const TSharedPtr<FJsonObject>& Audio, FBSAudioConfig& Out, TArray<FString>& OutErrors)
{
	Out = FBSAudioConfig();
	const TSharedPtr<FJsonObject> Events = ObjOf(Audio, TEXT("events"));
	if (!Events.IsValid())
	{
		OutErrors.Add(TEXT("audio.json : objet « events » absent"));
		return false;
	}
	Out.MaxVoices = FMath::RoundToInt(NumOr(Audio, TEXT("max_voices"), 48.f));
	Out.MaxPerSound = FMath::RoundToInt(NumOr(Audio, TEXT("max_per_sound"), 4.f));
	Out.PitchVariation = NumOr(Audio, TEXT("pitch_variation"), 0.05f);
	Out.VolumeVariationDb = NumOr(Audio, TEXT("volume_variation_db"), 2.f);
	FloatTable(ObjOf(Audio, TEXT("buses")), Out.BusTrimDb);
	for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Events->Values)
	{
		const TSharedPtr<FJsonObject>* Ev = nullptr;
		if (Pair.Key.StartsWith(TEXT("_")) || !Pair.Value.IsValid() || !Pair.Value->TryGetObject(Ev) || Ev == nullptr)
		{
			continue;
		}
		ParseEvent(Pair.Key, *Ev, Out.Events.AddDefaulted_GetRef());
	}
	StringTable(ObjOf(Audio, TEXT("combat_events")), Out.CombatEvents);
	StringTable(ObjOf(Audio, TEXT("damage_types")), Out.DamageTypes);
	StringTable(ObjOf(Audio, TEXT("enemy_telegraphs")), Out.EnemyTelegraphs);
	ListTable(ObjOf(Audio, TEXT("enemy_impacts")), Out.EnemyImpacts);
	StringTable(ObjOf(Audio, TEXT("enemy_deaths")), Out.EnemyDeaths);
	StringTable(ObjOf(Audio, TEXT("enemy_shots")), Out.EnemyShots);
	StringTable(ObjOf(Audio, TEXT("enemy_vocals")), Out.EnemyVocals);
	StringTable(ObjOf(Audio, TEXT("boss_telegraphs")), Out.BossTelegraphs);
	StringTable(ObjOf(Audio, TEXT("boss_vocals")), Out.BossVocals);
	ListTable(ObjOf(Audio, TEXT("boss_impacts")), Out.BossImpacts);
	StringTable(ObjOf(Audio, TEXT("voice_events")), Out.VoiceEvents);
	Out.AmbienceFadeS = NumOr(Audio, TEXT("ambience_fade_s"), 2.5f);
	Out.VoiceMinGapS = NumOr(Audio, TEXT("voice_min_gap_s"), 8.f);
	Out.VoiceTelegraphGuardS = NumOr(Audio, TEXT("voice_telegraph_guard_s"), 1.f);
	Out.DedupMs = FMath::RoundToInt(NumOr(Audio, TEXT("dedup_ms"), 40.f));
	Out.DedupRadiusM = NumOr(Audio, TEXT("dedup_radius_m"), 1.5f);
	const TSharedPtr<FJsonObject> Spatial = ObjOf(Audio, TEXT("spatial"));
	Out.SpatialFullM = NumOr(Spatial, TEXT("full_m"), 5.f);
	Out.SpatialSilentM = NumOr(Spatial, TEXT("silent_m"), 40.f);
	Out.SpatialP1FloorDb = NumOr(Spatial, TEXT("p1_floor_db"), -18.f);
	Out.DuckDb = NumOr(Audio, TEXT("duck_db"), -4.f);
	Out.DuckHoldS = NumOr(Audio, TEXT("duck_hold_s"), 1.f);
	ParseMusic(ObjOf(Audio, TEXT("music")), Out.Music);
	ParsePresence(ObjOf(Audio, TEXT("boss_soundscape")), Out.Presence);
	return true;
}

void FBSAudioDataLoader::ParsePresence(const TSharedPtr<FJsonObject>& Soundscape, TArray<FBSBossPresence>& Out)
{
	Out.Reset();
	if (!Soundscape.IsValid())
	{
		return;
	}
	for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Soundscape->Values)
	{
		const TSharedPtr<FJsonObject>* Boss = nullptr;
		if (Pair.Key.StartsWith(TEXT("_")) || !Pair.Value.IsValid() || !Pair.Value->TryGetObject(Boss) || Boss == nullptr)
		{
			continue;
		}
		FBSBossPresence P;
		P.BossId = Pair.Key;
		const TArray<TSharedPtr<FJsonValue>>* Loops = nullptr;
		if ((*Boss)->TryGetArrayField(TEXT("loops"), Loops) && Loops != nullptr)
		{
			for (const TSharedPtr<FJsonValue>& Value : *Loops)
			{
				const TSharedPtr<FJsonObject>* L = nullptr;
				if (!Value.IsValid() || !Value->TryGetObject(L) || L == nullptr)
				{
					continue;
				}
				FBSPresenceLoop Loop;
				Loop.Event = StrOr(*L, TEXT("event"), FString());
				Loop.Db = NumOr(*L, TEXT("db"), -10.f);
				Loop.MovingDb = NumOr(*L, TEXT("moving_db"), 0.f);
				Loop.bPitchFromRpm = StrOr(*L, TEXT("pitch_from"), FString()) == TEXT("rpm");
				Loop.RpmRef = NumOr(*L, TEXT("rpm_ref"), 600.f);
				Loop.PitchMin = NumOr(*L, TEXT("pitch_min"), 0.8f);
				Loop.PitchMax = NumOr(*L, TEXT("pitch_max"), 1.6f);
				if (!Loop.Event.IsEmpty())
				{
					P.Loops.Add(Loop);
				}
			}
		}
		const TArray<TSharedPtr<FJsonValue>>* Vocal = nullptr;
		if ((*Boss)->TryGetArrayField(TEXT("idle_vocal_s"), Vocal) && Vocal != nullptr && Vocal->Num() >= 2)
		{
			P.bIdleVocal = true;
			P.IdleVocalMinS = static_cast<float>((*Vocal)[0]->AsNumber());
			P.IdleVocalMaxS = static_cast<float>((*Vocal)[1]->AsNumber());
		}
		Out.Add(P);
	}
}

void FBSAudioDataLoader::ParseMusic(const TSharedPtr<FJsonObject>& Music, FBSMusicConfig& Out)
{
	Out = FBSMusicConfig();
	if (!Music.IsValid())
	{
		return;
	}
	Floats3(Music, TEXT("weights"), Out.Weights);
	Out.WaveFull = FMath::RoundToInt(NumOr(Music, TEXT("wave_full"), 20.f));
	const TArray<TSharedPtr<FJsonValue>>* Thr = nullptr;
	if (Music->TryGetArrayField(TEXT("thresholds"), Thr) && Thr != nullptr && Thr->Num() >= 2)
	{
		Out.Thresholds[0] = static_cast<float>((*Thr)[0]->AsNumber());
		Out.Thresholds[1] = static_cast<float>((*Thr)[1]->AsNumber());
	}
	Out.SmoothingS = NumOr(Music, TEXT("smoothing_s"), 2.f);
	Out.LayerFadeS = NumOr(Music, TEXT("layer_fade_s"), 1.5f);
	Out.ThemeFadeS = NumOr(Music, TEXT("theme_fade_s"), 2.f);
	Floats3(Music, TEXT("menu_layers"), Out.MenuLayers);
	Floats3(Music, TEXT("break_layers"), Out.BreakLayers);
	Out.MatchTheme = StrOr(Music, TEXT("match_theme"), FString());
	const TSharedPtr<FJsonObject> Boss = ObjOf(Music, TEXT("boss_layers"));
	Floats3(Boss, TEXT("intro"), Out.BossIntroLayers);
	Floats3(Boss, TEXT("first"), Out.BossFirstLayers);
	Floats3(Boss, TEXT("last"), Out.BossLastLayers);
	Out.LowHealthRatio = NumOr(Music, TEXT("low_health_ratio"), 0.2f);
	Out.LowHealthDb = NumOr(Music, TEXT("low_health_db"), -27.f);
	Out.BossLocalFallback = StrOr(Music, TEXT("boss_local_fallback"), TEXT("combat_contremaitre")).TrimStartAndEnd();
	Out.bBarSync = BoolOr(Music, TEXT("bar_sync"), true);
	Out.Bpm = NumOr(Music, TEXT("bpm"), 120.f);
	Out.BeatsPerBar = FMath::RoundToInt(NumOr(Music, TEXT("beats_per_bar"), 4.f));
	TempoAndEnds(Music, Out);
	FloatTable(ObjOf(Music, TEXT("theme_gain_db")), Out.ThemeGainDb);
	ListTable(ObjOf(Music, TEXT("arena_themes")), Out.ArenaThemes);
	Out.ArenaRotateWaves = FMath::RoundToInt(NumOr(Music, TEXT("arena_rotate_waves"), 2.f));
	const TSharedPtr<FJsonObject> Pvp = ObjOf(Music, TEXT("pvp"));
	Out.PvpPressure = NumOr(Pvp, TEXT("pressure"), 0.6f);
	Out.PvpEnemyShare = NumOr(Pvp, TEXT("enemy_share"), 0.6f);
	Out.PvpBreach = NumOr(Pvp, TEXT("breach"), 0.25f);
	Out.PvpHurt = NumOr(Pvp, TEXT("hurt"), 0.15f);
	Out.PvpSudden = NumOr(Pvp, TEXT("sudden"), 0.75f);
	Out.PvpCalmVolume = NumOr(Pvp, TEXT("calm_volume"), 0.55f);
	Floats3(Pvp, TEXT("boss_layers"), Out.PvpBossLayers);
}

bool FBSAudioDataLoader::LoadHeroSfx(const FString& DataDir, const FString& HeroId, FBSStringTable& Out,
	TArray<FString>& OutErrors)
{
	const TSharedPtr<FJsonObject> Json = FBSGameDataLoader::ReadJsonFile(DataDir / TEXT("heroes") / (HeroId + TEXT(".json")),
		OutErrors);
	StringTable(ObjOf(Json, TEXT("sfx")), Out);
	return Json.IsValid();
}

FString FBSAudioDataLoader::LoadReadDodgeSound(const FString& DataDir)
{
	TArray<FString> Ignored;
	const TSharedPtr<FJsonObject> Json = FBSGameDataLoader::ReadJsonFile(DataDir / TEXT("hero_controller.json"), Ignored);
	return StrOr(ObjOf(Json, TEXT("read_dodge")), TEXT("sound"), TEXT("esquive_lue"));
}

FString FBSAudioDataLoader::LoadMapAmbience(const FString& DataDir, const FString& MapId)
{
	TArray<FString> Ignored;
	const TSharedPtr<FJsonObject> Json = FBSGameDataLoader::ReadJsonFile(DataDir / TEXT("arena_maps.json"), Ignored);
	return StrOr(ObjOf(ObjOf(Json, TEXT("maps")), *MapId), TEXT("ambience"), FString());
}

FBSArenaReverb FBSAudioDataLoader::LoadMapReverb(const FString& DataDir, const FString& MapId)
{
	TArray<FString> Ignored;
	const TSharedPtr<FJsonObject> Json = FBSGameDataLoader::ReadJsonFile(DataDir / TEXT("arena_maps.json"), Ignored);
	const TSharedPtr<FJsonObject> R = ObjOf(ObjOf(ObjOf(Json, TEXT("maps")), *MapId), TEXT("reverb"));
	FBSArenaReverb Out;
	if (!R.IsValid())
	{
		return Out;   // carte sans « reverb » : sèche
	}
	// Défauts = ceux d'AudioEffectReverb (Godot), comme `Audio.set_arena_reverb` qui ne recopie que les champs présents
	Out.bOn = true;
	Out.RoomSize = NumOr(R, TEXT("room_size"), Out.RoomSize);
	Out.Damping = NumOr(R, TEXT("damping"), Out.Damping);
	Out.Spread = NumOr(R, TEXT("spread"), Out.Spread);
	Out.Hipass = NumOr(R, TEXT("hipass"), Out.Hipass);
	Out.Wet = NumOr(R, TEXT("wet"), Out.Wet);
	Out.PredelayMs = NumOr(R, TEXT("predelay_msec"), Out.PredelayMs);
	Out.PredelayFeedback = NumOr(R, TEXT("predelay_feedback"), Out.PredelayFeedback);
	return Out;
}

FString FBSAudioDataLoader::DefaultCuesFile()
{
	return BSGamePaths::Project(TEXT("Data/audio_cues.json"));
}

bool FBSAudioDataLoader::LoadCues(const FString& Path, FBSCueTable& Out, TArray<FString>& OutErrors)
{
	const TSharedPtr<FJsonObject> Json = FBSGameDataLoader::ReadJsonFile(Path, OutErrors);
	return Json.IsValid() && ParseCues(Json, Out, OutErrors);
}

void FBSAudioDataLoader::LoadOverlay(const FString& CuesPath, FBSAudioConfig& Out, TArray<FString>& OutErrors)
{
	const TSharedPtr<FJsonObject> Json = FBSGameDataLoader::ReadJsonFile(CuesPath, OutErrors);
	if (Json.IsValid())
	{
		ApplyOverlay(ObjOf(Json, TEXT("audio_overlay")), Out);
	}
}

void FBSAudioDataLoader::ApplyOverlay(const TSharedPtr<FJsonObject>& Overlay, FBSAudioConfig& Out)
{
	if (!Overlay.IsValid())
	{
		return;
	}
	if (const TSharedPtr<FJsonObject> Events = ObjOf(Overlay, TEXT("events")))
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Events->Values)
		{
			const TSharedPtr<FJsonObject>* Ev = nullptr;
			if (Pair.Key.StartsWith(TEXT("_")) || !Pair.Value.IsValid() || !Pair.Value->TryGetObject(Ev) || Ev == nullptr)
			{
				continue;
			}
			FBSSoundEventDef Def;
			ParseEvent(Pair.Key, *Ev, Def);
			const int32 Existing = Out.Events.IndexOfByPredicate([&Pair](const FBSSoundEventDef& E) { return E.Id == Pair.Key; });
			if (Existing != INDEX_NONE)
			{
				Out.Events[Existing] = Def;
			}
			else
			{
				Out.Events.Add(Def);
			}
		}
	}
	StringTable(ObjOf(Overlay, TEXT("enemy_telegraphs")), Out.EnemyTelegraphs);
	StringTable(ObjOf(Overlay, TEXT("enemy_vocals")), Out.EnemyVocals);
	StringTable(ObjOf(Overlay, TEXT("enemy_deaths")), Out.EnemyDeaths);
	ListTable(ObjOf(Overlay, TEXT("enemy_impacts")), Out.EnemyImpacts);
	ListTable(ObjOf(Overlay, TEXT("hero_impacts")), Out.HeroImpacts);
	Numbers(Overlay, TEXT("hero_swing_pitch"), Out.SwingPitch);
	StringTable(ObjOf(Overlay, TEXT("damage_types")), Out.DamageTypes);
	StringTable(ObjOf(Overlay, TEXT("enemy_strikes")), Out.EnemyStrikes);
	ParseWorldSound(Overlay, Out);
	if (const TSharedPtr<FJsonObject> Json = ObjOf(Overlay, TEXT("music_score")))
	{
		FBSMusicScore& Score = Out.Music.Score;
		Score.bOn = true;
		Floats3(Json, TEXT("prep"), Score.Prep);
		Floats3(Json, TEXT("break"), Score.Break);
		Floats3(Json, TEXT("wave"), Score.Wave);
		Floats3(Json, TEXT("boss_intro"), Score.BossIntro);
		Floats3(Json, TEXT("boss_first"), Score.BossFirst);
		Score.FullAt[0] = NumOr(Json, TEXT("drums_full_at"), Score.FullAt[0]);
		Score.FullAt[1] = NumOr(Json, TEXT("bright_full_at"), Score.FullAt[1]);
		if (const TArray<TSharedPtr<FJsonValue>>* Melee = nullptr; Json->TryGetArrayField(TEXT("boss_melee"), Melee) && Melee->Num() >= 2)
		{
			Score.BossMelee[0] = static_cast<float>((*Melee)[0]->AsNumber());
			Score.BossMelee[1] = static_cast<float>((*Melee)[1]->AsNumber());
		}
		Score.CrowdFloor = FMath::Max(FMath::RoundToInt(NumOr(Json, TEXT("crowd_floor"), static_cast<float>(Score.CrowdFloor))), 1);
		Score.BaseFullAt = NumOr(Json, TEXT("base_full_at"), Score.BaseFullAt);
		Floats3(Json, TEXT("menu"), Score.Menu);
		Score.EnterFadeS = NumOr(Json, TEXT("enter_fade_s"), Score.EnterFadeS);
		Score.CutFadeS = NumOr(Json, TEXT("cut_fade_s"), Score.CutFadeS);
		Score.PhaseBreakS = NumOr(Json, TEXT("phase_break_s"), Score.PhaseBreakS);
		FloatTable(ObjOf(Json, TEXT("boss_hold_s")), Score.BossHoldS);
		FloatTable(ObjOf(Json, TEXT("tonic")), Score.Tonic);
		StringTable(ObjOf(Json, TEXT("finale")), Score.Finale);
		FloatTable(ObjOf(Json, TEXT("theme_gain_db")), Out.Music.ThemeGainDb);
		Out.Music.ThemeFadeS = NumOr(Json, TEXT("theme_fade_s"), Out.Music.ThemeFadeS);
		TempoAndEnds(Json, Out.Music);
	}
}

bool FBSAudioDataLoader::ParseCues(const TSharedPtr<FJsonObject>& Json, FBSCueTable& Out, TArray<FString>& OutErrors)
{
	Out = FBSCueTable();
	const TSharedPtr<FJsonObject> Cues = ObjOf(Json, TEXT("cues"));
	if (!Cues.IsValid())
	{
		OutErrors.Add(TEXT("audio_cues.json : objet « cues » absent"));
		return false;
	}
	bool bOk = true;
	for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Cues->Values)
	{
		FString Value;
		if (Pair.Key.StartsWith(TEXT("_")) || !Pair.Value.IsValid() || !Pair.Value->TryGetString(Value))
		{
			continue;
		}
		TArray<FString> Parts;
		Value.ParseIntoArray(Parts, TEXT("+"), true);
		TArray<FBSCueTerm> Terms;
		for (FString Part : Parts)
		{
			Part.TrimStartAndEndInline();
			FBSCueTerm& T = Terms.AddDefaulted_GetRef();
			if (Part.StartsWith(TEXT("@sfx:")))
			{
				T.Rule = EBSCueRule::HeroSfx;
				FString Key = Part.RightChop(5), Fallback;
				FString Left;
				if (Key.Split(TEXT("|"), &Left, &Fallback))
				{
					Key = Left;
				}
				T.Arg = Key;
				T.Fallback = Fallback;
			}
			else if (Part.StartsWith(TEXT("@voice:"))) { T.Rule = EBSCueRule::Voice; T.Arg = Part.RightChop(7); }
			else if (Part.StartsWith(TEXT("@who:"))) { T.Rule = EBSCueRule::Who; T.Arg = Part.RightChop(5); }
			else if (Part == TEXT("@strike")) { T.Rule = EBSCueRule::Strike; }
			else if (Part == TEXT("@telegraph")) { T.Rule = EBSCueRule::Telegraph; }
			else if (Part == TEXT("@telegraph_only")) { T.Rule = EBSCueRule::TelegraphOnly; }
			else if (Part == TEXT("@vocal")) { T.Rule = EBSCueRule::Vocal; }
			else if (Part == TEXT("@death")) { T.Rule = EBSCueRule::Death; }
			else if (Part == TEXT("@shot")) { T.Rule = EBSCueRule::Shot; }
			else if (Part == TEXT("@read_dodge")) { T.Rule = EBSCueRule::ReadDodge; }
			else if (Part.StartsWith(TEXT("@")))
			{
				OutErrors.Add(FString::Printf(TEXT("audio_cues.json : règle inconnue « %s » (%s)"), *Part, *Pair.Key));
				bOk = false;
				Terms.RemoveAt(Terms.Num() - 1);
			}
			else
			{
				T.Arg = Part;
			}
		}
		Out.Cues.Add(Pair.Key);
		Out.Terms.Add(Terms);
	}
	Strings(Json->TryGetField(TEXT("boss_own_sounds")), Out.BossOwnSounds);
	Strings(Json->TryGetField(TEXT("boss_clips_played_elsewhere")), Out.BossClipsElsewhere);
	Strings(Json->TryGetField(TEXT("boss_clips_always_here")), Out.BossClipsAlwaysHere);
	Strings(Json->TryGetField(TEXT("shockwave_feels_with_sound")), Out.ShockwaveFeelsWithSound);
	Strings(Json->TryGetField(TEXT("presence_loops_played_elsewhere")), Out.PresenceLoopsElsewhere);
	return bOk;
}
