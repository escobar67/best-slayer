#include "../../Tests/BSTestMacros.h"
#include "BSCoreGodotGolden.h"
#include "BSCoreTestData.h"
#include "Core/BSContentHash.h"
#include "Core/BSRunSave.h"

#include <limits>

// Profil et sauvegarde : mêmes cas que tests/unit/profile (CA-01 à CA-14), pannes de disque comprises.

namespace BSCoreSaveTestHelp
{
	using namespace BSCoreTestData;

	/** Un joueur devant son jeu : disque gardé d'un lancement à l'autre. */
	struct FGame
	{
		FBSMemoryDisk& Disk;
		FBSProfileStore Store;
		std::vector<std::string> Reasons;
		std::vector<FString> Said;
		int32 Failures = 0;

		explicit FGame(FBSMemoryDisk& InDisk, bool bLoad = true) : Disk(InDisk), Store(InDisk, SaveConfig())
		{
			Store.OnSaved = [this](const std::string& R) { Reasons.push_back(R); };
			Store.OnSaveFailed = [this](const FString&) { ++Failures; };
			Store.OnNotice = [this](const FString& Text) { Said.push_back(Text); };
			if (bLoad)
			{
				Store.Load();
			}
		}
		FGame(const FGame&) = delete;
		int64 Stat(const char* Name) const { return Store.Get()["stats"][Name].AsInt(); }
	};

	constexpr int64 BigSeed = 8593334250505234209LL;

	void Break(FBSMemoryDisk& Disk, const char* Name) { Disk.Files[Name] = "{ casse"; }

	FBSSaveValue Suspended(int64 Seed = BigSeed)
	{
		FBSSaveValue V = FBSSaveValue::Object();
		V.Set("seed", Seed);
		V.Set("mode", "arena_solo_complete");
		V.Set("hero", "severe");
		V.Set("wave", 7);
		return V;
	}
}

using namespace BSCoreSaveTestHelp;

// --- Texte JSON, comparé au vrai Godot ---------------------------------------------------------------------------------

BS_TEST(FBSCoreGoldenNumbers, "BestSlayer.Core.Json.NombresCommeGodot")
{
	for (const BSCoreGodotGolden::FNumber& N : BSCoreGodotGolden::Numbers)
	{
		BS_TRUE("texte du nombre", BSSaveJson::NumberText(N.Value) == N.Text);
	}
	BS_PASS;
}

BS_TEST(FBSCoreGoldenText, "BestSlayer.Core.Json.TexteEtSommeCommeGodot")
{
	FBSSaveValue V;
	BS_TRUE("relu", BSSaveJson::Parse(BSCoreGodotGolden::SampleIndented, V));
	FBSSaveValue Sample = FBSSaveValue::Object();
	Sample.Set("zeta", 1);
	FBSSaveValue& List = Sample.EditArray("alpha");
	List.Add(1);
	List.Add(2.5);
	List.Add(true);
	List.Add(FBSSaveValue());
	List.Add("\xC3\xA9\"\\\n\t/");
	Sample.Edit("vide");
	Sample.EditArray("liste");
	Sample.Edit("Beta").Set("b", -3);
	Sample.Edit("Beta").Set("a", 0.1);
	Sample.Set("graine", "#i64:8593334250505234209");
	BS_TRUE("sans espace", BSSaveJson::Write(Sample, false, true) == BSCoreGodotGolden::SampleCompact);
	BS_TRUE("indenté", BSSaveJson::Write(Sample, true, true) == BSCoreGodotGolden::SampleIndented);
	BS_TRUE("somme", BSSaveJson::Checksum(Sample) == BSCoreGodotGolden::SampleSha);
	BS_TRUE("égalité profonde", V == Sample);
	BS_EQ("graine décodée", BSSaveJson::DecodeBigInts(V)["graine"].AsInt(), BigSeed);
	BS_PASS;
}

BS_TEST(FBSCoreJsonRefuses, "BestSlayer.Core.Json.TextesAbimesRefuses")
{
	FBSSaveValue V;
	for (const char* Bad : {"", "{", "{\"a\":1", "{\"a\" 1}", "[1 2]", "{\"a\":+1}", "{\"a\":nan}", "{\"a\":\"\\x\"}", "{\"a\":1}}", "Object(Node)", "\"\\ud800\""})
	{
		BS_FALSE("texte abîmé", BSSaveJson::Parse(Bad, V));
		BS_TRUE("nul", V.IsNull());
	}
	std::string Deep(5000, '[');
	BS_FALSE("imbrication folle", BSSaveJson::Parse(Deep, V));
	BS_PASS;
}

BS_TEST(FBSCoreBigInts, "BestSlayer.Core.Json.GrainesExactes")
{
	for (const int64 Seed : std::initializer_list<int64>{BigSeed, -4611686018427387904LL, std::numeric_limits<int64>::max(), std::numeric_limits<int64>::min(), static_cast<int64>(42), static_cast<int64>(9007199254740992LL)})
	{
		FBSSaveValue V = FBSSaveValue::Object();
		V.Set("seed", Seed);
		FBSSaveValue Back;
		BS_TRUE("relu", BSSaveJson::Unseal(BSSaveJson::Seal(V, false), Back));
		BS_TRUE("graine", Back["seed"].AsInt() == Seed);
	}
	BS_PASS;
}

BS_TEST(FBSCoreGoldenProfile, "BestSlayer.Core.Profil.PartiesCommeGodot")
{
	// Sept parties jouées par le vrai ProfileService : mêmes statistiques, objectifs, déblocages et rangs après chacune
	FBSMemoryDisk Disk;
	FBSSaveValue Start = FBSSaveValue::Object();
	Start.Set("schema_version", 3);
	Start.Set("profile_id", BSCoreGodotGolden::ProfileId);
	Start.Set("created_at", "2026-01-01T00:00:00");
	Disk.Files["profile.json"] = BSSaveJson::Seal(Start, true);
	FGame Game(Disk);
	for (const BSCoreGodotGolden::FMatch& G : BSCoreGodotGolden::Matches)
	{
		FBSMatchMeasures M;
		M.Hero = G.Hero;
		M.Seed = G.Seed;
		M.Duration = G.Duration;
		M.Kills = G.Kills;
		M.Level = G.Level;
		M.DamageDealt = G.Damage;
		M.GoldEarned = G.Gold;
		M.Wave = G.Wave;
		M.MaxStreak = G.MaxStreak;
		M.BossesKilled = G.Bosses;
		M.BestBossTime = G.BestBoss;
		M.RespawnsUsed = G.Respawns;
		const std::string R = G.Result;
		Game.Store.BeginMatch(G.Seed, "arena_solo", G.Hero);
		Game.Store.RecordMatch(R == "won" ? EBSMatchResult::Won : R == "lost" ? EBSMatchResult::Lost : EBSMatchResult::Abandoned, M);
		FBSSaveValue After = FBSSaveValue::Object();
		for (const char* Key : {"meta", "stats", "hero_stats", "unlocks", "titles"})
		{
			After.Set(Key, Game.Store.Get()[Key]);
		}
		BS_TRUE("comme Godot", Sorted(After) == G.After);
	}
	BS_PASS;
}

BS_TEST(FBSCoreGodotFile, "BestSlayer.Core.Profil.FichierGodotRelu")
{
	FBSSaveValue V;
	BS_TRUE("somme vérifiée", BSSaveJson::Unseal(BSCoreGodotGolden::ProfileFile, V));
	BS_TRUE("réécrit à l'octet près", BSSaveJson::Seal(V, true) == BSCoreGodotGolden::ProfileFile);
	BS_EQ("parties", V["stats"]["played"].AsInt(), static_cast<int64>(7));
	BS_EQ("graine sur 64 bits", V["history"].At(5)["seed"].AsInt(), BigSeed);

	// Premier lancement d'Unreal : le profil Godot est repris une seule fois
	const std::string Text = BSCoreGodotGolden::ProfileFile;
	FBSMemoryDisk Disk;
	FGame First(Disk, false);
	First.Store.Load(&Text);
	BS_EQ("repris", First.Stat("played"), static_cast<int64>(7));
	BS_TRUE("même joueur", First.Store.Get()["profile_id"].AsText() == BSCoreGodotGolden::ProfileId);
	BS_EQ("annoncé", static_cast<int32>(First.Said.size()), 1);
	First.Store.BeginMatch(1, "arena_solo", "severe");
	First.Store.RecordMatch(EBSMatchResult::Lost, Measures("severe"));
	First.Store.Close();
	FGame Second(Disk, false);
	Second.Store.Load(&Text);
	BS_EQ("jamais réimporté", Second.Stat("played"), static_cast<int64>(8));
	BS_PASS;
}

