// La partie d'un invité dans son profil : vrai profil sur un disque en mémoire, mesures passées par le vrai format du réseau.

#include "../../Tests/BSTestMacros.h"
#include "../../Core/Tests/BSCoreTestData.h"
#include "Net/BSNetCareer.h"
#include "Net/BSNetWire.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

namespace BSNetCareerTests
{
	const FString RunA = TEXT("12@7");
	const FString Hero = TEXT("severe");

	/** Mesures de l'hôte à cette vague, telles que l'invité les relit. */
	FBSNetRun Seen(int32 Wave, int32 Bosses = 0)
	{
		FBSNetRun Run;
		Run.Wave = Wave;
		Run.Kills = Wave * 40;
		Run.Damage = Wave * 900;
		Run.Level = 1 + Wave / 2;
		Run.MaxStreak = 160;
		Run.BossesKilled = Bosses;
		Run.BestBossS = Bosses > 0 ? 61.5f : 0.f;
		Run.DurationS = static_cast<float>(Wave) * 40.f;
		FBSNetWriter W;
		Run.Write(W);
		FBSNetReader R(W.Bytes);
		FBSNetRun Out;
		Out.Read(R);
		return Out;
	}

	int32 PointsOf(FBSProfileStore& Store) { return Store.Summary().Pm; }

	/** Points d'une partie jouée d'une traite. */
	int32 PointsFor(EBSMatchResult Result, const FBSNetRun& Run)
	{
		FBSMemoryDisk Disk;
		FBSProfileStore Store(Disk, BSCoreTestData::SaveConfig());
		Store.Load();
		FBSNetCareer Career;
		Career.Begin(Store, RunA, Hero);
		Career.Finish(Store, Result, Run);
		return PointsOf(Store);
	}
}

BS_TEST(FBSNetCareerOnce, "BestSlayer.NetCareer.CountedOnce")
{
	using namespace BSNetCareerTests;
	BS_TRUE("les mesures passent le réseau", Seen(9, 2).BossesKilled == 2 && Seen(9, 2).MaxStreak == 160 && Seen(9, 2).BestBossS == 61.5f);

	FBSMemoryDisk Disk;
	FBSProfileStore Store(Disk, BSCoreTestData::SaveConfig());
	Store.Load();
	FBSNetCareer Career;
	Career.Begin(Store, RunA, Hero);
	for (int32 Wave = 1; Wave <= 20; ++Wave) { Career.Note(Store, Seen(Wave, Wave / 7)); }
	Career.Begin(Store, RunA, Hero); // l'hôte renvoie le départ : rien ne recommence
	BS_TRUE("comptée à la victoire", Career.Finish(Store, EBSMatchResult::Won, Seen(20, 3)));
	BS_TRUE("bilan de cette partie pour l'écran de fin", Store.GetLastReport().bValid && Store.GetLastReport().Pm.Gained > 0);
	const int32 Points = PointsOf(Store);
	BS_FALSE("la session qui se ferme ensuite ne la recompte pas", Career.Finish(Store, EBSMatchResult::Abandoned, FBSNetRun()));
	Store.SettleMulti();
	BS_EQ("points gagnés une fois", PointsOf(Store), Points);
	BS_EQ("ni partie ni victoire solo", Store.Get()["stats"]["played"].AsInt(), static_cast<int64>(0));

	// Revanche sur la même graine : une autre partie
	Career.Begin(Store, TEXT("12@8"), Hero);
	BS_TRUE("la revanche compte aussi", Career.Finish(Store, EBSMatchResult::Won, Seen(20, 3)) && PointsOf(Store) > Points);
	BS_PASS;
}

BS_TEST(FBSNetCareerCause, "BestSlayer.NetCareer.CauseAndBossesTravel")
{
	// Ce que l'invité reçoit suffit à nourrir son Foyer : qui l'a tué, et les boss tombés
	FBSNetRun Run;
	Run.Wave = 6;
	Run.Killer = FBSNetCareer::CodeOf(TEXT("tireur"));
	Run.Bosses = FBSNetCareer::MaskOf({FString(TEXT("contremaitre")), FString(TEXT("astrarique"))});
	FBSNetWriter W;
	Run.Write(W);
	FBSNetReader R(W.Bytes);
	FBSNetRun Out;
	Out.Read(R);
	const FBSSaveValue Told = FBSNetCareer::RunOf(Out, TEXT("severe"));
	BS_TRUE("tueur", Told["killer"].AsText() == "tireur");
	BS_TRUE("boss", Told["bosses"].AsText() == "contremaitre,astrarique");
	Out.Killer = FBSNetCareer::DuelMark;
	BS_TRUE("un duel se dit duel", FBSNetCareer::RunOf(Out, TEXT("severe"))["killer"].AsText() == "duel");
	Out.Killer = 250;
	BS_TRUE("un numéro inconnu ne ment pas", FBSNetCareer::RunOf(Out, TEXT("severe"))["killer"].AsText().empty());
	BS_PASS;
}

