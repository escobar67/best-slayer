#include "../../Tests/BSTestMacros.h"
#include "Core/BSLangue.h"
#include "BSCoreTestData.h"
#include "Core/BSCoreMenuBridge.h"
#include "Core/BSSettingsStore.h"
#include <algorithm>

// Passage entre les écrans des menus et la sauvegarde.

namespace BSCoreMenuTestHelp
{
	using namespace BSCoreTestData;

	FString NameOfHero(const std::string& Id) { return Id == "fantassin" ? FString(TEXT("Fantassin")) : BSSaveJson::FromUtf8(Id); }
}

BS_TEST(FBSCoreMenuSettingsTest, "BestSlayer.Core.Menus.Reglages")
{
	FBSGameSettings Mine;
	Mine.Fov = 95.0;
	Mine.Vibration = 0.3;
	Mine.Music = 0.7;
	// Aller et retour sans rien toucher : aucun changement, donc aucune écriture
	FBSMemoryDisk Disk;
	FBSSettingsStore Store(Disk);
	Store.Load();
	Store.Change(Mine);
	const int32 Before = Store.GetWriteCount();
	Store.Change(BSCoreMenuBridge::FromMenu(BSCoreMenuBridge::ToMenu(Store.Get()), Store.Get()));
	BS_EQ("rien ne change, rien ne s'écrit", Store.GetWriteCount(), Before);

	FBSMenuSettings Screen = BSCoreMenuBridge::ToMenu(Store.Get());
	Screen.Voices = 0.25f;
	Screen.WindowMode = 2;
	Screen.FpsLimit = 144;
	Screen.Colorblind = 3;
	Screen.Cinematic = 2;
	Screen.bInvertY = true;
	Store.Change(BSCoreMenuBridge::FromMenu(Screen, Store.Get()));
	BS_NEAR("voix", Store.Get().Voices, 0.25, 1e-9);
	BS_EQ("fenêtre", Store.Get().WindowMode, 2);
	BS_EQ("images par seconde", Store.Get().FpsCap, 144);
	BS_EQ("daltonisme", Store.Get().Colorblind, 3);
	BS_EQ("plans", Store.Get().Cinematic, 2);
	BS_TRUE("axe vertical", Store.Get().bInvertY);
	BS_NEAR("champ de vision gardé", Store.Get().Fov, 95.0, 1e-9);
	BS_NEAR("vibrations gardées", Store.Get().Vibration, 0.3, 1e-9);
	Screen.bAimCursor = false;
	Screen.bHitstop = false;
	Screen.NumberSize = 1.5f;
	Store.Change(BSCoreMenuBridge::FromMenu(Screen, Store.Get()));
	BS_TRUE("viseur et arrêt sur image", !Store.Get().bAimCursor && !Store.Get().bHitstop);
	BS_NEAR("chiffres", Store.Get().NumberSize, 1.5, 1e-9);
	BS_PASS;
}