BS_TEST(FBSCoreDataHash, "BestSlayer.Core.Donnees.EmpreinteCommeGodot")
{
	std::map<std::string, std::string> Files = {
		{"data_manifest.json", "{\"schema_version\": 1, \"data_version\": 12, \"files\": {\"zeta\": \"z.json\", \"alpha\": \"a.json\", \"sans\": \"s.json\"}}"},
		{"z.json", "{\r\n\"schema_version\": 1, \"nom\": \"Forge\"\r\n}"},
		{"a.json", "{\n\"schema_version\": 2, \"x\": 0.5\n}"},
		{"s.json", "{\"x\": 1}"}};
	const auto Read = [&Files](const std::string& Name, std::string& Out)
	{
		const auto It = Files.find(Name);
		Out = It == Files.end() ? std::string() : It->second;
		return It != Files.end();
	};
	const FBSContentStamp Stamp = BSContentHash::Compute(Read);
	BS_EQ("version", Stamp.DataVersion, static_cast<int64>(12));
	BS_TRUE("empreinte", Stamp.Hash == BSCoreGodotGolden::DataHash);
	Files["a.json"] += " ";
	BS_FALSE("un octet change tout", BSContentHash::Compute(Read).Hash == BSCoreGodotGolden::DataHash);
	Files.erase("data_manifest.json");
	BS_TRUE("sans manifeste", BSContentHash::Compute(Read).Hash.empty());
	BS_PASS;
}

// --- Profil neuf, secours, migrations -----------------------------------------------------------------------------------

BS_TEST(FBSCoreNewProfile, "BestSlayer.Core.Profil.NeufEtIdentifiant")
{
	FBSMemoryDisk Disk;
	FGame Game(Disk);
	const std::string Id = Game.Store.Get()["profile_id"].AsText();
	BS_EQ("longueur", static_cast<int32>(Id.size()), 36);
	BS_TRUE("version 4", Id[14] == '4' && (Id[19] == '8' || Id[19] == '9' || Id[19] == 'a' || Id[19] == 'b'));
	BS_FALSE("distincts", FBSProfileStore::MakeUuid(Disk) == FBSProfileStore::MakeUuid(Disk));
	BS_EQ("aucune partie", Game.Stat("played"), static_cast<int64>(0));
	BS_EQ("trois objectifs", Game.Store.Get()["meta"]["active"].Num(), 3);
	BS_TRUE("écrit", OnDisk(Disk)["profile_id"].AsText() == Id);
	BS_EQ("aucun message", static_cast<int32>(Game.Said.size()), 0);
	BS_PASS;
}

BS_TEST(FBSCoreBackups, "BestSlayer.Core.Profil.SecoursTournants")
{
	FBSMemoryDisk Disk;
	FGame Game(Disk);
	for (int32 I = 0; I < 5; ++I)
	{
		Game.Store.Save("test");
	}
	BS_EQ("courant", OnDisk(Disk)["save_count"].AsInt(), static_cast<int64>(6));
	BS_EQ("bak1", OnDisk(Disk, "profile.json.bak1")["save_count"].AsInt(), static_cast<int64>(5));
	BS_EQ("bak3", OnDisk(Disk, "profile.json.bak3")["save_count"].AsInt(), static_cast<int64>(3));
	BS_FALSE("trois au plus", Disk.Exists("profile.json.bak4"));
	BS_FALSE("aucun .tmp", Disk.Exists("profile.json.tmp"));
	BS_PASS;
}

BS_TEST(FBSCoreRestore, "BestSlayer.Core.Profil.FichierAbimeRestaure")
{
	FBSMemoryDisk Disk;
	{
		FGame Game(Disk);
		Game.Store.Unlock("severe");
		Game.Store.Unlock("breche");
		Game.Store.Close();
	}
	Break(Disk, "profile.json");
	{
		FGame Game(Disk);
		BS_TRUE("secours", Game.Store.IsUnlocked("severe"));
		BS_EQ("annoncé", static_cast<int32>(Game.Said.size()), 1);
		Game.Store.Close();
	}
	// Un seul chiffre changé à la main : la somme de contrôle ne correspond plus
	FBSMemoryDisk Cheat;
	{
		FGame Game(Cheat);
		Game.Store.Close();
	}
	std::string& Text = Cheat.Files["profile.json"];
	const size_t At = Text.find("\"played\": 0.0");
	BS_TRUE("champ trouvé", At != std::string::npos);
	Text.replace(At, 13, "\"played\": 9.0");
	FGame After(Cheat);
	BS_EQ("triche écartée", After.Stat("played"), static_cast<int64>(0));
	BS_TRUE("ancien fichier gardé", Cheat.Exists("profile.corrupt-" + std::to_string(Cheat.Now) + ".json"));
	BS_PASS;
}

BS_TEST(FBSCorePowerCut, "BestSlayer.Core.Profil.CoupureDeCourant")
{
	FBSMemoryDisk Disk;
	{
		FGame Game(Disk);
		Game.Store.Unlock("severe");
		Game.Store.Close();
	}
	// Coupure entre la mise en secours et le renommage : seul « .tmp » porte la dernière version
	Disk.Files["profile.json.tmp"] = Disk.Files["profile.json"];
	Disk.Files.erase("profile.json");
	{
		FGame Game(Disk);
		BS_TRUE("rien de perdu", Game.Store.IsUnlocked("severe"));
		BS_EQ("rien à dire", static_cast<int32>(Game.Said.size()), 0);
		Game.Store.Close();
	}
	// Coupure pendant l'écriture : « .tmp » tronqué, le vrai fichier fait foi
	Disk.Files["profile.json.tmp"] = Disk.Files["profile.json"].substr(0, 60);
	FGame Game(Disk);
	BS_TRUE("ancien profil intact", Game.Store.IsUnlocked("severe"));
	// Fichier principal absent au moment d'écrire : les secours ne tournent pas, aucun n'est perdu
	Game.Store.Save("test");
	Disk.Files.erase("profile.json");
	const std::string Spare = Disk.Files["profile.json.bak1"];
	Game.Store.Save("test");
	BS_TRUE("secours gardé", Disk.Files["profile.json.bak1"] == Spare && Disk.Exists("profile.json"));
	BS_PASS;
}

BS_TEST(FBSCoreHeldFile, "BestSlayer.Core.Profil.FichierTenuJamaisEcrase")
{
	FBSMemoryDisk Disk;
	{
		FGame Game(Disk);
		Game.Store.Unlock("severe");
		Game.Store.Unlock("breche");
		Game.Store.Close();
	}
	const std::string Good = Disk.Files["profile.json"];
	const std::string Spare = Disk.Files["profile.json.bak1"];
	Disk.FailRead = {"profile.json"};
	{
		FGame Game(Disk);
		BS_TRUE("ouvert sur le secours, en lecture seule", Game.Store.IsReadOnly() && Game.Store.IsUnlocked("severe"));
		BS_EQ("un seul message", static_cast<int32>(Game.Said.size()), 1);
		Game.Store.Unlock("demain9");
		Game.Store.Close();
	}
	BS_TRUE("rien d'écrasé", Disk.Files["profile.json"] == Good && Disk.Files["profile.json.bak1"] == Spare);
	Disk.FailRead.clear();
	FGame Game(Disk);
	BS_TRUE("tout revient au lancement suivant", !Game.Store.IsReadOnly() && Game.Store.IsUnlocked("breche"));
	BS_PASS;
}

BS_TEST(FBSCoreMigrations, "BestSlayer.Core.Profil.Migrations")
{
	FBSMemoryDisk Disk;
	FBSSaveValue Old = FBSSaveValue::Object();
	Old.Set("schema_version", 1);
	Old.Set("profile_id", "vieux");
	Old.EditArray("unlocks").Add("fantassin");
	Old.Edit("stats").Set("played", 4);
	Old.Edit("stats").Set("won", 2);
	FBSSaveValue Entry = FBSSaveValue::Object();
	Entry.Set("seed", 5);
	Old.EditArray("history").Add(Entry);
	Disk.Files["profile.json"] = BSSaveJson::Seal(Old, true);
	{
		FGame Game(Disk);
		BS_EQ("schéma", Game.Store.Get()["schema_version"].AsInt(), static_cast<int64>(3));
		BS_EQ("parties gardées", Game.Stat("won"), static_cast<int64>(2));
		BS_TRUE("mode d'origine", Game.Store.Get()["history"].At(0)["mode"].AsText() == "arena_solo");
		BS_TRUE("a déjà joué : tous les héros", Game.Store.IsUnlocked("breche") && Game.Store.IsUnlocked("demain_9"));
		BS_TRUE("écrit une fois", Game.Reasons.size() == 1 && Game.Reasons[0] == "migration");
		Game.Store.Close();
	}
	// Version plus récente du jeu : jamais réécrite
	FBSSaveValue Future = FBSSaveValue::Object();
	Future.Set("schema_version", 99);
	Future.Set("inconnu", 1);
	const std::string Text = BSSaveJson::Seal(Future, true);
	Disk.Files["profile.json"] = Text;
	FGame Game(Disk);
	Game.Store.Unlock("severe");
	Game.Store.BeginMatch(1, "arena_solo", "severe");
	Game.Store.RecordMatch(EBSMatchResult::Won, Measures());
	BS_TRUE("lecture seule", Game.Store.IsReadOnly());
	BS_TRUE("fichier intact", Disk.Files["profile.json"] == Text);
	BS_EQ("dit au lancement et à la fin de la partie", static_cast<int32>(Game.Said.size()), 2);
	Game.Store.BeginMatch(2, "arena_solo", "severe");
	Game.Store.RecordMatch(EBSMatchResult::Lost, Measures());
	BS_EQ("redit à chaque partie", static_cast<int32>(Game.Said.size()), 3);
	BS_PASS;
}

