#include "Core/BSRunSave.h"

#include <algorithm>
#include <cstring>

/**
 * Écriture et lecture partagent un seul parcours (Walk) : un champ ne peut pas être écrit sans être relu.
 */
namespace BSRunSaveDetail
{
	int32 Narrow(const FBSSaveValue& V, int32 Fallback)
	{
		return static_cast<int32>(std::clamp<int64>(V.AsInt(Fallback), -2147483647LL, 2147483647LL));
	}

	/** Un état de hasard occupe 64 bits : gardé comme entier signé de mêmes bits. */
	int64 Signed(uint64 V)
	{
		int64 Out = 0;
		std::memcpy(&Out, &V, sizeof(Out));
		return Out;
	}

	uint64 Unsigned(int64 V)
	{
		uint64 Out = 0;
		std::memcpy(&Out, &V, sizeof(Out));
		return Out;
	}

	struct FWriter
	{
		FBSSaveValue& O;

		void Field(const char* K, bool& V) { O.Set(K, V); }
		void Field(const char* K, int32& V) { O.Set(K, V); }
		void Field(const char* K, int64& V) { O.Set(K, V); }
		void Field(const char* K, double& V) { O.Set(K, V); }
		void Field(const char* K, uint64& V) { O.Set(K, Signed(V)); }
		void Field(const char* K, std::string& V) { O.Set(K, V); }
		void Field(const char* K, FString& V) { O.Set(K, BSSaveJson::ToUtf8(V)); }

		template <typename F>
		void Group(const char* K, F&& Body)
		{
			FWriter Inner{O.Edit(K)};
			Body(Inner);
		}
		/** Body(écrivain, élément) pour chaque élément. */
		template <typename TList, typename F>
		void Each(const char* K, TList& Items, F&& Body)
		{
			FBSSaveValue& Out = O.EditArray(K);
			for (auto& Item : Items)
			{
				FBSSaveValue One = FBSSaveValue::Object();
				FWriter Inner{One};
				Body(Inner, Item);
				Out.Add(One);
			}
		}
		void Texts(const char* K, std::vector<std::string>& Items) { FBSSaveValue& Out = O.EditArray(K); for (const std::string& T : Items) { Out.Add(FBSSaveValue(T)); } }
		void Texts(const char* K, TArray<FString>& Items) { FBSSaveValue& Out = O.EditArray(K); for (const FString& T : Items) { Out.Add(FBSSaveValue(BSSaveJson::ToUtf8(T))); } }
		void Wholes(const char* K, TArray<int32>& Items) { FBSSaveValue& Out = O.EditArray(K); for (const int32 N : Items) { Out.Add(FBSSaveValue(N)); } }
		void Reals(const char* K, TArray<double>& Items) { FBSSaveValue& Out = O.EditArray(K); for (const double N : Items) { Out.Add(FBSSaveValue(N)); } }
		void Table(const char* K, std::map<std::string, double>& Items) { FBSSaveValue& Out = O.Edit(K); for (const auto& Pair : Items) { Out.Set(Pair.first, Pair.second); } }
	};

	struct FReader
	{
		const FBSSaveValue& O;

		void Field(const char* K, bool& V) { V = O[K].AsBool(V); }
		void Field(const char* K, int32& V) { V = Narrow(O[K], V); }
		void Field(const char* K, int64& V) { V = O[K].AsInt(V); }
		void Field(const char* K, double& V) { V = O[K].AsDouble(V); }
		void Field(const char* K, uint64& V) { V = Unsigned(O[K].AsInt()); }
		void Field(const char* K, std::string& V) { V = O[K].AsText(V); }
		void Field(const char* K, FString& V) { V = BSSaveJson::FromUtf8(O[K].AsText()); }

