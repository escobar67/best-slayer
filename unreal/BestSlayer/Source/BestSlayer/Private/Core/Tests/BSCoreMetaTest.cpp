#include "../../Tests/BSTestMacros.h"
#include "BSCoreGodotGolden.h"
#include "BSCoreTestData.h"

// Méta-progression : mêmes cas que tests/unit/meta, sur la vraie meta.json et sur une petite configuration.

namespace BSCoreMetaTestHelp
{
	FBSSaveValue MetaSmall(bool bAllHeroes = false)
	{
		FBSSaveValue Cfg;
		BSSaveJson::Parse(R"({"pm_max":120,"victory_bonus":30,"rank":{"base":100,"exponent":1.5,"max":50},
			"active_objectives":3,"rotation_every_matches":2,"recent_unlocks_size":2,"unlock_all_heroes":false,
			"objectives":[
				{"id":"a","label":"A","metric":"won","op":">=","value":1,"pm":30},
				{"id":"b","label":"B","metric":"wave","op":">=","value":10,"pm":20},
				{"id":"c","label":"C","metric":"max_streak","op":">=","value":30,"pm":25},
				{"id":"d","label":"D","metric":"best_boss_time","op":"<=","value":60,"pm":30},
				{"id":"e","label":"E","metric":"won","op":">=","value":1,"hero":"breche","pm":40}],
			"unlocks":[
				{"id":"fantassin","kind":"hero","name":"Fantassin","default":true},
				{"id":"breche","kind":"hero","name":"B","label":"x","challenges":[{"metric":"completed","op":">=","value":1}]},
				{"id":"demain_9","kind":"hero","name":"D","label":"x","challenges":[{"metric":"wave","op":">=","value":5}],"rank":2},
				{"id":"title_recrue","kind":"title","name":"Recrue","rank":1}]})", Cfg);
		Cfg.Set("unlock_all_heroes", bAllHeroes);
		return Cfg;
	}

	FBSSaveValue MetaRun(const char* Result = "lost")
	{
		FBSSaveValue Out = BSCoreTestData::Measures().ToRun();
		Out.Set("result", Result);
		return Out;
	}

	FBSSaveValue MetaPlayer()
	{
		FBSSaveValue Out;
		BSSaveJson::Parse(R"({"profile_id":"p","unlocks":["fantassin"],"titles":[],
			"meta":{"pm":0,"active":["a","b","c"],"completed":[],"cursor":3,"since_rotation":0,"recent":[],"title":""}})", Out);
		return Out;
	}

	std::string MetaText(const FBSSaveValue& V) { return BSSaveJson::Write(V); }
	bool MetaSame(const std::vector<std::string>& A, const std::vector<std::string>& B) { return A == B; }
}

using namespace BSCoreMetaTestHelp;

BS_TEST(FBSCoreMetaRanks, "BestSlayer.Core.Maitrise.PointsEtRangs")
{
	const FBSSaveValue Cfg = BSCoreTestData::JsonOf("meta.json");
	int32 Rank = 0;
	for (const int32 Threshold : BSCoreGodotGolden::RankThresholds)
	{
		BS_EQ("seuil de Godot", BSMetaModel::RankThreshold(Rank, Cfg), Threshold);
		++Rank;
	}
	BS_EQ("juste avant", BSMetaModel::RankFor(282, Cfg), 1);
	BS_EQ("au seuil", BSMetaModel::RankFor(283, Cfg), 2);
	BS_EQ("plafond", BSMetaModel::RankFor(100000000, Cfg), 50);
	BS_NEAR("rang maximal plein", BSMetaModel::RankProgress(100000000, Cfg).Ratio, 1.0, 0.0);
	const FBSRankProgress P = BSMetaModel::RankProgress(150, Cfg);
	BS_NEAR("avancement", P.Ratio, 50.0 / 183.0, 1e-9);
	BS_EQ("plafond d'une partie", BSMetaModel::MatchPm("won", 110, Cfg).Gained, 120);
	BS_TRUE("plafond signalé", BSMetaModel::MatchPm("won", 110, Cfg).bCapped);
	BS_EQ("défaite sans prime", BSMetaModel::MatchPm("lost", 45, Cfg).Gained, 45);
	BS_EQ("abandon", BSMetaModel::MatchPm("abandoned", 45, Cfg).Gained, 0);
	BS_PASS;
}

BS_TEST(FBSCoreMetaContract, "BestSlayer.Core.Maitrise.AucunePuissance")
{
	const FBSSaveValue Cfg = BSCoreTestData::JsonOf("meta.json");
	BS_TRUE("vraies données conformes", BSMetaModel::ContractErrors(Cfg).empty());
	FBSSaveValue Bad = MetaSmall();
	FBSSaveValue Entry = FBSSaveValue::Object();
	Entry.Set("id", "triche");
	Entry.Set("kind", "hero");
	Entry.Set("name", "x");
	Entry.Set("damage", 2);
	Bad.EditArray("unlocks").Add(Entry);
	BS_FALSE("puissance détectée", BSMetaModel::ContractErrors(Bad).empty());
	// Chaque objectif réel est mesurable avec ce que la partie enregistre
	for (int32 I = 0; I < Cfg["objectives"].Num(); ++I)
	{
		const FBSSaveValue& O = Cfg["objectives"].At(I);
		FBSMatchMeasures M = BSCoreTestData::Measures();
		M.Kills = 9999;
		M.Level = 99;
		M.Wave = 99;
		M.MaxStreak = 999;
		M.BossesKilled = 9;
		M.BestBossTime = 1.0;
		M.RespawnsUsed = 0;
		FBSSaveValue Best = M.ToRun();
		Best.Set("result", "won");
		if (O.Has("hero"))
		{
			Best.Set("hero", O["hero"]);
		}
		BS_TRUE("objectif mesurable", BSMetaModel::ConditionMet(O, Best));
	}
	BS_PASS;
}