BS_TEST(FBSCoreIllTyped, "BestSlayer.Core.Profil.ChampsManquantsOuFaux")
{
	FBSMemoryDisk Disk;
	FBSSaveValue Odd = FBSSaveValue::Object();
	Odd.Set("schema_version", 3);
	Odd.Set("profile_id", 12);
	Odd.Set("stats", "rien");
	Odd.Set("history", FBSSaveValue::Object());
	Odd.Set("unlocks", 4);
	Odd.Set("champ_futur", "garde");
	Disk.Files["profile.json"] = BSSaveJson::Seal(Odd, true);
	FGame Game(Disk);
	Game.Store.BeginMatch(1, "arena_solo", "fantassin");
	Game.Store.RecordMatch(EBSMatchResult::Won, Measures());
	BS_EQ("compté", Game.Stat("won"), static_cast<int64>(1));
	BS_EQ("historique", Game.Store.Get()["history"].Num(), 1);
	BS_TRUE("champ inconnu gardé", OnDisk(Disk)["champ_futur"].AsText() == "garde");
	BS_PASS;
}

// --- Verrou ----------------------------------------------------------------------------------------------------------------

BS_TEST(FBSCoreLock, "BestSlayer.Core.Profil.VerrouEtLectureSeule")
{
	FBSMemoryDisk Disk;
	FGame First(Disk);
	First.Store.BeginMatch(42, "arena_solo", "severe");
	const std::string Marker = Disk.Files["match_in_progress.json"];
	const std::string Lock = Disk.Files["profile.lock"];
	Disk.Pid = 200;
	Disk.AlivePids = {100};
	{
		FGame Second(Disk);
		BS_TRUE("déjà ouvert", Second.Store.IsReadOnly());
		BS_EQ("annoncé", static_cast<int32>(Second.Said.size()), 1);
		Second.Store.BeginMatch(7, "arena_solo", "breche");
		Second.Store.RecordMatch(EBSMatchResult::Won, Measures());
		BS_FALSE("ne suspend pas", Second.Store.SaveSuspend(Suspended()));
		Second.Store.Close();
	}
	BS_TRUE("marqueur de l'autre jeu intact", Disk.Files["match_in_progress.json"] == Marker);
	BS_TRUE("verrou de l'autre jeu intact", Disk.Files["profile.lock"] == Lock);

	// Processus mort, puis numéro réutilisé par un autre programme : le verrou trop vieux ne bloque pas
	Disk.AlivePids.clear();
	{
		FGame Dead(Disk);
		BS_FALSE("processus mort", Dead.Store.IsReadOnly());
	}
	Disk.Files["profile.lock"] = "100 " + std::to_string(Disk.Now - FBSProfileStore::LockStaleS);
	Disk.AlivePids = {100};
	FGame Late(Disk);
	BS_FALSE("verrou périmé", Late.Store.IsReadOnly());
	Disk.Now += 60;
	Late.Store.TouchLock();
	BS_TRUE("battement", Disk.Files["profile.lock"] == "200 " + std::to_string(Disk.Now));

	// Jeu figé (veille) : un autre a pris la main
	Disk.Files["profile.lock"] = "300 " + std::to_string(Disk.Now);
	Disk.AlivePids = {300};
	Late.Store.TouchLock();
	BS_TRUE("cède", Late.Store.IsReadOnly());
	Late.Store.Close();
	BS_TRUE("verrou de l'autre gardé", Disk.Exists("profile.lock"));
	BS_PASS;
}

// --- Parties ------------------------------------------------------------------------------------------------------------------

BS_TEST(FBSCoreRecordOnce, "BestSlayer.Core.Profil.PartieCompteeUneFois")
{
	FBSMemoryDisk Disk;
	FGame Game(Disk);
	Game.Store.BeginMatch(BigSeed, "arena_solo_complete", "severe");
	BS_TRUE("ouverte", Game.Store.IsMatchOpen());
	BS_TRUE("marqueur", Disk.Exists("match_in_progress.json"));
	FBSMatchMeasures M = Measures("severe", 612.94);
	M.Seed = BigSeed;
	M.Mutators = {"double_boss"};
	Game.Reasons.clear();
	Game.Store.RecordMatch(EBSMatchResult::Won, M);
	Game.Store.RecordMatch(EBSMatchResult::Lost, M);
	BS_EQ("une partie", Game.Stat("played"), static_cast<int64>(1));
	BS_EQ("une écriture", static_cast<int32>(Game.Reasons.size()), 1);
	BS_FALSE("close", Game.Store.IsMatchOpen());
	BS_FALSE("marqueur effacé", Disk.Exists("match_in_progress.json"));
	const FBSSaveValue Entry = OnDisk(Disk)["history"].At(0);
	BS_EQ("graine exacte", Entry["seed"].AsInt(), BigSeed);
	BS_NEAR("durée au dixième", Entry["duration"].AsDouble(), 612.9, 1e-9);
	BS_TRUE("mode et mutateur", Entry["mode"].AsText() == "arena_solo_complete" && Entry["mutators"].ContainsText("double_boss"));
	const FBSProfileSummary S = Game.Store.Summary();
	BS_NEAR("meilleur temps", S.BestTime, 612.94, 1e-9);
	BS_EQ("or", S.GoldEarned, static_cast<int64>(20));
	BS_EQ("maîtrise", S.Pm, Game.Store.GetLastReport().Pm.Gained);
	BS_PASS;
}

BS_TEST(FBSCorePaceMark, "BestSlayer.Core.Profil.RecordEnJeuRalentiMarque")
{
	using namespace BSCoreTestData;
	FBSMemoryDisk Disk;
	FBSProfileStore Store(Disk, SaveConfig());
	Store.Load();
	int64 Seed = 100;
	const auto Win = [&Store, &Seed](double Seconds, double Pace)
	{
		FBSMatchMeasures M = Measures("fantassin", Seconds);
		M.Seed = ++Seed;
		M.Pace = Pace;
		Store.BeginMatch(M.Seed, "arena_solo", M.Hero);
		Store.RecordMatch(EBSMatchResult::Won, M);
		return Store.Summary();
	};
	FBSProfileSummary Now = Win(400.0, 0.8);
	BS_TRUE("premier record, ralenti : gardé avec sa marque", Now.BestTime == 400.0 && Now.BestPace == 0.8);
	Now = Win(500.0, 1.0);
	BS_TRUE("pleine vitesse : passe devant, sans marque", Now.BestTime == 500.0 && Now.BestPace == 1.0);
	Now = Win(300.0, 0.8);
	BS_TRUE("plus court mais ralenti : ne remplace pas", Now.BestTime == 500.0 && Now.BestPace == 1.0);
	Now = Win(450.0, 1.0);
	BS_TRUE("pleine vitesse, plus court : nouveau record", Now.BestTime == 450.0);
	BS_TRUE("le héros suit la même règle", Store.Get()["hero_stats"]["fantassin"]["best_time"].AsDouble() == 450.0);
	BS_PASS;
}

BS_TEST(FBSCoreRecordByLength, "BestSlayer.Core.Profil.UnRecordParLongueur")
{
	FBSMemoryDisk Disk;
	{
		FGame Game(Disk);
		int64 Seed = 200;
		const auto Play = [&Game, &Seed](const char* Mode, double Seconds, EBSMatchResult Result, double Pace = 1.0)
		{
			FBSMatchMeasures M = Measures("fantassin", Seconds);
			M.Seed = ++Seed;
			M.Pace = Pace;
			Game.Store.BeginMatch(M.Seed, Mode, M.Hero);
			Game.Store.RecordMatch(Result, M);
			return Game.Store.GetLastReport().Record;
		};
		// Partie courte d'abord : la complète n'a toujours aucun record
		FBSRunRecord Said = Play("arena_solo_tranche", 300.0, EBSMatchResult::Won);
		BS_TRUE("record de la courte, dit comme tel", Said.bShort && Said.bNew && Said.Time == 300.0);
		FBSProfileSummary Now = Game.Store.Summary();
		BS_TRUE("la complète n'en a pas", Now.ShortTime == 300.0 && Now.BestTime == 0.0);
		BS_TRUE("gains et statistiques gardés", Now.Played == 1 && Now.Won == 1 && Now.Kills > 0 && Now.TimePlayed == 300.0 && Now.Pm > 0 && Now.GoldEarned > 0);
		Said = Play("arena_solo_complete", 900.0, EBSMatchResult::Won);
		BS_TRUE("premier record de la complète, trois fois plus long", !Said.bShort && Said.bNew && Said.Time == 900.0);
		Said = Play("arena_solo_tranche", 200.0, EBSMatchResult::Won);
		Now = Game.Store.Summary();
		BS_TRUE("une courte ne bat jamais la complète", Said.bNew && Now.ShortTime == 200.0 && Now.BestTime == 900.0);
		Said = Play("arena_solo_tranche", 250.0, EBSMatchResult::Won);
		BS_TRUE("courte plus lente : son record reste à battre", Said.bShort && !Said.bNew && Said.Time == 200.0);
		Said = Play("arena_solo_complete", 100.0, EBSMatchResult::Lost);
		BS_TRUE("défaite : le record de sa longueur, inchangé", !Said.bShort && !Said.bNew && Said.Time == 900.0);
		(void)Play("arena_solo_tranche", 150.0, EBSMatchResult::Won, 0.8);
		BS_TRUE("ralentie : même règle dans chaque longueur", Game.Store.Summary().ShortTime == 200.0 && Game.Store.Summary().ShortPace == 1.0);
		const FBSSaveValue& Hero = Game.Store.Get()["hero_stats"]["fantassin"];
		BS_TRUE("le héros tient les deux aussi", Hero["best_time"].AsDouble() == 900.0 && Hero["best_time_short"].AsDouble() == 200.0);
		Game.Store.Close();
	}
	FGame Again(Disk);
	BS_TRUE("relus au lancement suivant", Again.Store.Summary().BestTime == 900.0 && Again.Store.Summary().ShortTime == 200.0);
	BS_PASS;
}