		template <typename F>
		void Group(const char* K, F&& Body)
		{
			FReader Inner{O[K]};
			Body(Inner);
		}
		template <typename T, typename F>
		void Each(const char* K, TArray<T>& Items, F&& Body)
		{
			const FBSSaveValue& In = O[K];
			Items.Reset();
			for (int32 I = 0; In.IsArray() && I < In.Num(); ++I)
			{
				T One;
				FReader Inner{In.At(I)};
				Body(Inner, One);
				Items.Add(One);
			}
		}
		void Texts(const char* K, std::vector<std::string>& Items) { const FBSSaveValue& In = O[K]; Items.clear(); for (int32 I = 0; In.IsArray() && I < In.Num(); ++I) { Items.push_back(In.At(I).AsText()); } }
		void Texts(const char* K, TArray<FString>& Items) { const FBSSaveValue& In = O[K]; Items.Reset(); for (int32 I = 0; In.IsArray() && I < In.Num(); ++I) { Items.Add(BSSaveJson::FromUtf8(In.At(I).AsText())); } }
		void Wholes(const char* K, TArray<int32>& Items) { const FBSSaveValue& In = O[K]; Items.Reset(); for (int32 I = 0; In.IsArray() && I < In.Num(); ++I) { Items.Add(Narrow(In.At(I), 0)); } }
		void Reals(const char* K, TArray<double>& Items) { const FBSSaveValue& In = O[K]; Items.Reset(); for (int32 I = 0; In.IsArray() && I < In.Num(); ++I) { Items.Add(In.At(I).AsDouble()); } }
		void Table(const char* K, std::map<std::string, double>& Items) { const FBSSaveValue& In = O[K]; Items.clear(); for (int32 I = 0; In.IsObject() && I < In.Num(); ++I) { Items[In.KeyAt(I)] = In.At(I).AsDouble(); } }
	};

	template <typename TSide>
	void Item(TSide& S, FBSItemDef& D)
	{
		S.Field("id", D.Id);
		S.Field("name", D.Name);
		S.Field("rarity", D.Rarity);
		S.Field("desc", D.Description);
		S.Each("stats", D.Stats, [](auto& In, FBSItemStat& Stat) { In.Field("key", Stat.Key); In.Field("value", Stat.Value); });
		S.Field("family", D.Family);
		S.Field("with", D.With);
		S.Field("emblem", D.Emblem);
		S.Field("special", D.Special);
		S.Field("max_stacks", D.MaxStacks);
		S.Field("hero", D.Hero);
		S.Field("kit", D.Kit);
		S.Field("budget", D.Budget);
	}

	template <typename TSide>
	void Streams(TSide& S, const char* K, FBSRngSnapshot& V)
	{
		S.Group(K, [&V](auto& In)
		{
			In.Field("master", V.Master);
			In.Each("streams", V.Streams, [](auto& One, FBSRngSnapshot::FStreamState& X) { One.Field("key", X.Key); One.Field("state", X.State); });
			In.Each("uniques", V.Uniques, [](auto& One, FBSRngSnapshot::FUniqueEntry& X)
			{
				One.Field("key", X.Key);
				One.Field("count", X.State.Count);
				One.Texts("names", X.State.UsedNames);
			});
		});
	}