BS_TEST(FBSNetCareerStamps, "BestSlayer.NetCareer.PoinconsParProfil")
{
	using namespace BSNetCareerTests;
	// Même partie, mêmes épreuves : chaque profil touche ses poinçons, et seulement s'il gagne
	const auto StampsAfter = [](EBSMatchResult Result, int32 Taken)
	{
		FBSNetRun Run = Seen(20, 3);
		Run.Stamps = Taken;
		FBSNetWriter W;
		Run.Write(W);
		FBSNetReader R(W.Bytes);
		FBSNetRun Told;
		Told.Read(R);
		FBSMemoryDisk Disk;
		FBSSaveValue Hearth;
		BSSaveJson::Parse(R"({"ouvrages":[{"id":"or","paliers":[{"type":"page","cible":"a","nom":"A","braises":99}]}],"banc":[{"type":"titre","cible":"titre_sans_gants","nom":"Sans les gants","poincons":4}],"banc_court":{"vague":12,"poincons":4}})", Hearth);
		FBSProfileConfig Config = BSCoreTestData::SaveConfig();
		Config.SetHearth(Hearth);
		FBSProfileStore Store(Disk, Config);
		Store.Load();
		FBSNetCareer Career;
		Career.Begin(Store, RunA, Hero);
		Career.Finish(Store, Result, Told);
		return static_cast<int32>(Store.Get()["foyer"]["banc"].AsInt());
	};
	BS_EQ("sans épreuve : rien", StampsAfter(EBSMatchResult::Won, 0), 0);
	BS_EQ("gagnée avec cinq poinçons", StampsAfter(EBSMatchResult::Won, 5), 5);
	BS_EQ("perdue : rien", StampsAfter(EBSMatchResult::Lost, 5), 0);
	BS_PASS;
}

BS_TEST(FBSNetCareerCut, "BestSlayer.NetCareer.HostLostKeepsGains")
{
	using namespace BSNetCareerTests;
	const int32 Whole = PointsFor(EBSMatchResult::Lost, Seen(18, 2));
	BS_TRUE("une défaite rapporte", Whole > 0);

	// Jeu tué en pleine partie, billet périmé au lancement suivant
	FBSMemoryDisk Disk;
	{
		FBSProfileStore Store(Disk, BSCoreTestData::SaveConfig());
		Store.Load();
		FBSNetCareer Career;
		Career.Begin(Store, RunA, Hero);
		Career.Note(Store, Seen(18, 2));
	}
	{
		FBSMemoryDisk Late = Disk;
		FBSProfileStore Store(Late, BSCoreTestData::SaveConfig());
		Store.Load();
		Store.SettleMulti();
		BS_EQ("la dernière vague notée compte", PointsOf(Store), Whole);
	}
	{
		// Billet frais : il reprend la même partie et la gagne ; rien n'a été compté perdu entre-temps
		FBSProfileStore Store(Disk, BSCoreTestData::SaveConfig());
		Store.Load();
		FBSNetCareer Career;
		Career.Begin(Store, RunA, Hero);
		BS_EQ("rien de compté au retour", PointsOf(Store), 0);
		BS_TRUE("comptée à la fin", Career.Finish(Store, EBSMatchResult::Won, Seen(20, 3)));
		BS_EQ("comme sans coupure", PointsOf(Store), PointsFor(EBSMatchResult::Won, Seen(20, 3)));
	}
	BS_PASS;
}

BS_TEST(FBSNetCareerBusy, "BestSlayer.NetCareer.BusyFileIsRetried")
{
	using namespace BSNetCareerTests;
	FBSMemoryDisk Disk;
	FBSProfileStore Store(Disk, BSCoreTestData::SaveConfig());
	Store.Load();
	FBSNetCareer Career;
	Career.Begin(Store, RunA, Hero);
	Disk.FailWrite.push_back("multi_run.json.tmp");
	Career.Note(Store, Seen(5));
	BS_FALSE("fichier tenu par un autre programme", Disk.Exists("multi_run.json"));
	Disk.FailWrite.clear();
	Career.Note(Store, Seen(5));
	BS_TRUE("noté au passage suivant, sans attendre une autre vague", Disk.Exists("multi_run.json"));
	BS_PASS;
}

BS_TEST(FBSNetCareerLeft, "BestSlayer.NetCareer.LeavingGivesNothing")
{
	using namespace BSNetCareerTests;
	FBSMemoryDisk Disk;
	FBSProfileStore Store(Disk, BSCoreTestData::SaveConfig());
	Store.Load();
	FBSNetCareer Career;
	Career.Finish(Store, EBSMatchResult::Abandoned, FBSNetRun());
	BS_EQ("quitter le salon ne touche pas au profil", PointsOf(Store), 0);
	Career.Begin(Store, RunA, Hero);
	Career.Note(Store, Seen(18, 2));
	Career.Finish(Store, EBSMatchResult::Abandoned, FBSNetRun());
	Store.SettleMulti();
	BS_EQ("départ volontaire : aucun gain, comme dans Godot", PointsOf(Store), 0);
	BS_PASS;
}

#endif