BS_TEST(FBSCoreRecordOldProfile, "BestSlayer.Core.Profil.AncienRecordALaPartieComplete")
{
	using namespace BSCoreTestData;
	FBSMemoryDisk Disk;
	Disk.Files["profile.json"] = BSCoreGodotGolden::ProfileFile;
	FBSProfileStore Store(Disk, SaveConfig());
	Store.Load();
	const FBSProfileSummary Old = Store.Summary();
	BS_TRUE("ancien record : à la partie complète, au centième près", Old.BestTime == 580.15 && Old.BestPace == 1.0 && Old.ShortTime == 0.0);
	BS_TRUE("rien d'autre de perdu", Old.Played == 7 && Old.Won == 4 && Old.Kills == 900 && Old.Pm == 455);
	BS_FALSE("aucune clé de plus tant qu'aucune courte n'est gagnée", Store.Get()["stats"].Has("best_time_short"));
	FBSMatchMeasures M = Measures("severe", 200.0);
	M.Seed = 77;
	Store.BeginMatch(M.Seed, "arena_solo_tranche", M.Hero);
	Store.RecordMatch(EBSMatchResult::Won, M);
	const FBSProfileSummary Now = Store.Summary();
	BS_TRUE("une courte s'ajoute, l'ancien record reste", Now.BestTime == 580.15 && Now.ShortTime == 200.0 && Now.Played == 8);
	BS_TRUE("chaque héros garde le sien", Store.Get()["hero_stats"]["severe"]["best_time"].AsDouble() == 612.94 && Store.Get()["hero_stats"]["breche"]["best_time"].AsDouble() == 598.349999);
	BS_PASS;
}

BS_TEST(FBSCoreHistory, "BestSlayer.Core.Profil.HistoriqueDeVingt")
{
	FBSMemoryDisk Disk;
	FGame Game(Disk);
	for (int32 I = 0; I < 25; ++I)
	{
		FBSMatchMeasures M = Measures();
		M.Seed = I;
		++Disk.Now;
		Game.Store.BeginMatch(I, "arena_solo", "fantassin");
		Game.Store.RecordMatch(EBSMatchResult::Lost, M);
	}
	BS_EQ("vingt", Game.Store.Get()["history"].Num(), 20);
	BS_EQ("la plus récente d'abord", Game.Store.Get()["history"].At(0)["seed"].AsInt(), static_cast<int64>(24));
	BS_EQ("toutes comptées", Game.Stat("played"), static_cast<int64>(25));
	BS_PASS;
}

BS_TEST(FBSCoreNotSolo, "BestSlayer.Core.Profil.HorsSoloRienEcrit")
{
	FBSMemoryDisk Disk;
	FGame Game(Disk);
	const int32 Writes = Disk.Writes;
	Game.Store.BeginMatch(1, "arena_coop", "severe");
	Game.Store.RecordMatch(EBSMatchResult::Won, Measures());
	BS_EQ("aucune écriture", Disk.Writes, Writes);
	BS_FALSE("pas ouverte", Game.Store.IsMatchOpen());
	BS_EQ("rien compté", Game.Stat("played"), static_cast<int64>(0));
	BS_PASS;
}

BS_TEST(FBSCoreAbandon, "BestSlayer.Core.Profil.JeuCoupeCompteDefaite")
{
	FBSMemoryDisk Disk;
	{
		FGame Game(Disk);
		Game.Store.BeginMatch(BigSeed, "arena_solo", "severe");
	}
	{
		FGame Game(Disk);
		BS_EQ("abandon", Game.Stat("abandoned"), static_cast<int64>(1));
		BS_EQ("défaite", Game.Stat("lost"), static_cast<int64>(1));
		BS_EQ("graine", Game.Store.Get()["history"].At(0)["seed"].AsInt(), BigSeed);
	}
	{
		FGame Game(Disk);
		BS_EQ("une seule fois", Game.Stat("abandoned"), static_cast<int64>(1));
		// Partie bien comptée, mais l'effacement du marqueur a échoué juste avant l'arrêt
		Game.Store.BeginMatch(9, "arena_solo", "severe");
		Disk.FailRemove = {"match_in_progress.json"};
		Game.Store.RecordMatch(EBSMatchResult::Won, Measures("severe"));
		Disk.FailRemove.clear();
		BS_TRUE("marqueur resté", Disk.Exists("match_in_progress.json"));
	}
	FGame Game(Disk);
	BS_EQ("victoire non doublée d'un abandon", Game.Stat("abandoned"), static_cast<int64>(1));
	BS_EQ("deux parties", Game.Stat("played"), static_cast<int64>(2));
	BS_PASS;
}

BS_TEST(FBSCoreWriteFailures, "BestSlayer.Core.Profil.PannesDEcriture")
{
	FBSMemoryDisk Disk;
	FGame Game(Disk);
	const std::string Before = Disk.Files["profile.json"];
	Disk.FailWrite = {"profile.json.tmp"};
	Game.Store.BeginMatch(1, "arena_solo", "severe");
	Game.Store.RecordMatch(EBSMatchResult::Won, Measures("severe"));
	BS_EQ("signalé", Game.Failures, 1);
	BS_TRUE("ancien fichier intact", Disk.Files["profile.json"] == Before);
	BS_TRUE("le marqueur porte le vrai résultat", Disk.Files["match_in_progress.json"].find("\"won\"") != std::string::npos);
	Disk.FailWrite.clear();

	Disk.TruncateAt = 40;
	BS_FALSE("écriture tronquée refusée", Game.Store.Save("test"));
	BS_TRUE("toujours intact", Disk.Files["profile.json"] == Before);
	Disk.TruncateAt = -1;

	Disk.FailRemove = {"profile.json", "profile.json.bak1"};
	Disk.FailRename = {"profile.json", "profile.json.bak1"};
	Game.Reasons.clear();
	BS_FALSE("cible verrouillée", Game.Store.Save("test"));
	BS_EQ("aucun succès annoncé", static_cast<int32>(Game.Reasons.size()), 0);
	Disk.FailRemove.clear();
	Disk.FailRename.clear();
	BS_TRUE("reprise", Game.Store.Save("test"));
	BS_EQ("la victoire n'est pas perdue", OnDisk(Disk)["stats"]["won"].AsInt(), static_cast<int64>(1));
	BS_PASS;
}

BS_TEST(FBSCoreWinSurvives, "BestSlayer.Core.Profil.VictoireGardeeMalgreLaPanne")
{
	// La victoire tombe pendant que profile.json est tenu, puis le joueur quitte et relance
	for (const bool bHeldAtClose : {false, true})
	{
		FBSMemoryDisk Disk;
		std::string Backup;
		{
			FGame Game(Disk);
			Game.Store.SelectHero("severe");
			Backup = Disk.Files["profile.json.bak1"];
			Game.Store.BeginMatch(1, "arena_solo", "severe");
			Disk.FailRemove = {"profile.json"};
			Game.Store.RecordMatch(EBSMatchResult::Won, Measures("severe"));
			Game.Store.TouchLock();
			Game.Store.TouchLock();
			BS_EQ("une seule plainte", Game.Failures, 1);
			BS_TRUE("les reprises n'usent pas les secours", Disk.Files["profile.json.bak1"] == Backup);
			if (!bHeldAtClose)
			{
				Disk.FailRemove.clear();
			}
			Game.Store.Close();
			BS_EQ("annoncé quand c'est réparé", static_cast<int32>(Game.Said.size()), bHeldAtClose ? 0 : 1);
		}
		Disk.FailRemove.clear();
		FGame Game(Disk);
		BS_EQ("gagnée", Game.Stat("won"), static_cast<int64>(1));
		BS_EQ("aucun abandon", Game.Stat("abandoned"), static_cast<int64>(0));
		BS_EQ("rien à dire", static_cast<int32>(Game.Said.size()), 0);
		BS_EQ("sur le disque", OnDisk(Disk)["stats"]["won"].AsInt(), static_cast<int64>(1));
		BS_FALSE("rien ne traîne", Disk.Exists("profile.json.tmp") || Disk.Exists("profile.json.prev"));
	}
	// Disque plein jusqu'au bout : la partie est perdue, mais pas comptée comme une défaite
	FBSMemoryDisk Disk;
	{
		FGame Game(Disk);
		Game.Store.BeginMatch(1, "arena_solo", "severe");
		Disk.FailWrite = {"profile.json.tmp"};
		Game.Store.RecordMatch(EBSMatchResult::Won, Measures("severe"));
		Game.Store.Close();
	}
	Disk.FailWrite.clear();
	FGame Game(Disk);
	BS_EQ("comptée grâce au marqueur", Game.Stat("won"), static_cast<int64>(1));
	BS_EQ("aucune défaite inventée", Game.Stat("lost"), static_cast<int64>(0));
	BS_EQ("mesures comprises", Game.Stat("kills"), static_cast<int64>(Measures("severe").Kills));
	BS_FALSE("marqueur rendu", Disk.Exists("match_in_progress.json"));
	BS_PASS;
}