	template <typename TSide>
	void Walk(TSide& S, FBSRunSave& V)
	{
		const auto Resource = [](auto& In, FBSResourceAmount& R) { In.Field("id", R.Id); In.Field("n", R.Amount); };

		S.Field("seed", V.Seed);
		S.Field("mode", V.Mode);
		S.Field("hero", V.Hero);
		S.Field("map", V.Map);
		S.Field("difficulty", V.Difficulty);
		S.Field("final_boss", V.FinalBoss);
		// « wave » et « kills » en tête : l'accueil les montre (« Reprendre : vague 7 ») sans décoder la partie
		S.Field("wave", V.Waves.Wave);
		S.Field("kills", V.Kills);
		S.Field("ticks", V.Ticks);
		S.Field("damage_dealt", V.DamageDealt);
		S.Field("damage_taken", V.DamageTaken);
		S.Table("damage_sources", V.DamageSources);
		S.Field("respawns_used", V.RespawnsUsed);
		S.Field("rerolls_used", V.RerollsUsed);
		S.Field("rerolls_bonus", V.RerollsBonus);
		S.Field("max_streak", V.MaxStreak);
		S.Field("bosses_killed", V.BossesKilled);
		S.Field("best_boss_time", V.BestBossTime);
		S.Field("pace", V.Pace);
		S.Texts("mutators", V.Mutators);
		S.Texts("used_bosses", V.UsedBosses);

		Streams(S, "rng", V.Rng);
		Streams(S, "loot_rng", V.LootRng);
		S.Group("waves", [&V](auto& In)
		{
			In.Field("mid_index", V.Waves.MidIndex);
			In.Field("final_started", V.Waves.bFinalStarted);
			In.Field("after_boss", V.Waves.bAfterBoss);
			In.Field("normal_streak", V.Waves.Streak.NormalStreak);
			In.Field("last_special", V.Waves.Streak.bLastSpecial);
			In.Field("anchor_cursor", V.Waves.AnchorCursor);
			In.Field("next_group", V.Waves.NextGroup);
			In.Wholes("gates_prev", V.Waves.PreviousGates);
			In.Wholes("gates_next", V.Waves.NextGates);
		});
		S.Group("player", [&V](auto& In)
		{
			FBSRunHeroSave& P = V.Player;
			In.Field("health", P.Health);
			In.Field("level", P.Level);
			In.Field("xp", P.Xp);
			In.Field("ult", P.Ultimate);
			In.Field("skill_cd", P.SkillCooldown);
			In.Field("breath_kills_left", P.BreathKillsLeft);
			In.Field("debts_used", P.DebtsUsed);
			In.Field("guard_armor", P.GuardArmor);
			In.Field("pity", P.PityMisses);
			In.Each("items", P.Items, [](auto& One, FBSItemDef& D) { Item(One, D); });
		});
		S.Group("wallet", [&V, &Resource](auto& In)
		{
			In.Each("amounts", V.Wallet.Amounts, Resource);
			In.Each("earned", V.Wallet.Earned, Resource);
		});
		S.Group("forge", [&V](auto& In)
		{
			In.Each("tracks", V.Forge.Tracks, [](auto& One, FBSForgeSnapshot::FTrack& X) { One.Field("id", X.Id); One.Field("rank", X.Rank); });
			In.Texts("mutations", V.Forge.Mutations);
			In.Each("enchants", V.Forge.Enchants, [](auto& One, FBSForgeSnapshot::FEnchant& X)
			{
				One.Field("item", X.ItemId);
				One.Field("enchant", X.EnchantId);
				One.Field("rarity", X.Rarity);
			});
			In.Each("offers", V.Forge.Offers, [](auto& One, FBSForgeSnapshot::FOffer& X) { One.Field("item", X.ItemId); One.Texts("choices", X.Choices); });
			In.Field("rerolls", V.Forge.Rerolls);
			In.Field("debts", V.Forge.Debts);
			In.Texts("burned", V.Forge.Burned);
			In.Texts("gifts", V.Forge.Gifts);
		});
		S.Each("pacts", V.Pacts, [](auto& One, FBSPactCount& X) { One.Field("slot", X.Slot); One.Field("count", X.Count); });
		S.Group("rift", [&V](auto& In)
		{
			In.Field("opened", V.Rift.Opened);
			In.Field("dry", V.Rift.Dry);
			In.Field("last_wave", V.Rift.LastWave);
		});
		S.Group("trials", [&V](auto& In)
		{
			In.Field("relay", V.RelayCount);
			In.Field("word", V.WordCount);
		});
		S.Each("offers", V.Offers, [](auto& One, FBSRunOfferSave& X) { One.Field("level", X.Level); One.Field("rarity", X.MinRarity); One.Field("card", X.Card); });
		S.Group("bourreau", [&V](auto& In)
		{
			FBSNemesisPlan& N = V.Waves.Nemesis;
			int32 Stage = static_cast<int32>(N.Stage);
			In.Field("stage", Stage);
			N.Stage = Stage >= 0 && Stage <= static_cast<int32>(EBSNemesisStage::Avenged) ? static_cast<EBSNemesisStage>(Stage) : EBSNemesisStage::None;
			In.Field("type", N.TypeId);
			In.Field("wave", N.Wave);
			In.Field("times", N.Times);
			In.Field("card", N.Card);
			In.Field("name", N.CardName);
			In.Field("rarity", N.Rarity);
			In.Field("off_book", N.bOffBook);
		});
		S.Group("habits", [&V](auto& In)
		{
			In.Field("clock", V.Habits.Clock);
			In.Each("seats", V.Habits.Seats, [](auto& One, FBSBossMemorySave::FSeat& X)
			{
				One.Field("slot", X.Slot);
				One.Reals("counts", X.Counts);
				One.Wholes("announced", X.Announced);
			});
		});
	}
}

FBSSaveValue BSRunSave::Encode(const FBSRunSave& Save)
{
	FBSSaveValue Out = FBSSaveValue::Object();
	BSRunSaveDetail::FWriter Writer{Out};
	FBSRunSave Copy = Save;
	BSRunSaveDetail::Walk(Writer, Copy);
	return Out;
}

bool BSRunSave::Decode(const FBSSaveValue& V, FBSRunSave& Out)
{
	Out = FBSRunSave();
	if (!V["mode"].IsText() || V["hero"].AsText().empty() || !V["seed"].IsNumber() || !V["wave"].IsNumber()
		|| !V["rng"]["master"].IsNumber() || !V["rng"]["streams"].IsArray()
		|| !V["loot_rng"]["streams"].IsArray() || !V["player"].IsObject())
	{
		return false;
	}
	BSRunSaveDetail::FReader Reader{V};
	BSRunSaveDetail::Walk(Reader, Out);
	return Out.Waves.Wave >= 0 && Out.Player.Level >= 1;
}