BS_TEST(FBSCoreMetaConditions, "BestSlayer.Core.Maitrise.Conditions")
{
	const FBSSaveValue Cfg = MetaSmall();
	const FBSSaveValue& BossFast = Cfg["objectives"].At(3);
	FBSSaveValue R = MetaRun("won");
	BS_FALSE("aucun boss vaincu", BSMetaModel::ConditionMet(BossFast, R));
	R.Set("best_boss_time", 48.5);
	BS_TRUE("boss rapide", BSMetaModel::ConditionMet(BossFast, R));
	BS_FALSE("mauvais héros", BSMetaModel::ConditionMet(Cfg["objectives"].At(4), R));
	R.Set("hero", "breche");
	BS_TRUE("bon héros", BSMetaModel::ConditionMet(Cfg["objectives"].At(4), R));
	R.Set("result", "abandoned");
	BS_FALSE("abandon", BSMetaModel::ConditionMet(BossFast, R));
	FBSSaveValue Unknown = FBSSaveValue::Object();
	Unknown.Set("metric", "esquives_parfaites");
	Unknown.Set("op", ">=");
	Unknown.Set("value", 1);
	BS_FALSE("mesure inconnue", BSMetaModel::ConditionMet(Unknown, MetaRun("won")));
	BS_PASS;
}

BS_TEST(FBSCoreMetaRotation, "BestSlayer.Core.Maitrise.ObjectifsTournants")
{
	const FBSSaveValue Cfg = MetaSmall();
	FBSMetaRotation In;
	In.Completed = {"b"};
	const FBSMetaRotation Out = BSMetaModel::Refill(In, Cfg);
	BS_TRUE("saute l'accompli", MetaSame(Out.Active, {"a", "c", "d"}));
	BS_EQ("curseur", Out.Cursor, 4);
	In.Active = {"a"};
	In.Completed = {"b", "c", "d", "e"};
	In.Cursor = 1;
	const FBSMetaRotation Again = BSMetaModel::Refill(In, Cfg);
	BS_TRUE("nouveau cycle", Again.Active.size() == 3 && Again.Completed.empty() && Again.Active[0] == "a");
	BS_EQ("départ du profil", BSMetaModel::StartCursor("abc", Cfg), (97 + 98 + 99) % 5);

	FBSSaveValue P = MetaPlayer();
	FBSSaveValue R = MetaRun("won");
	R.Set("wave", 12);
	const FBSMetaReport Report = BSMetaModel::ApplyMatch(P, R, Cfg);
	BS_EQ("30 + 20 + 30", Report.Pm.Gained, 80);
	BS_TRUE("accomplis", Report.Accomplished.size() == 2 && Report.Accomplished[1].Id == "b");
	BS_TRUE("remplacés", MetaText(P["meta"]["active"]) == "[\"c\",\"d\",\"e\"]");

	FBSSaveValue Slow = MetaPlayer();
	BSMetaModel::ApplyMatch(Slow, MetaRun("lost"), Cfg);
	BS_TRUE("inchangés", MetaText(Slow["meta"]["active"]) == "[\"a\",\"b\",\"c\"]");
	BSMetaModel::ApplyMatch(Slow, MetaRun("lost"), Cfg);
	BS_FALSE("tournent après deux parties sans succès", MetaText(Slow["meta"]["active"]) == "[\"a\",\"b\",\"c\"]");
	BS_PASS;
}

BS_TEST(FBSCoreMetaUnlocks, "BestSlayer.Core.Maitrise.Deblocages")
{
	const FBSSaveValue Cfg = MetaSmall();
	FBSSaveValue P = MetaPlayer();
	FBSSaveValue R = MetaRun("lost");
	R.Set("wave", 5);
	const FBSMetaReport Report = BSMetaModel::ApplyMatch(P, R, Cfg);
	BS_EQ("deux héros", static_cast<int32>(Report.Unlocked.size()), 2);
	BS_TRUE("gardés", P["unlocks"].ContainsText("breche") && P["unlocks"].ContainsText("demain_9"));
	FBSSaveValue Quit = MetaPlayer();
	const std::string Before = MetaText(Quit);
	BSMetaModel::ApplyMatch(Quit, MetaRun("abandoned"), Cfg);
	BS_TRUE("un abandon ne débloque rien", Quit["unlocks"].Num() == 1 && !Before.empty());

	const FBSSaveValue New = MetaPlayer();
	BS_TRUE("verrouillé", BSMetaModel::IsHeroLocked("breche", New["unlocks"], Cfg));
	BS_TRUE("remplacé", BSMetaModel::AllowedHero("breche", New["unlocks"], Cfg) == "fantassin");
	BS_FALSE("réglage provisoire : tous ouverts", BSMetaModel::IsHeroLocked("breche", New["unlocks"], MetaSmall(true)));

	FBSSaveValue Owned = FBSSaveValue::Array();
	BS_TRUE("aucun titre", BSMetaModel::NextTitle("", Owned, Cfg).empty());
	Owned.Add("title_recrue");
	BS_TRUE("premier titre", BSMetaModel::NextTitle("", Owned, Cfg) == "title_recrue");
	BS_TRUE("puis aucun", BSMetaModel::NextTitle("title_recrue", Owned, Cfg).empty());
	BS_PASS;
}