BS_TEST(FBSCoreSpareTemp, "BestSlayer.Core.Profil.RepriseSansEcraserLaBonneCopie")
{
	FBSMemoryDisk Disk;
	{
		FGame Game(Disk);
		Game.Store.BeginMatch(1, "arena_solo", "severe");
		Disk.FailRemove = {"profile.json"};
		Game.Store.RecordMatch(EBSMatchResult::Won, Measures("severe"));
		Disk.TruncateAt = 40;   // disque plein à la reprise, puis plantage
		Game.Store.TouchLock();
		Disk.TruncateAt = -1;
	}
	Disk.FailRemove.clear();
	Disk.Files.erase("match_in_progress.json");
	FGame Game(Disk);
	BS_EQ("la copie d'attente a suffi", Game.Stat("won"), static_cast<int64>(1));
	BS_FALSE("rien ne traîne", Disk.Exists("profile.json.tmp") || Disk.Exists("profile.json.tmp2"));
	BS_PASS;
}

BS_TEST(FBSCoreNextMatchMarker, "BestSlayer.Core.Profil.ReprisePendantLaPartieSuivante")
{
	FBSMemoryDisk Disk;
	{
		FGame Game(Disk);
		Game.Store.BeginMatch(1, "arena_solo", "severe");
		Disk.FailRemove = {"profile.json"};
		Game.Store.RecordMatch(EBSMatchResult::Won, Measures("severe"));
		Disk.FailRemove.clear();
		Disk.Now += 60;
		Game.Store.BeginMatch(2, "arena_solo", "severe");
		Game.Store.TouchLock();
		BS_EQ("la première est écrite", OnDisk(Disk)["stats"]["won"].AsInt(), static_cast<int64>(1));
		BS_TRUE("la seconde reste marquée", Disk.Exists("match_in_progress.json"));
	}
	FGame Game(Disk);
	BS_EQ("quittée en route : abandon", Game.Stat("abandoned"), static_cast<int64>(1));
	BS_EQ("la victoire reste", Game.Stat("won"), static_cast<int64>(1));
	BS_PASS;
}

BS_TEST(FBSCoreRetake, "BestSlayer.Core.Profil.LectureSeulePassagere")
{
	// Jeu planté dont le processus traîne, ou profil tenu au lancement : la session se rattrape dès que c'est libre
	for (int32 Case = 0; Case < 4; ++Case)
	{
		const bool bLock = Case < 2;
		const bool bFreedBefore = Case % 2 == 0;
		FBSMemoryDisk Disk;
		{
			FGame First(Disk);
			First.Store.Unlock("severe");
			First.Store.Close();
		}
		const auto Release = [&Disk]() { Disk.AlivePids.clear(); Disk.FailRead.clear(); };
		if (bLock)
		{
			Disk.Files["profile.lock"] = "300 " + std::to_string(Disk.Now);
			Disk.AlivePids = {300};
		}
		else
		{
			Disk.FailRead = {"profile.json"};
		}
		{
			FGame Game(Disk);
			BS_TRUE("lecture seule", Game.Store.IsReadOnly());
			Game.Store.TouchLock();
			BS_EQ("les essais ne se répètent pas à l'écran", static_cast<int32>(Game.Said.size()), 1);
			Game.Store.SelectHero("severe");
			Game.Store.MarkGuideSeen("essai");
			Game.Store.BeginMatch(5, "arena_solo", "severe");
			if (bFreedBefore)
			{
				Release();
			}
			Game.Store.RecordMatch(EBSMatchResult::Won, Measures("severe"));
			BS_EQ("bilan de la partie", Game.Store.GetLastReport().bValid, true);
			BS_EQ("en attente si c'est encore tenu", Game.Store.HasUnkeptMatches(), !bFreedBefore);
			Release();
			Game.Store.TouchLock();
			BS_FALSE("de nouveau à lui", Game.Store.IsReadOnly() || Game.Store.HasUnkeptMatches());
			BS_EQ("une seule fois", Game.Stat("won"), static_cast<int64>(1));
			Game.Store.Close();
		}
		FGame Next(Disk);
		BS_EQ("gardée", Next.Stat("won"), static_cast<int64>(1));
		BS_EQ("rien d'autre", Next.Stat("played"), static_cast<int64>(1));
		BS_TRUE("déblocages gardés", Next.Store.IsUnlocked("severe"));
		BS_TRUE("choix gardés", Next.Store.SelectedHero() == "severe" && Next.Store.IsGuideSeen("essai"));
	}
	BS_PASS;
}

BS_TEST(FBSCoreRetakeBeforeNext, "BestSlayer.Core.Profil.LibereJusteAvantLaPartieSuivante")
{
	for (const bool bLock : {true, false})
	{
		FBSMemoryDisk Disk;
		{
			FGame First(Disk);
			First.Store.Close();
		}
		Disk.AlivePids = {300};
		if (bLock) { Disk.Files["profile.lock"] = "300 " + std::to_string(Disk.Now); }
		else { Disk.FailRead = {"profile.json"}; }
		{
			FGame Game(Disk);
			Game.Store.BeginMatch(1, "arena_solo", "severe");
			Game.Store.RecordMatch(EBSMatchResult::Won, Measures("severe"));
			Disk.AlivePids.clear();
			Disk.FailRead.clear();
			Disk.Now += 10;
			Game.Store.BeginMatch(2, "arena_solo", "severe");   // puis plantage
		}
		FGame Next(Disk);
		BS_EQ("victoire gardée", Next.Stat("won"), static_cast<int64>(1));
		BS_EQ("partie coupée comptée", Next.Stat("abandoned"), static_cast<int64>(1));
	}
	BS_PASS;
}

BS_TEST(FBSCoreLateImport, "BestSlayer.Core.Profil.ImportGodotRattrape")
{
	FBSMemoryDisk Other;
	{
		FGame Godot(Other);
		Godot.Store.BeginMatch(1, "arena_solo", "severe");
		Godot.Store.RecordMatch(EBSMatchResult::Won, Measures("severe"));
	}
	const std::string Text = Other.Files["profile.json"];
	FBSMemoryDisk Disk;
	{
		FGame First(Disk);   // profil Godot tenu ce jour-là
		First.Store.SelectHero("fantassin");
		First.Store.Close();
	}
	{
		FGame Second(Disk, false);
		Second.Store.Load(&Text);
		BS_EQ("repris au lancement suivant", Second.Stat("won"), static_cast<int64>(1));
		Second.Store.BeginMatch(2, "arena_solo", "severe");
		Second.Store.RecordMatch(EBSMatchResult::Lost, Measures("severe"));
		Second.Store.Close();
	}
	FGame Third(Disk, false);
	Third.Store.Load(&Text);
	BS_EQ("jamais deux fois", Third.Stat("played"), static_cast<int64>(2));
	BS_PASS;
}

BS_TEST(FBSCoreMissingMeta, "BestSlayer.Core.Profil.DonneesDuJeuManquantes")
{
	FBSMemoryDisk Disk;
	{
		FGame Game(Disk);
		Game.Store.Close();
	}
	const std::string Good = Disk.Files["profile.json"];
	FBSProfileStore Bare(Disk, FBSProfileConfig());
	std::vector<FString> Told;
	Bare.OnNotice = [&Told](const FString& Line) { Told.push_back(Line); };
	Bare.Load();
	Bare.SelectHero("severe");
	Bare.TouchLock();
	Bare.BeginMatch(1, "arena_solo", "severe");
	Bare.RecordMatch(EBSMatchResult::Won, Measures("severe"));
	BS_TRUE("dit au lancement et en fin de partie", Told.size() == 2 && Told.back().Contains(TEXT("non enregistrée")));
	BS_TRUE("objectifs du joueur protégés", Bare.IsReadOnly() && Disk.Files["profile.json"] == Good);
	BS_PASS;
}

BS_TEST(FBSCoreReplaceCut, "BestSlayer.Core.Profil.CoupureAuMilieuDuRemplacement")
{
	FBSMemoryDisk Disk;
	{
		FGame Game(Disk);
		Game.Store.SelectHero("severe");
		Game.Store.Close();
	}
	const std::string Good = Disk.Files["profile.json"];
	Disk.Files.erase("profile.json");
	Disk.Files["profile.json.prev"] = Good;
	Break(Disk, "profile.json.tmp");
	{
		FGame Game(Disk);
		BS_TRUE("ancien profil remis", Game.Store.SelectedHero() == "severe" && Game.Said.empty());
		Game.Store.Close();
	}
	// Le même, mais tenu au lancement : ni secours présenté comme « abîmé », ni ancien profil effacé
	Disk.Files["profile.json.prev"] = Good;
	Disk.Files.erase("profile.json");
	Disk.Files["profile.json.bak1"] = Good;
	Disk.FailRemove = {"profile.json.prev"};
	{
		FGame Game(Disk);
		Game.Store.SelectHero("breche");
		BS_TRUE("rien d'écrit", Game.Store.IsReadOnly() && Disk.Files["profile.json.prev"] == Good && !Disk.Exists("profile.json"));
		Disk.FailRemove.clear();
		Game.Store.TouchLock();
		BS_TRUE("repris une fois libre", !Game.Store.IsReadOnly() && Disk.Exists("profile.json"));
		Game.Store.Close();
	}
	// Un « .tmp » d'un autre profil, ou plus ancien, ne remplace rien
	Disk.Files["profile.json.tmp"] = Disk.Files["profile.json.bak1"];
	FGame Game(Disk);
	BS_TRUE("plus ancien ignoré", Game.Store.Get()["selected_hero"].AsText() == "breche" && Game.Reasons.empty());
	Game.Store.SelectHero("severe");
	BS_TRUE("ni à la sauvegarde suivante", OnDisk(Disk)["selected_hero"].AsText() == "severe");
	BS_PASS;
}

