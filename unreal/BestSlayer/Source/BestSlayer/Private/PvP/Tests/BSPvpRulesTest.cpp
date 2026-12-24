// Débordement : scénarios lisibles du portage (lecture des réglages, cas limites que Godot ne couvre pas, enchaînements).
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.PvP; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh pvp

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSPvpTestData.h"
#include "PvP/BSDebordementRules.h"
#include "PvP/BSDebordementSends.h"
#include "PvP/BSPvpCombatRules.h"
#include "PvP/BSPvpEconomy.h"

BS_TEST(FBSPvpConfigReadsGameDataTest, "BestSlayer.PvP.ConfigReadsGameData")
{
	// Arrange / Act : les vrais JSON du jeu
	const FBSDebordementConfig Deb = BSPvpTestData::Debordement();
	const FBSPvpEconomyConfig Eco = BSPvpTestData::Economy();
	const FBSPvpCombatConfig Cmb = BSPvpTestData::Combat();
	// Assert : chaque famille de réglages est lue (pas restée au défaut de Godot)
	BS_TRUE("étriers du Fanal lus", Deb.bHasStirrups);
	BS_TRUE("plafond de perte normal lu", Deb.bHasOverflowCap);
	BS_TRUE("plafond de perte en mort subite lu", Deb.bHasSuddenCap);
	BS_TRUE("cadeau empoisonné présent", Deb.bHasGift);
	BS_TRUE("au moins 5 envois de monstres", Deb.Sends.Num() >= 5);
	BS_TRUE("le mini-boss est un envoi", Deb.FindSend(TEXT("miniboss")) != nullptr);
	BS_FALSE("les réglages communs de sends ne sont pas des envois", Deb.FindSend(TEXT("spread")) != nullptr);
	BS_TRUE("le Champion a des affixes", Deb.FindSend(TEXT("champion")) && Deb.FindSend(TEXT("champion"))->Affixes.Num() > 0);
	BS_TRUE("deux malédictions", Deb.CurseDurations.Num() >= 2);
	BS_TRUE("deux Brèches du boss commun", Deb.BossBreachesS.Num() >= 2);
	BS_TRUE("prix des envois lus", Eco.TrollCosts.Num() >= 9);
	BS_TRUE("unités des envois lues", Eco.SendUnits.Num() >= 4);
	BS_TRUE("quatre coefficients de héros infligés", Cmb.HeroDamageDealt.Num() >= 4);
	BS_TRUE("quatre coefficients de héros subis", Cmb.HeroDamageTaken.Num() >= 4);
	BS_PASS;
}

BS_TEST(FBSPvpOverflowDrainsFanalTest, "BestSlayer.PvP.OverflowDrainsFanal")
{
	// Arrange : une moitié débordée pendant 10 s hors ouverture, puis en mort subite
	const FBSDebordementConfig Deb = BSPvpTestData::Debordement();
	const float Max = Deb.FanalHealth;
	const float Over = Deb.OverflowThreshold + 5.f;
	float Hp = Max;
	// Act : 10 s à 60 ticks, après la coque d'ouverture
	for (int32 Tick = 0; Tick < 600; ++Tick)
	{
		Hp = BSDebordementRules::ApplyLoss(Hp, BSDebordementRules::OverflowLossPerS(Over, false, Deb) / 60.f, Max, Deb.OpeningFanalUntilS + 1.f, Deb);
	}
	const float NormalLost = Max - Hp;
	const float SuddenRate = BSDebordementRules::OverflowLossPerS(Over, true, Deb, 0.f);
	// Assert : la perte suit F-P9 (d × excès, borné), la mort subite saigne plus vite, une moitié propre ne perd rien
	BS_NEAR("10 s de débordement = 10 × d × excès (borné)", NormalLost, 10.f * BSDebordementRules::OverflowLossPerS(Over, false, Deb), 0.05);
	BS_TRUE("mort subite plus rapide", SuddenRate > BSDebordementRules::OverflowLossPerS(Over, false, Deb));
	BS_NEAR("moitié propre hors mort subite : aucune perte", BSDebordementRules::OverflowLossPerS(0.f, false, Deb), 0.0, 1e-6);
	BS_TRUE("mort subite : usure même moitié propre", BSDebordementRules::OverflowLossPerS(0.f, true, Deb) > 0.f);
	BS_PASS;
}