BS_TEST(FBSCoreMenuAaaRowsTest, "BestSlayer.Core.Menus.ReglagesAAA")
{
	FBSMemoryDisk Disk;
	{
		FBSSettingsStore Store(Disk);
		Store.Load();
		FBSMenuSettings M = BSCoreMenuBridge::ToMenu(Store.Get());
		BS_TRUE("mêmes valeurs de départ des deux côtés", BSCoreMenuBridge::ToMenu(FBSGameSettings()).StickDeadZone == FBSMenuSettings().StickDeadZone
			&& M.VerticalLook == FBSMenuSettings().VerticalLook && M.Sharpness == FBSMenuSettings().Sharpness && M.Textures == FBSMenuSettings().Textures);
		M.Textures = 0; M.ViewDistance = 1; M.Reflections = 2; M.GlobalLight = 0;
		M.Sharpness = 0.6f; M.bMotionBlur = true; M.bShowFps = true; M.bBackgroundSound = true;
		M.VerticalLook = 0.7f; M.bInvertX = true; M.StickDeadZone = 0.3f;
		Store.Change(BSCoreMenuBridge::FromMenu(M, Store.Get()));
	}
	FBSSettingsStore Again(Disk);
	Again.Load();
	const FBSGameSettings& S = Again.Get();
	BS_TRUE("paliers relus du disque", S.Textures == 0 && S.ViewDistance == 1 && S.Reflections == 2 && S.GlobalLight == 0);
	BS_TRUE("interrupteurs relus", S.bMotionBlur && S.bShowFps && S.bBackgroundSound && S.bInvertX);
	BS_NEAR("netteté", S.Sharpness, 0.6, 1e-6);
	BS_NEAR("zone morte", S.StickDeadZone, 0.3, 1e-6);

	FBSGameSettings L;
	L.MouseSensitivity = 2.0;
	L.PadSensitivity = 0.5;
	L.VerticalLook = 0.5;
	FBSLookScale Look = BSSettingsModel::LookOf(L);
	BS_NEAR("souris à plat", Look.MouseX, 2.f, 1e-5);
	BS_NEAR("souris en hauteur : moitié", FMath::Abs(Look.MouseY), 1.f, 1e-5);
	BS_NEAR("stick en hauteur : moitié", FMath::Abs(Look.PadY), 0.25f, 1e-5);
	const FBSLookScale Straight = Look;
	L.bInvertX = true;
	L.bInvertY = true;
	Look = BSSettingsModel::LookOf(L);
	BS_TRUE("axes inversés, à la souris comme au stick", Look.MouseX == -Straight.MouseX && Look.PadX == -Straight.PadX && Look.MouseY == -Straight.MouseY && Look.PadY == -Straight.PadY);
	BS_PASS;
}

BS_TEST(FBSCoreMenuMasteryTest, "BestSlayer.Core.Menus.MaitriseDeFin")
{
	BS_FALSE("rien de compté, rien à montrer", BSCoreMenuBridge::ToMenu(FBSMetaReport()).bKnown);
	FBSMetaReport Report;
	Report.bValid = true;
	Report.Pm.Gained = 70;
	Report.Pm.bCapped = true;
	Report.PmTotal = 680;
	Report.Accomplished.push_back(FBSMetaObjective{"kills_100", "Vaincs 100 ennemis à l'épée", 20});
	Report.Unlocked.push_back(FBSMetaUnlock{"breche", "hero", "Brèche"});
	const FBSMenuMasteryReport Out = BSCoreMenuBridge::ToMenu(Report);
	BS_TRUE("connu, plafonné", Out.bKnown && Out.bCapped);
	BS_EQ("gagné", Out.Gained, 70);
	BS_EQ("la barre part d'avant la partie", Out.PmBefore, 610);
	BS_TRUE("objectif", Out.Done.Num() == 1 && Out.Done[0].Pm == 20 && Out.Done[0].Label == FString(TEXT("Vaincs 100 ennemis à l'épée")));
	BS_TRUE("déblocage", Out.Unlocked.Num() == 1 && Out.Unlocked[0] == FString(TEXT("Brèche")));
	BS_PASS;
}

BS_TEST(FBSCoreMenuMergeTest, "BestSlayer.Core.Menus.AltEntreeGarde")
{
	FBSGameSettings Now;
	const FBSMenuSettings Seen = BSCoreMenuBridge::ToMenu(Now);
	// Écran ouvert, puis Alt+Entrée : la copie de l'écran croit encore au plein écran
	Now.WindowMode = 2;
	FBSMenuSettings Screen = Seen;
	Screen.Music = 0.2f;
	const FBSGameSettings Out = BSCoreMenuBridge::Merge(Screen, Seen, Now);
	BS_EQ("fenêtre gardée", Out.WindowMode, 2);
	BS_NEAR("musique changée", Out.Music, 0.2, 1e-9);
	BS_NEAR("reste intact", Out.Fov, Now.Fov, 1e-9);
	BS_PASS;
}