BS_TEST(FBSCorePendingWins, "BestSlayer.Core.Profil.VictoiresEnAttenteEnchainees")
{
	// Disque plein : deux victoires ne vivent que dans le marqueur, puis plantage, partie coupée ou partie suspendue
	for (const bool bSuspend : {false, true})
	{
		FBSMemoryDisk Disk;
		{
			FGame Game(Disk);
			Disk.FailWrite = {"profile.json.tmp"};
			for (int32 K = 0; K < 2; ++K)
			{
				Disk.Now += 60;
				Game.Store.BeginMatch(K, "arena_solo", "severe");
				Game.Store.RecordMatch(EBSMatchResult::Won, Measures("severe"));
			}
			Disk.Now += 60;
			Game.Store.BeginMatch(9, "arena_solo", "severe");
			BS_TRUE("suspendue", !bSuspend || Game.Store.SaveSuspend(Suspended()));
		}
		Disk.FailWrite.clear();
		FGame Game(Disk);
		BS_EQ("les deux victoires", Game.Stat("won"), static_cast<int64>(2));
		BS_EQ("la troisième seulement si elle est coupée", Game.Stat("abandoned"), static_cast<int64>(bSuspend ? 0 : 1));
		BS_TRUE("suspension intacte", Game.Store.HasSuspend() == bSuspend);
		BS_FALSE("marqueur rendu", Disk.Exists("match_in_progress.json"));
	}
	// Disque rétabli entre deux parties : la victoire s'écrit avant que la suivante commence
	FBSMemoryDisk Disk;
	FGame Game(Disk);
	Disk.FailWrite = {"profile.json.tmp"};
	Game.Store.BeginMatch(1, "arena_solo", "severe");
	Game.Store.RecordMatch(EBSMatchResult::Won, Measures("severe"));
	Disk.FailWrite.clear();
	Game.Store.BeginMatch(2, "arena_solo", "severe");
	BS_EQ("écrite", OnDisk(Disk)["stats"]["won"].AsInt(), static_cast<int64>(1));
	BS_PASS;
}

BS_TEST(FBSCoreOnlyTemp, "BestSlayer.Core.Profil.SeuleLaCopieDAttenteEstBonne")
{
	FBSMemoryDisk Disk;
	{
		FGame Game(Disk);
		Game.Store.BeginMatch(1, "arena_solo", "severe");
		Game.Store.RecordMatch(EBSMatchResult::Won, Measures("severe"));
		Game.Store.Close();
	}
	Disk.Files["profile.json.tmp"] = Disk.Files["profile.json"];
	for (const char* Name : {"profile.json", "profile.json.bak1", "profile.json.bak2", "profile.json.bak3"})
	{
		Break(Disk, Name);
	}
	FGame Game(Disk);
	BS_EQ("victoire gardée", Game.Stat("won"), static_cast<int64>(1));
	Game.Store.SelectHero("severe");
	BS_EQ("et sur le disque", OnDisk(Disk)["stats"]["won"].AsInt(), static_cast<int64>(1));
	BS_PASS;
}

BS_TEST(FBSCoreFrozenMidMatch, "BestSlayer.Core.Profil.JeuFigeEnPleinePartie")
{
	// A se fige en jouant ; B s'ouvre, joue ou non ; A gagne avant ou après la fermeture de B
	for (int32 Case = 0; Case < 4; ++Case)
	{
		const bool bOtherPlays = Case % 2 == 1;
		const bool bWinsFirst = Case >= 2;
		FBSMemoryDisk Disk;
		FGame Frozen(Disk);
		Frozen.Store.BeginMatch(1, "arena_solo", "severe");
		Disk.Now += FBSProfileStore::LockStaleS + 1;
		Disk.AlivePids = {100, 200};
		Disk.Pid = 200;
		{
			FGame Other(Disk);
			BS_EQ("pas d'abandon inventé", Other.Stat("played"), static_cast<int64>(0));
			if (bOtherPlays)
			{
				Other.Store.BeginMatch(2, "arena_solo", "severe");
				Other.Store.RecordMatch(EBSMatchResult::Lost, Measures("severe"));
			}
			if (bWinsFirst)
			{
				Disk.Pid = 100;
				Frozen.Store.TouchLock();
				Frozen.Store.RecordMatch(EBSMatchResult::Won, Measures("severe"));
				Disk.Pid = 200;
			}
			Other.Store.Close();
		}
		Disk.AlivePids = {100};
		Disk.Pid = 100;
		if (bWinsFirst)
		{
			Frozen.Store.TouchLock();
		}
		else
		{
			Frozen.Store.RecordMatch(EBSMatchResult::Won, Measures("severe"));
		}
		Frozen.Store.Close();
		FGame Next(Disk);
		BS_EQ("une victoire", Next.Stat("won"), static_cast<int64>(1));
		BS_EQ("aucun abandon", Next.Stat("abandoned"), static_cast<int64>(0));
		BS_EQ("chacune une fois", Next.Stat("played"), static_cast<int64>(bOtherPlays ? 2 : 1));
	}
	BS_PASS;
}

BS_TEST(FBSCoreCrashEverywhere, "BestSlayer.Core.Profil.PlantageApresChaqueEcriture")
{
	// Deux victoires, fichier du profil tenu pendant la première ; plantage après chaque opération, puis pendant la reprise
	int32 Runs = 0;
	for (int32 CrashIn = 0; CrashIn < 200; ++CrashIn)
	{
		bool bCrashed = false;
		for (const int32 CrashAgain : {-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 14})
		{
			for (const bool bHeld : {false, true})
			{
				FBSMemoryDisk Disk;
				{
					FGame First(Disk);
					First.Store.Unlock("severe");
					First.Store.Close();
				}
				int32 Begun = 0;
				int32 Won = 0;
				Disk.CrashIn = CrashIn;
				{
					FGame Game(Disk);
					for (int32 K = 0; K < 2 && Disk.CrashIn != 0; ++K)
					{
						Disk.Now += 60;
						Disk.FailRemove = bHeld && K == 0 ? std::vector<std::string>{"profile.json"} : std::vector<std::string>();
						++Begun;
						Game.Store.BeginMatch(K, "arena_solo", "severe");
						if (Disk.CrashIn != 0)
						{
							Game.Store.RecordMatch(EBSMatchResult::Won, Measures("severe"));
							Won += Disk.CrashIn != 0 ? 1 : 0;
						}
					}
				}
				bCrashed |= Disk.CrashIn == 0;
				Disk.FailRemove.clear();
				Disk.CrashIn = CrashAgain;
				{
					FGame Again(Disk);
				}
				Disk.CrashIn = -1;
				FGame Last(Disk);
				++Runs;
				BS_TRUE("aucune victoire perdue", Last.Stat("won") >= Won);
				BS_TRUE("aucune partie doublée", Last.Stat("played") <= Begun);
				BS_EQ("rien d'inventé", Last.Stat("won") + Last.Stat("abandoned"), Last.Stat("played"));
				BS_TRUE("déblocage gardé", Last.Store.IsUnlocked("severe"));
				BS_TRUE("relu par le jeu", OnDisk(Disk)["stats"]["won"].AsInt() == Last.Stat("won"));
			}
		}
		if (!bCrashed)
		{
			break;
		}
	}
	BS_TRUE("la partie entière a été coupée partout", Runs > 300 && Runs < 5000);
	BS_PASS;
}

BS_TEST(FBSCoreFrozenGame, "BestSlayer.Core.Profil.JeuFigeNEcrasePasLAutre")
{
	for (const bool bHeartbeatFirst : {false, true})
	{
		FBSMemoryDisk Disk;
		FGame Frozen(Disk);
		Disk.Now += FBSProfileStore::LockStaleS + 1;
		Disk.AlivePids = {100};
		Disk.Pid = 200;
		{
			FGame Other(Disk);
			Other.Store.BeginMatch(2, "arena_solo", "severe");
			Other.Store.RecordMatch(EBSMatchResult::Won, Measures("severe"));
			Other.Store.Close();
		}
		Disk.Pid = 100;
		if (bHeartbeatFirst)
		{
			Frozen.Store.TouchLock();
		}
		else
		{
			Frozen.Store.SelectHero("fantassin");
			Frozen.Store.MarkGuideSeen("essai");
			BS_TRUE("lecture seule, et dit une fois", Frozen.Store.IsReadOnly() && Frozen.Said.size() == 1);
		}
		BS_EQ("la victoire de l'autre reste", OnDisk(Disk)["stats"]["won"].AsInt(), static_cast<int64>(1));
		Frozen.Store.BeginMatch(3, "arena_solo", "severe");
		Frozen.Store.RecordMatch(EBSMatchResult::Won, Measures("severe"));
		BS_EQ("les deux victoires, une fois l'autre fermé", OnDisk(Disk)["stats"]["won"].AsInt(), static_cast<int64>(2));
	}
	// Verrou effacé à la main, personne d'autre n'a écrit : le jeu continue
	FBSMemoryDisk Disk;
	FGame Game(Disk);
	Disk.Files.erase("profile.lock");
	Game.Store.SelectHero("severe");
	Game.Store.TouchLock();
	BS_TRUE("toujours le sien", !Game.Store.IsReadOnly() && Disk.Exists("profile.lock"));
	BS_PASS;
}