BS_TEST(FBSPvpOpeningShellHoldsTest, "BestSlayer.PvP.OpeningShellHolds")
{
	// Arrange
	const FBSDebordementConfig Deb = BSPvpTestData::Debordement();
	const float Max = Deb.FanalHealth;
	// Act : une perte énorme pendant l'ouverture, puis juste après
	const float During = BSDebordementRules::ApplyLoss(Max, Max, Max, Deb.OpeningFanalUntilS - 1.f, Deb);
	const float After = BSDebordementRules::ApplyLoss(Max, Max, Max, Deb.OpeningFanalUntilS, Deb);
	// Assert
	BS_NEAR("pendant l'ouverture : plancher de la coque", During, Deb.OpeningFanalFloor * Max, 1e-3);
	BS_NEAR("après l'ouverture : le Fanal peut tomber", After, 0.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSPvpBreachGuardsZeroStepTest, "BestSlayer.PvP.BreachGuardsZeroStep")
{
	// Arrange : réglage cassé (pas nul) qui ferait boucler Godot sans fin
	FBSDebordementConfig Deb;
	Deb.BreachEveryS = 0.f;
	// Act
	const FBSBreachState S = BSDebordementRules::BreachState(500.f, Deb);
	// Assert : pas de boucle, aucune Brèche
	BS_FALSE("aucune Brèche ouverte", S.bOpen);
	BS_EQ("aucune Brèche passée", S.Index, -1);
	BS_PASS;
}

BS_TEST(FBSPvpMirrorFoldsSymmetricTest, "BestSlayer.PvP.MirrorFoldsSymmetric")
{
	// Arrange : un point quelconque et son symétrique
	const FBSDebordementConfig Deb = BSPvpTestData::Debordement();
	const float Half = BSPvpTestData::Half();
	const FVector2D P(-7.0, 3.0);
	// Act
	const FVector2D Red = BSDebordementRules::Fold(P, EBSPvpTeam::Rouge, Deb, Half);
	const FVector2D Blue = BSDebordementRules::Fold(BSDebordementRules::Mirror(P), EBSPvpTeam::Bleu, Deb, Half);
	// Assert : les deux moitiés sont des miroirs exacts, hors de la fosse, dans leur zone
	BS_NEAR("x en miroir", Red.X, -Blue.X, 1e-5);
	BS_NEAR("z identique", Red.Y, Blue.Y, 1e-5);
	BS_TRUE("rouge dans sa moitié", BSDebordementRules::ZoneOf(Red, Deb) == EBSPvpZone::Rouge);
	// Fosse : aucun monstre de moitié n'y vise, d'un côté ni de l'autre
	const FVector2D InPit(3.0, 0.0);
	BS_FALSE("fosse hors de vue des monstres bleus", BSDebordementRules::Sees(EBSPvpTeam::Bleu, InPit, Deb));
	BS_FALSE("ni des rouges", BSDebordementRules::Sees(EBSPvpTeam::Rouge, FVector2D(-3.0, 0.0), Deb));
	BS_TRUE("chacun voit sa moitié", BSDebordementRules::Sees(EBSPvpTeam::Rouge, Red, Deb) && BSDebordementRules::Sees(EBSPvpTeam::Bleu, Blue, Deb)
		&& !BSDebordementRules::Sees(EBSPvpTeam::Rouge, Blue, Deb));
	BS_TRUE("un Pétard envoyé par Rouge épargne Rouge", BSDebordementRules::SparedByBlast(true, EBSPvpTeam::Rouge, EBSPvpTeam::Rouge));
	BS_FALSE("pas Bleu", BSDebordementRules::SparedByBlast(true, EBSPvpTeam::Rouge, EBSPvpTeam::Bleu));
	BS_FALSE("un monstre de vague n'épargne personne", BSDebordementRules::SparedByBlast(false, EBSPvpTeam::Rouge, EBSPvpTeam::Rouge));
	BS_TRUE("bleu dans sa moitié", BSDebordementRules::ZoneOf(Blue, Deb) == EBSPvpZone::Bleu);
	BS_PASS;
}

BS_TEST(FBSPvpSalvoThenBurstCapsTest, "BestSlayer.PvP.SalvoThenBurstCaps")
{
	// Arrange : une salve de 10 paquets de 30 sur une victime de 200 PV, au même tick
	const FBSPvpCombatConfig Cmb = BSPvpTestData::Combat();
	FBSPvpSalvoTracker Salvo;
	FBSPvpBurstWindow Burst;
	float Kept = 0.f;
	float Admitted = 0.f;
	// Act : amorti par action, puis plafond par seconde
	for (int32 I = 0; I < 10; ++I)
	{
		const float Part = Salvo.Add(30.f, 200.f, false, Cmb);
		Kept += Part;
		Admitted += Burst.Admit(Part, 0, 200.f, Cmb);
	}
	// Assert : jamais plus que le plafond d'une action, ni que le plafond par seconde
	BS_NEAR("amorti : plafond d'une action", Kept, Cmb.HitCapShare * 200.f, 1e-3);
	BS_TRUE("plafond par seconde respecté", Admitted <= Cmb.HeroBurstCapPerS * 200.f + 1e-3f);
	// une seconde plus tard, la fenêtre est libre
	BS_NEAR("fenêtre glissante libérée", Burst.Admit(5.f, Cmb.HeroBurstWindowTicks, 200.f, Cmb), 5.0, 1e-5);
	BS_PASS;
}

BS_TEST(FBSPvpSendFlowTest, "BestSlayer.PvP.SendFlow")
{
	// Arrange : la meute à la vague 1 puis 12, et le mini-boss
	const FBSDebordementConfig Deb = BSPvpTestData::Debordement();
	const FBSPvpEconomyConfig Eco = BSPvpTestData::Economy();
	// Act
	const int32 Early = BSPvpEconomy::SendPrice(TEXT("pack"), 1, Eco);
	const int32 Late = BSPvpEconomy::SendPrice(TEXT("pack"), 12, Eco);
	const TArray<FBSPvpSendEntry> Pack = BSDebordementSends::SendEntries(TEXT("pack"), BSPvpEconomy::SendUnits(TEXT("pack"), 12, Eco), Deb);
	const TArray<FBSPvpSendEntry> Boss = BSDebordementSends::SendEntries(TEXT("miniboss"), 1, Deb);
	// Assert : le prix suit s(w), la meute grossit moins vite que le prix, le mini-boss est seul et marqué
	BS_TRUE("plus cher en fin de partie", Late > Early);
	BS_TRUE("meute d'au moins une unité", Pack.Num() >= 1);
	BS_EQ("mini-boss : un seul ennemi", Boss.Num(), 1);
	BS_TRUE("mini-boss marqué", Boss.Num() == 1 && Boss[0].bMiniboss && Boss[0].bElite && Boss[0].bNoPool);
	BS_FALSE("ouvert trop tôt", BSPvpEconomy::SendUnlocked(TEXT("miniboss"), Eco.UnlockMinibossS - 1.f, Eco));
	BS_TRUE("ouvert à l'heure", BSPvpEconomy::SendUnlocked(TEXT("miniboss"), Eco.UnlockMinibossS, Eco));
	BS_PASS;
}

#endif