BS_TEST(FBSCoreMenuCommandsTest, "BestSlayer.Core.Menus.PageDesCommandes")
{
	FBSBindings Keys = BSSettingsModel::DefaultBindings();
	TArray<BSCoreMenuBridge::FCommandLine> Page = BSCoreMenuBridge::Commands(Keys, FBSKeyLayout::Azerty());
	BS_EQ("lignes", Page.Num(), 14);
	BS_TRUE("étal", Page[12].Keys == FString(TEXT("1  2  3")) && Page[12].Pad == FString(TEXT("Croix ←  Croix ↑  Croix →")));
	BS_TRUE("pause", Page[13].Keys == FString(TEXT("Échap, P")) && Page[13].Pad == FString(TEXT("Start")));
	BS_TRUE("bouton de souris des cartes", Page[8].Keys == FString(TEXT("C, Souris 4")) && Page[8].Id == "open_offer");
	BS_TRUE("signal", Page[10].Keys == FString(TEXT("Clic molette, G")) && Page[10].Id == "team_signal");
	BS_TRUE("cible", Page[11].Keys == FString(TEXT("A")) && Page[11].Pad == FString(TEXT("R3")) && Page[11].Id == "lock_target");
	BS_TRUE("dash à deux boutons", Page[6].Pad == FString(TEXT("RB, B")));
	BS_TRUE("déplacement", Page[0].Keys == FString(TEXT("Z Q S D")) && Page[0].Pad == FString(TEXT("Stick gauche")));
	BS_TRUE("caméra", Page[1].Keys == FString(TEXT("Souris")) && Page[1].Pad == FString(TEXT("Stick droit")));
	BS_TRUE("attaque", Page[2].Keys == FString(TEXT("Clic gauche")) && Page[2].Pad == FString(TEXT("RT")));
	BSSettingsModel::Assign(Keys, "attack", "K");
	BSSettingsModel::Assign(Keys, "move_forward", "Gamepad_DPad_Up");
	Page = BSCoreMenuBridge::Commands(Keys, FBSKeyLayout());
	BS_TRUE("suit les touches du joueur", Page[2].Keys == FString(TEXT("K")) && Page[0].Keys == FString(TEXT("W A S D")));
	BS_TRUE("stick coupé en quatre", Page[0].Pad.Contains(FString(TEXT("Croix"))));
	BSSettingsModel::Assign(Keys, "dash", "P");
	BSSettingsModel::Assign(Keys, "skill", "Ampersand");
	Page = BSCoreMenuBridge::Commands(Keys, FBSKeyLayout::Azerty());
	BS_TRUE("P prise par le dash", Page[13].Keys == FString(TEXT("Échap")));
	BS_TRUE("1 prise par la compétence", Page[12].Keys == FString(TEXT("Pavé 1  2  3")));
	BS_PASS;
}