// --- Choix du joueur ------------------------------------------------------------------------------------------------------

BS_TEST(FBSCoreChoices, "BestSlayer.Core.Profil.ChoixDuJoueur")
{
	FBSMemoryDisk Disk;
	{
		FGame Game(Disk);
		Game.Store.SelectHero("severe");
		Game.Store.EquipTitle("title_fleau");
		BS_TRUE("titre non possédé refusé", Game.Store.Summary().Title.empty());
		Game.Store.MarkGuideSeen("pvp.debordement.defend");
		FBSSaveValue Launch = FBSSaveValue::Object();
		Launch.Set("map", "radome");
		Launch.Set("difficulty", "difficile");
		Game.Store.RememberLaunch(Launch);
		const int32 Writes = Disk.Writes;
		Game.Store.SelectHero("severe");
		Game.Store.MarkGuideSeen("pvp.debordement.defend");
		Game.Store.RememberLaunch(Launch);
		BS_EQ("rien de neuf, rien d'écrit", Disk.Writes, Writes);
		Game.Store.Close();
	}
	FGame Game(Disk);
	BS_TRUE("héros", Game.Store.SelectedHero() == "severe");
	BS_TRUE("guide", Game.Store.IsGuideSeen("pvp.debordement.defend"));
	BS_TRUE("dernière partie", Game.Store.Get()["last_launch"]["map"].AsText() == "radome");
	BS_PASS;
}

// --- Suspension ----------------------------------------------------------------------------------------------------------------

BS_TEST(FBSCoreSuspend, "BestSlayer.Core.Suspension.RepriseUneFois")
{
	FBSMemoryDisk Disk;
	{
		FGame Game(Disk);
		Game.Store.BeginMatch(BigSeed, "arena_solo_complete", "severe");
		BS_TRUE("gardée", Game.Store.SaveSuspend(Suspended()));
		BS_FALSE("plus en cours", Disk.Exists("match_in_progress.json"));
		Game.Store.Close();
	}
	{
		FGame Game(Disk);
		BS_EQ("pas un abandon", Game.Stat("played"), static_cast<int64>(0));
		BS_EQ("vague affichée", Game.Store.SuspendInfo()["wave"].AsInt(), static_cast<int64>(7));
		const FBSSaveValue Back = Game.Store.ReadSuspend();
		BS_TRUE("plantage au chargement : toujours là", Game.Store.HasSuspend() && !Disk.Exists("match_in_progress.json"));
		BS_TRUE("premier pas", Game.Store.StartSuspend());
		BS_EQ("graine exacte", Back["seed"].AsInt(), BigSeed);
		BS_FALSE("supprimée", Game.Store.HasSuspend());
		BS_TRUE("de nouveau en cours", Disk.Exists("match_in_progress.json"));
		BS_TRUE("une seule fois", Game.Store.ReadSuspend().IsNull() && !Game.Store.StartSuspend());
	}
	FGame Game(Disk);
	BS_EQ("plantage après reprise : abandon", Game.Stat("abandoned"), static_cast<int64>(1));
	BS_PASS;
}

BS_TEST(FBSCoreSuspendRefused, "BestSlayer.Core.Suspension.Refusee")
{
	const auto Prepare = [](FBSMemoryDisk& Disk)
	{
		FGame Game(Disk);
		Game.Store.BeginMatch(BigSeed, "arena_solo", "severe");
		Game.Store.SaveSuspend(Suspended());
		Game.Store.Close();
	};
	{
		FBSMemoryDisk Disk;
		Prepare(Disk);
		std::string& Text = Disk.Files["suspend.json"];
		Text.replace(Text.find("\"wave\":7"), 8, "\"wave\":19");
		FGame Game(Disk);
		BS_TRUE("modifiée", Game.Store.ReadSuspend().IsNull());
		BS_EQ("défaite", Game.Stat("abandoned"), static_cast<int64>(1));
		BS_EQ("graine du fichier", Game.Store.Get()["history"].At(0)["seed"].AsInt(), BigSeed);
		BS_EQ("expliquée", static_cast<int32>(Game.Said.size()), 1);
	}
	{
		FBSMemoryDisk Disk;
		Prepare(Disk);
		FBSProfileConfig Other = SaveConfig();
		Other.ContentHash = "autres données";
		FBSProfileStore Store(Disk, Other);
		Store.Load();
		BS_TRUE("mise à jour du jeu", Store.IsSuspendOutdated() && Store.ReadSuspend().IsNull() && Store.HasSuspend());
		Store.AbandonSuspend();
		BS_FALSE("effacée par la partie suivante", Store.HasSuspend());
		BS_EQ("jamais un abandon", Store.Get()["stats"]["abandoned"].AsInt(), static_cast<int64>(0));
	}
	{
		FBSMemoryDisk Disk;
		Prepare(Disk);
		Disk.FailRemove = {"suspend.json"};
		FGame Game(Disk);
		BS_TRUE("fichier bloqué : pas de reprise sans fin", !Game.Store.StartSuspend());
		BS_TRUE("toujours là", Game.Store.HasSuspend() && !Disk.Exists("match_in_progress.json"));
		BS_EQ("pas comptée", Game.Stat("played"), static_cast<int64>(0));
		Disk.FailRemove.clear();
		Game.Store.AbandonSuspend();
		BS_EQ("renoncer : défaite", Game.Stat("lost"), static_cast<int64>(1));
		BS_FALSE("fichier parti", Game.Store.HasSuspend());
	}
	{
		// Fichier tenu par un antivirus : ni abîmé, ni perdu
		FBSMemoryDisk Disk;
		Prepare(Disk);
		FGame Game(Disk);
		Disk.FailRead = {"suspend.json"};
		BS_TRUE("illisible pour l'instant", Game.Store.ReadSuspend().IsNull() && Game.Store.HasSuspend());
		BS_EQ("pas comptée", Game.Stat("abandoned"), static_cast<int64>(0));
		Disk.FailRead.clear();
		BS_TRUE("puis rendue", Game.Store.ReadSuspend().IsObject());
		// Une seconde partie suspendue par-dessus : la première compte
		Game.Store.BeginMatch(3, "arena_solo", "severe");
		BS_TRUE("remplacée", Game.Store.SaveSuspend(Suspended()));
		BS_EQ("l'ancienne est un abandon", Game.Stat("abandoned"), static_cast<int64>(1));
	}
	{
		FBSMemoryDisk Disk;
		FGame Game(Disk);
		Game.Store.BeginMatch(3, "arena_solo", "severe");
		Disk.FailRename = {"suspend.json"};
		BS_FALSE("échec annoncé", Game.Store.SaveSuspend(Suspended()));
		BS_TRUE("la partie continue", Disk.Exists("match_in_progress.json") && Game.Store.IsMatchOpen());
		BS_TRUE("dit tel quel, sans promettre un nouvel essai", Game.Said.size() == 1 && Game.Failures == 0);
	}
	BS_PASS;
}

