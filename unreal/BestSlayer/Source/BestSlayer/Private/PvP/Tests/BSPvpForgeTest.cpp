// Forge du Débordement : quand elle s'ouvre, ce qu'elle dit quand elle reste fermée, ce qu'un bot achète.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Forge.Debordement; Quit" -unattended -nullrhi
// Cloud : bash unreal/tools/cloud-tests/run.sh hub_forge (les données de forge et le texte français y sont)

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "../../Hub/Tests/BSForgeTestData.h"
#include "PvP/BSPvpForgeRules.h"

namespace BSPvpForgeTestUtil
{
	inline FBSPvpForgeSeen AtHome()
	{
		FBSPvpForgeSeen Seen;
		Seen.bRunning = true;
		return Seen;
	}
	inline FBSFlatJson Shipped()
	{
		FBSFlatJson J;
#ifdef BS_CLOUD_TESTS
		for (const BSForgeFixture::FEntry& E : BSForgeFixture::PvpForge)
		{
			if (E.Text == nullptr) { J.AddNumber(FString(E.Key), E.Number); }
		}
#else
		TArray<FString> Errors;
		BSFlatJsonLoader::LoadFile(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/pvp_forge.json")), J, Errors);
#endif
		return J;
	}
}

BS_TEST(FBSPvpForgeAccessTest, "BestSlayer.Forge.Debordement.Ouverture")
{
	// Arrange
	const FBSFlatJson File = BSPvpForgeTestUtil::Shipped();
	const FBSPvpForgeConfig Cfg = FBSPvpForgeConfig::Load(File);
	BS_TRUE("les deux réglages sont dans le fichier", File.Has(TEXT("calm_s")) && File.Has(TEXT("bot_every_s")) && Cfg.CalmS > 0.f && Cfg.BotEveryS > 0.f);
	const FBSPvpForgeSeen Home = BSPvpForgeTestUtil::AtHome();
	const auto Open = [&Cfg](const FBSPvpForgeSeen& Seen) { return BSPvpForgeRules::Access(Seen, Cfg).IsOpen(); };
	const auto Why = [&Cfg](const FBSPvpForgeSeen& Seen) { return BSPvpForgeRules::WhyClosed(Seen, Cfg); };
	// Act / Assert
	BS_TRUE("ouverte chez soi, sans attendre la fin d'une vague", Open(Home) && Why(Home).IsEmpty());
	FBSPvpForgeSeen Seen = Home;
	Seen.bHome = false;
	BS_TRUE("fermée chez l'adversaire, et c'est dit", !Open(Seen) && Why(Seen) == TEXT("pvp.forge.away"));
	Seen = Home;
	Seen.SinceHurtS = 0.f;
	BS_TRUE("un coup reçu la ferme, et c'est dit", !Open(Seen) && Why(Seen) == TEXT("pvp.forge.hurt"));
	Seen.SinceHurtS = Cfg.CalmS;
	BS_TRUE("elle revient avec le calme", Open(Seen) && Why(Seen).IsEmpty());
	Seen = Home;
	Seen.bAlive = false;
	BS_TRUE("à terre : fermée, le HUD le montre déjà", !Open(Seen) && Why(Seen).IsEmpty());
	Seen = Home;
	Seen.bOver = true;
	BS_TRUE("partie décidée : fermée sans un mot", !Open(Seen) && Why(Seen).IsEmpty());
	BS_TRUE("sans partie : fermée sans un mot", !Open(FBSPvpForgeSeen()) && Why(FBSPvpForgeSeen()).IsEmpty());
	BS_PASS;
}

BS_TEST(FBSPvpForgeBotTest, "BestSlayer.Forge.Debordement.AchatsDuBot")
{
	for (const TCHAR* Hero : {TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")})
	{
		// Arrange
		BSForgeTestUtil::FForgeRun R(Hero);
		R.Access = BSPvpForgeRules::Access(BSPvpForgeTestUtil::AtHome(), FBSPvpForgeConfig());
		R.Give(0, 0, 0, 0);
		BS_TRUE("bourse vide : il passe son tour", BSPvpForgeRules::NextBuy(R.Build()).IsEmpty());
		R.Give(90000, 900, 900, 20);
		R.Take(TEXT("lame_aiguisee"));
		// Act : il achète comme FBSPvpForge::Step, jusqu'à ne plus rien vouloir
		int32 Track = 0;
		int32 Mutations = 0;
		int32 Enchants = 0;
		int32 Turn = 0;
		for (; Turn < 80; ++Turn)
		{
			const FBSForgeSheet Sheet = R.Build();
			const FString Want = BSPvpForgeRules::NextBuy(Sheet);
			if (Want.IsEmpty()) { break; }
			bool bMutationReady = false;
			for (const FBSForgeSheetRow& Row : Sheet.Rows) { bMutationReady |= Row.Kind == EBSForgeRowKind::Mutation && Row.CanBuy(); }
			const bool bEnchant = Want.Contains(TEXT("|"));
			const bool bTrack = Want.StartsWith(TEXT("track:"));
			BS_TRUE("une mutation passe d'abord", !bMutationReady || (!bEnchant && !bTrack));
			(bEnchant ? Enchants : (bTrack ? Track : Mutations)) += 1;
			const FBSForgeAnswer A = R.Session.Ask(Want, R.Access, R.Stats, R.Purse);
			BS_TRUE("ce qu'il demande lui est accordé et payé", A.bOk && R.Purse.Spend(A.Paid));
		}
		// Assert
		BS_TRUE("il finit par s'arrêter", Turn < 80);
		const FBSForgeSheet End = R.Build();
		BS_EQ("arme au bout", End.WeaponRank, End.WeaponMax);
		BS_TRUE("rangs, mutation et renfort", Track == End.WeaponMax && Mutations >= 1 && Enchants == 1);
	}
	BS_PASS;
}

BS_TEST(FBSPvpForgeBotFocusTest, "BestSlayer.Forge.Debordement.UneVoieDAbord")
{
	// Arrange : de quoi payer trois rangs, un à la fois
	BSForgeTestUtil::FForgeRun R(TEXT("fantassin"));
	R.Access = BSPvpForgeRules::Access(BSPvpForgeTestUtil::AtHome(), FBSPvpForgeConfig());
	R.Give(5000, 90, 90, 0);
	// Act
	const FString First = BSPvpForgeRules::NextBuy(R.Build());
	const FBSForgeAnswer A = R.Session.Ask(First, R.Access, R.Stats, R.Purse);
	const FString Second = BSPvpForgeRules::NextBuy(R.Build());
	// Assert
	BS_TRUE("il pousse la voie commencée", A.bOk && First.StartsWith(TEXT("track:")) && Second == First);
	BS_PASS;
}

#endif