BS_TEST(FBSCoreMenuProfileTest, "BestSlayer.Core.Menus.Profil")
{
	using namespace BSCoreMenuTestHelp;
	FBSMemoryDisk Disk;
	FBSProfileStore Store(Disk, SaveConfig());
	Store.Load();
	BS_EQ("profil neuf : déjà ses objectifs", BSCoreMenuBridge::ToMenu(Store, &NameOfHero).Objectives.Num(), 3);
	BS_EQ("profil neuf : aucune ligne", BSCoreMenuBridge::ToMenu(Store, &NameOfHero).Recent.Num(), 0);
	const EBSMatchResult Results[] = {EBSMatchResult::Lost, EBSMatchResult::Lost, EBSMatchResult::Won, EBSMatchResult::Lost, EBSMatchResult::Won, EBSMatchResult::Abandoned};
	for (const EBSMatchResult Result : Results)
	{
		Disk.Now += 1000;
		Store.BeginMatch(42, "arena_solo_complete", "fantassin");
		Store.RecordMatch(Result, Measures("fantassin", 724.0));
	}
	const FBSMenuProfile Menu = BSCoreMenuBridge::ToMenu(Store, &NameOfHero);
	BS_EQ("parties", Menu.Games, 6);
	BS_EQ("victoires", Menu.Victories, 2);
	BS_EQ("défaites sans les abandons", Menu.Defeats, 3);
	BS_EQ("abandons", Menu.Abandons, 1);
	BS_EQ("éliminations", Menu.Kills, 60);
	BS_NEAR("record", Menu.BestTime, 724.f, 0.01f);
	{
		FBSMemoryDisk Other;
		FBSProfileStore Short(Other, SaveConfig());
		Short.Load();
		Short.BeginMatch(43, "arena_solo_tranche", "fantassin");
		Short.RecordMatch(EBSMatchResult::Won, Measures("fantassin", 320.0));
		const FBSMenuProfile Seen = BSCoreMenuBridge::ToMenu(Short, &NameOfHero);
		BS_TRUE("partie courte : à sa place, joueur et héros", Seen.ShortTime == 320.f && Seen.BestTime == 0.f && Seen.Heroes[0].ShortTime == 320.f && Seen.Heroes[0].BestTime == 0.f);
		const FBSMenuRunRecord Said = BSCoreMenuBridge::ToMenu(Short.GetLastReport()).Record;
		BS_TRUE("l'écran de fin le reçoit", Said.bShort && Said.bNew && Said.Time == 320.f);
	}
	BS_TRUE("points de maîtrise", Menu.Pm > 0);
	BS_EQ("cinq lignes au plus", Menu.Recent.Num(), 5);
	BS_TRUE("la plus récente d'abord", BSLangue::Show(Menu.Recent[0]) == FString(TEXT("Abandon  ·  Fantassin  ·  12:04")));
	BS_TRUE("puis la victoire", BSLangue::Show(Menu.Recent[1]) == FString(TEXT("Victoire  ·  Fantassin  ·  12:04")));
	BS_TRUE("rien à reprendre", Menu.Suspended.IsEmpty());
	BS_EQ("une ligne rejouable par partie", Menu.RecentRuns.Num(), Menu.Recent.Num());
	BS_TRUE("sans choix gardé, pas de graine", Menu.RecentRuns[0].SeedText.IsEmpty());
	FBSMenuLaunch Launch;
	Launch.Hero = TEXT("severe");
	Launch.Map = TEXT("radome");
	Launch.Difficulty = TEXT("difficile");
	Store.RememberLaunch(BSCoreMenuBridge::LaunchToSave(Launch));
	Disk.Now += 1000;
	Store.BeginMatch(42, "arena_solo_complete", "fantassin");
	FBSMatchMeasures Clean = Measures("fantassin", 724.0);
	Clean.RespawnsUsed = 0; // « Sans filet »
	Store.RecordMatch(EBSMatchResult::Won, Clean);
	const FBSMenuLaunch Past = BSCoreMenuBridge::ToMenu(Store, &NameOfHero).RecentRuns[0];
	BS_TRUE("héros joué", Past.Hero == FString(TEXT("fantassin")));
	BS_TRUE("carte et difficulté", Past.Map == Launch.Map && Past.Difficulty == Launch.Difficulty);
	BS_TRUE("graine", !Past.SeedText.IsEmpty());
	// Records : objectifs en cours, tableau par héros, date et niveau, titre qui survit à la relance
	const FBSMenuProfile Now = BSCoreMenuBridge::ToMenu(Store, &NameOfHero);
	const FBSSaveValue& Active = Store.Get()["meta"]["active"];
	BS_TRUE("autant d'objectifs que le profil", Active.Num() > 0 && Now.Objectives.Num() == Active.Num());
	for (int32 i = 0; i < Active.Num(); ++i)
	{
		BS_TRUE("objectif en cours", Now.Objectives[i].Id == BSSaveJson::FromUtf8(Active.At(i).AsText()) && !Now.Objectives[i].Label.IsEmpty() && Now.Objectives[i].Pm > 0);
	}
	BS_TRUE("une ligne par héros joué", Now.Heroes.Num() == 1 && Now.Heroes[0].Games == 7 && Now.Heroes[0].Victories == 3 && Now.Heroes[0].Name == FString(TEXT("Fantassin")));
	BS_TRUE("dégâts et temps de jeu", Now.Damage == Store.Summary().DamageDealt && Now.Played > 7.0 * 700.0);
	BS_TRUE("date et niveau", Now.RecentInfo.Num() == Now.Recent.Num() && Now.RecentInfo[0].Contains(TEXT("/")) && Now.RecentInfo[0].Contains(TEXT("niv. ")));
	BS_TRUE("un titre gagné, pas encore porté", Now.bHasTitles && Now.Title.IsEmpty() && Now.Unlocks.Num() > 0);
	Store.EquipNextTitle();
	const FString Worn = BSCoreMenuBridge::ToMenu(Store, &NameOfHero).Title;
	Store.Close();
	FBSProfileStore Later(Disk, SaveConfig());
	Later.Load();
	BS_TRUE("titre porté après relance", !Worn.IsEmpty() && BSCoreMenuBridge::ToMenu(Later, &NameOfHero).Title == Worn);
	BS_PASS;
}