BS_TEST(FBSCoreRunSave, "BestSlayer.Core.Suspension.PartieEntiere")
{
	FBSRunSave Run;
	Run.Seed = BigSeed;
	Run.Mode = "arena_solo_complete";
	Run.Hero = "severe";
	Run.Map = "radome";
	Run.Difficulty = "difficile";
	Run.Rng.Master = 0xF123456789ABCDEFULL;
	Run.Rng.Streams.Add(FBSRngSnapshot::FStreamState{TEXT("loot:1"), 0xFFFFFFFFFFFFFFFFULL});
	Run.Rng.Streams.Add(FBSRngSnapshot::FStreamState{TEXT("waves"), 12});
	FBSRngSnapshot::FUniqueEntry Names;
	Names.Key = TEXT("uniques:1");
	Names.State.Count = 2;
	Names.State.UsedNames.Add(TEXT("Éclat"));
	Run.Rng.Uniques.Add(Names);
	Run.Waves.Wave = 7;
	Run.Waves.MidIndex = 1;
	Run.Waves.bAfterBoss = true;
	Run.Waves.Streak.NormalStreak = 3;
	Run.Waves.Streak.bLastSpecial = true;
	Run.Waves.AnchorCursor = 5;
	Run.Waves.NextGroup = 41;
	Run.Waves.PreviousGates = {1, 3};
	Run.Waves.NextGates = {0, 2};
	Run.Ticks = 18123;
	Run.Kills = 88;
	Run.DamageDealt = 54321;
	Run.DamageSources = {{"attack", 1200.5}, {"skill", 300.0}};
	Run.RespawnsUsed = 1;
	Run.RerollsUsed = 2;
	Run.MaxStreak = 31;
	Run.BossesKilled = 1;
	Run.BestBossTime = 47.3;
	Run.Mutators = {"double_boss"};
	Run.UsedBosses = {"crapaud"};
	Run.Player.Health = 83.25;
	Run.Player.Level = 9;
	Run.Player.Xp = 140;
	Run.Player.Ultimate = 0.5;
	Run.Player.SkillCooldown = 2.75;
	Run.Player.BreathKillsLeft = 12;
	Run.Player.GuardArmor = 15.0;
	Run.Player.PityMisses = 3;
	Run.FinalBoss = "grand_recycleur";
	Run.DamageTaken = 712;
	Run.LootRng = Run.Rng;
	Run.LootRng.Streams[1].Key = TEXT("drops:1");
	FBSRunOfferSave Card;
	Card.Level = 9;
	Run.Offers.Add(Card);
	Card.Level = 0;
	Card.MinRarity = TEXT("rare");
	Run.Offers.Add(Card);
	Run.Habits.Clock = 301.5;
	FBSBossMemorySave::FSeat Seat;
	Seat.Slot = 1;
	Seat.Counts = {0.0, 4.25, 0.0, 0.0, 1.0};
	Seat.Announced = {1};
	Run.Habits.Seats.Add(Seat);
	FBSItemDef Item;
	Item.Id = TEXT("unique:1:1");
	Item.Name = TEXT("Éclat");
	Item.Rarity = TEXT("unique");
	Item.Description = TEXT("Test");
	Item.Stats.Add(FBSItemStat{TEXT("damage"), 0.1});
	Item.Budget = 14;
	Run.Player.Items.Add(Item);
	Run.Wallet.Amounts.Add(FBSResourceAmount{TEXT("gold"), 320});
	Run.Wallet.Earned.Add(FBSResourceAmount{TEXT("gold"), 512});
	Run.Forge.Tracks.Add(FBSForgeSnapshot::FTrack{TEXT("power"), 2});
	Run.Forge.Mutations.Add(TEXT("double"));
	Run.Forge.Enchants.Add(FBSForgeSnapshot::FEnchant{TEXT("a"), TEXT("b"), TEXT("rare")});
	FBSForgeSnapshot::FOffer Offer;
	Offer.ItemId = TEXT("c");
	Offer.Choices.Add(TEXT("d"));
	Run.Forge.Offers.Add(Offer);
	Run.Forge.Rerolls = 3;
	Run.Forge.Debts = 1;
	Run.Forge.Burned.Add(TEXT("cadence_commun"));
	Run.Forge.Gifts.Add(TEXT("geste_braise_cadence"));
	Run.Pacts.Add(FBSPactCount{1, 2});
	Run.Rift.Opened = 1;
	Run.Rift.Dry = 2;
	Run.Rift.LastWave = 6;
	Run.Traps = "2:28:65,0,3;-32,56,1|1:28:0,105,7";

	// Aller-retour par un vrai fichier, puis réécriture identique : aucun champ perdu
	FBSMemoryDisk Disk;
	FGame Game(Disk);
	Game.Store.BeginMatch(Run.Seed, Run.Mode, Run.Hero);
	BS_TRUE("gardée", Game.Store.SaveSuspend(BSRunSave::Encode(Run)));
	FBSRunSave Back;
	BS_TRUE("relue", BSRunSave::Decode(Game.Store.ReadSuspend(), Back));
	BS_TRUE("identique", Sorted(BSRunSave::Encode(Back)) == Sorted(BSRunSave::Encode(Run)));
	BS_TRUE("hasard exact", Back.Rng.Master == Run.Rng.Master && Back.Rng.Streams[0].State == Run.Rng.Streams[0].State);
	BS_TRUE("nom d'Unique", Back.Rng.Uniques[0].State.UsedNames[0] == FString(TEXT("Éclat")));
	BS_NEAR("PV", Back.Player.Health, 83.25, 0.0);
	BS_NEAR("stat d'objet", Back.Player.Items[0].Stats[0].Value, 0.1, 0.0);
	BS_EQ("portes", Back.Waves.NextGates[1], 2);
	BS_TRUE("braises, dette et relances de la forge", Back.Forge.Rerolls == 3 && Back.Forge.Debts == 1 && Back.Forge.Burned.Num() == 1 && Back.Forge.Burned[0] == Run.Forge.Burned[0] && Back.Forge.Gifts.Num() == 1 && Back.Forge.Gifts[0] == Run.Forge.Gifts[0]);
	BS_EQ("prochain groupe", Back.Waves.NextGroup, 41);
	BS_EQ("horloge", Back.Ticks, static_cast<int64>(18123));
	BS_TRUE("pièges, places et ordre", Back.Traps == Run.Traps);
	FBSSaveValue Older = BSRunSave::Encode(Run);
	Older.Remove("traps");
	FBSRunSave Before;
	BS_TRUE("partie gardée avant les pièges : relue, sans place imposée", BSRunSave::Decode(Older, Before) && Before.Traps.empty() && Before.Waves.Wave == Back.Waves.Wave);
	BS_TRUE("offres en attente", Back.Offers.Num() == 2 && Back.Offers[0].Level == 9 && Back.Offers[1].MinRarity == TEXT("rare"));
	BS_NEAR("esquives retenues", Back.Habits.Seats[0].Counts[1], 4.25, 0.0);
	FBSSaveValue Holed = BSRunSave::Encode(Run);
	Holed.Remove("rng");
	BS_FALSE("sans hasard : refusée", BSRunSave::Decode(Holed, Back));
	Holed = BSRunSave::Encode(Run);
	Holed.Remove("loot_rng");
	BS_FALSE("sans le hasard du butin : refusée", BSRunSave::Decode(Holed, Back));
	BS_FALSE("rien", BSRunSave::Decode(FBSSaveValue(), Back));
	BS_PASS;
}

// --- Parties en réseau ------------------------------------------------------------------------------------------------------

BS_TEST(FBSCoreMulti, "BestSlayer.Core.Reseau.GainsUneSeuleFois")
{
	FBSMemoryDisk Disk;
	const FBSSaveValue Run = Measures("severe").ToRun();
	{
		FGame Game(Disk);
		Game.Store.NoteMulti(Run);
		BS_FALSE("rien hors réseau", Disk.Exists("multi_run.json"));
		Game.Store.BeginMulti("m1");
		FBSSaveValue Good = Run;
		Good.Set("wave", 12);
		Good.Set("bosses_killed", 1);
		Game.Store.NoteMulti(Good);
		BS_TRUE("notée", Disk.Exists("multi_run.json"));
	}
	{
		// Jeu coupé puis relancé avec un billet encore frais : la progression attend, puis ne compte qu'à la fin
		FGame Game(Disk);
		Game.Store.ResumeMulti("m1");
		BS_TRUE("reprise", Game.Store.GetMultiId() == "m1");
		const FBSMetaReport Report = Game.Store.RecordMulti(EBSMatchResult::Won, Run);
		BS_TRUE("bilan", Report.bValid && Report.Pm.Gained >= 30);
		BS_FALSE("note effacée", Disk.Exists("multi_run.json"));
		const int32 Pm = Game.Store.Summary().Pm;
		Game.Store.BeginMulti("m1");
		BS_FALSE("déjà comptée", Game.Store.RecordMulti(EBSMatchResult::Won, Run).bValid);
		BS_EQ("points", Game.Store.Summary().Pm, Pm);
		BS_EQ("statistiques solo intactes", Game.Stat("played"), static_cast<int64>(0));
	}
	{
		FGame Game(Disk);
		Game.Store.BeginMulti("m2");
		Game.Store.NoteMulti(Run);
	}
	FGame Game(Disk);
	Game.Store.SettleMulti();
	BS_TRUE("comptée perdue", Game.Store.Get()["last_multi_match_id"].AsText() == "m2");
	BS_TRUE("billet frais", FBSProfileStore::IsRejoinPending(1000, 1060, 90.0));
	BS_FALSE("billet périmé", FBSProfileStore::IsRejoinPending(1000, 1091, 90.0));
	BS_FALSE("sans billet", FBSProfileStore::IsRejoinPending(0, 10, 90.0));
	BS_PASS;
}

BS_TEST(FBSCoreRunBounds, "BestSlayer.Core.Reseau.MesuresBornees")
{
	const FBSProfileConfig Cfg = SaveConfig();
	BS_TRUE("bornes de Godot", Sorted(Cfg.RunLimits) == Sorted([] { FBSSaveValue V; BSSaveJson::Parse(BSCoreGodotGolden::RunLimits, V); return V; }()));
	FBSSaveValue Run = FBSSaveValue::Object();
	Run.Set("wave", 999);
	Run.Set("kills", -3);
	Run.Set("level", 4.5);
	Run.Set("max_streak", "beaucoup");
	Run.Set("damage_dealt", std::numeric_limits<double>::infinity());
	Run.Set("duration", 12.5);
	Run.Set("hero", "severe");
	Run.Set("liste", FBSSaveValue::Array());
	Run.Set("long", std::string(65, 'x'));
	const FBSSaveValue Out = FBSProfileStore::BoundRun(FBSProfileStore::CleanRun(Run), Cfg.RunLimits);
	BS_EQ("vague ramenée", Out["wave"].AsInt(), static_cast<int64>(20));
	BS_FALSE("négative, fractionnaire, texte ou infinie écartées", Out.Has("kills") || Out.Has("level") || Out.Has("max_streak") || Out.Has("damage_dealt"));
	BS_FALSE("ni liste ni texte long", Out.Has("liste") || Out.Has("long"));
	BS_NEAR("durée", Out["duration"].AsDouble(), 12.5, 0.0);
	BS_TRUE("héros", Out["hero"].AsText() == "severe");
	BS_PASS;
}