BS_TEST(FBSCoreMenuGoalsTest, "BestSlayer.Core.Menus.ObjectifRemplace")
{
	using namespace BSCoreMenuTestHelp;
	FBSMemoryDisk Disk;
	FBSProfileStore Store(Disk, SaveConfig());
	Store.Load();
	const auto Shown = [&Store](const std::string& Id)
	{
		for (const FBSMenuObjective& Goal : BSCoreMenuBridge::ToMenu(Store, &NameOfHero).Objectives) { if (Goal.Id == BSSaveJson::FromUtf8(Id)) { return true; } }
		return false;
	};
	// Une victoire large, avec chaque héros : l'une d'elles accomplit un objectif en cours
	bool bDone = false;
	for (const char* Hero : {"fantassin", "severe", "breche", "demain_9"})
	{
		std::vector<std::string> Before;
		for (const FBSMetaObjective& Goal : BSMetaModel::ActiveObjectives(Store.Get(), Store.MetaData())) { Before.push_back(Goal.Id); }
		for (const std::string& Id : Before) { BS_TRUE("affiché avant", Shown(Id)); }
		FBSMatchMeasures Big = Measures(Hero, 500.0);
		Big.Kills = 400;
		Big.MaxStreak = 60;
		Big.Level = 20;
		Big.Wave = 20;
		Big.RespawnsUsed = 0;
		Disk.Now += 1000;
		Store.BeginMatch(42, "arena_solo_complete", Hero);
		Store.RecordMatch(EBSMatchResult::Won, Big);
		for (const FBSMetaObjective& Goal : Store.GetLastReport().Accomplished)
		{
			bDone = true;
			BS_TRUE("il était en cours", std::find(Before.begin(), Before.end(), Goal.Id) != Before.end());
			BS_FALSE("accompli : plus affiché", Shown(Goal.Id));
		}
		BS_EQ("toujours trois objectifs", BSCoreMenuBridge::ToMenu(Store, &NameOfHero).Objectives.Num(), 3);
		if (bDone) { break; }
	}
	BS_TRUE("un objectif accompli", bDone);
	BS_PASS;
}

BS_TEST(FBSCoreMenuLaunchTest, "BestSlayer.Core.Menus.DernierePartie")
{
	using namespace BSCoreMenuTestHelp;
	FBSMemoryDisk Disk;
	FBSProfileStore Store(Disk, SaveConfig());
	Store.Load();
	FBSMenuLaunch Launch;
	Launch.Hero = TEXT("severe");
	Launch.Map = TEXT("radome");
	Launch.Mode = TEXT("complete");
	Launch.Difficulty = TEXT("difficile");
	Launch.SeedText = TEXT("essai");
	Launch.Seed = 12;
	Store.RememberLaunch(BSCoreMenuBridge::LaunchToSave(Launch));
	Store.Close();

	FBSProfileStore Next(Disk, SaveConfig());
	Next.Load();
	const FBSMenuLaunch Back = BSCoreMenuBridge::ToMenu(Next, &NameOfHero).Last;
	BS_TRUE("héros", Back.Hero == Launch.Hero);
	BS_TRUE("carte", Back.Map == Launch.Map);
	BS_TRUE("mode", Back.Mode == Launch.Mode);
	BS_TRUE("difficulté", Back.Difficulty == Launch.Difficulty);
	BS_TRUE("graine oubliée", Back.Seed == 0 && Back.SeedText.IsEmpty());
	BS_PASS;
}

BS_TEST(FBSCoreMenuSuspendTest, "BestSlayer.Core.Menus.Reprendre")
{
	using namespace BSCoreMenuTestHelp;
	FBSMemoryDisk Disk;
	FBSProfileStore Store(Disk, SaveConfig());
	Store.Load();
	Store.BeginMatch(42, "arena_solo_complete", "fantassin");
	FBSSaveValue Data = FBSSaveValue::Object();
	Data.Set("seed", 42);
	Data.Set("mode", "arena_solo_complete");
	Data.Set("hero", "fantassin");
	Data.Set("wave", 7);
	BS_TRUE("suspendue", Store.SaveSuspend(Data));
	BS_TRUE("héros et vague", BSCoreMenuBridge::ToMenu(Store, &NameOfHero).Suspended == FString(TEXT("Fantassin  ·  vague 7")));
	FBSSaveValue Hero = FBSSaveValue::Object();
	Hero.Set("level", 12);
	Data.Set("player", Hero);
	Data.Set("map", "radome");
	Store.SaveSuspend(Data);
	const FBSMenuProfile Full = BSCoreMenuBridge::ToMenu(Store, &NameOfHero);
	BS_TRUE("niveau et arène", Full.Suspended == FString(TEXT("Fantassin  ·  niveau 12  ·  vague 7")) && Full.SuspendedMap == FString(TEXT("radome")) && Full.CanResume());
	FBSProfileConfig Later = SaveConfig();
	Later.DataVersion += 1;
	FBSProfileStore Updated(Disk, Later);
	Updated.Load();
	BS_FALSE("jeu mis à jour", BSCoreMenuBridge::ToMenu(Updated, &NameOfHero).CanResume());
	std::string& Kept = Disk.Files["suspend.json"];
	Kept.replace(Kept.find("radome"), 6, "radame"); // se lit encore, mais la somme de contrôle est fausse
	BS_FALSE("fichier modifié", BSCoreMenuBridge::ToMenu(Store, &NameOfHero).CanResume());
	Kept = "{ casse";
	BS_FALSE("ni proposé", BSCoreMenuBridge::ToMenu(Store, &NameOfHero).CanResume());
	BS_TRUE("fichier abîmé", BSCoreMenuBridge::ToMenu(Store, &NameOfHero).Suspended == FString(TEXT("Partie illisible")));
	BS_PASS;
}

namespace BSCoreMenuTestHelp
{
	/** Lignes ajoutées à l'écran par branchement.patch ; sans lui, rien à vérifier. */
	template <typename TMenu>
	bool NewRowsReachTheSave(TMenu Menu)
	{
		if constexpr (requires { Menu.Fov; })
		{
			const FBSGameSettings Start;
			const FBSGameSettings Back = BSCoreMenuBridge::FromMenu(Menu, Start);
			// « Valeurs par défaut » de l'écran rend exactement celles du jeu
			FBSSaveValue A = FBSSaveValue::Object();
			FBSSaveValue C = FBSSaveValue::Object();
			BSSettingsModel::Write(Start, A);
			BSSettingsModel::Write(Back, C);
			Menu.Fov = 95.f;
			Menu.Shadows = 1;
			Menu.EffectsQuality = 0;
			Menu.ScreenShake = 0.5f;
			Menu.Vibration = 0.f;
			Menu.bAimAssist = false;
			Menu.bNativeResolution = true;
			Menu.bGlow = false;
			const FBSGameSettings Kept = BSCoreMenuBridge::FromMenu(Menu, Start);
			return A == C && FMath::Abs(Kept.Fov - 95.0) < 1e-6 && Kept.Shadows == 1 && Kept.Effects == 0 && FMath::Abs(Kept.ScreenShake - 0.5) < 1e-6
				&& Kept.Vibration < 1e-6 && !Kept.bAimAssist && Kept.bNativeResolution && !Kept.bGlow && Kept.bTemporalAA;
		}
		return true;
	}
}

BS_TEST(FBSCoreMenuNewRows, "BestSlayer.Core.Menus.LignesAjouteesParLePatch")
{
	BS_TRUE("valeurs de départ et aller", BSCoreMenuTestHelp::NewRowsReachTheSave(FBSMenuSettings()));
	BS_PASS;
}
