// Débordement : une partie entière en logique pure (FBSPvpMatch), sur les vraies données du jeu.
// Cloud : bash unreal/tools/cloud-tests/run.sh pvp

#include "../../Tests/BSTestMacros.h"

#include <cstdio>

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSPvpMatchUtil.h"
#include "PvP/BSDebordementLayout.h"
#include "PvP/BSFanalRules.h"
#include "PvP/BSPvpBotPilot.h"

BS_TEST(FBSPvpMatchWavesTest, "BestSlayer.PvP.PartieVagues")
{
	using namespace BSPvpMatchUtil;
	FWorld W(Setup());
	W.Run(4.9f);
	BS_EQ("aucune vague pendant la préparation", W.Count(EBSPvpEventType::WaveStarted), 0);
	W.Run(6.f);
	BS_EQ("une vague dans chaque moitié", W.Count(EBSPvpEventType::WaveStarted), 2);
	BS_TRUE("des monstres sont sortis", W.Match.Monsters().Num() > 0);
	for (const FBSPvpMonster& M : W.Match.Monsters())
	{
		const EBSPvpZone Z = BSDebordementRules::ZoneOf(M.At, W.Match.GetSetup().Debordement);
		BS_TRUE("chaque monstre naît dans sa moitié", Z == (M.Zone == EBSPvpTeam::Rouge ? EBSPvpZone::Rouge : EBSPvpZone::Bleu));
		BS_TRUE("annoncé avant de sortir", M.SpawnedAt > 5.f + M.MarkerS - 0.05f);
	}
	// Une moitié vidée avance seule : l'autre garde sa vague
	for (int32 i = 0; i < 120; ++i) { W.Run(0.5f); W.Clear(EBSPvpTeam::Rouge, 1); }
	BS_TRUE("la moitié vidée prend de l'avance", W.Match.WaveOf(EBSPvpTeam::Rouge) > W.Match.WaveOf(EBSPvpTeam::Bleu));
	BS_TRUE("la Rancune vient des kills", W.Match.RancuneOf(EBSPvpTeam::Rouge) > 10.f);
	BS_NEAR("rien pour qui ne tue pas", W.Match.RancuneOf(EBSPvpTeam::Bleu), 0.0, 0.001);
	BS_TRUE("plafond de vivants tenu", W.Match.Room(EBSPvpTeam::Bleu) >= 0);
	BS_PASS;
}

BS_TEST(FBSPvpMatchOverflowTest, "BestSlayer.PvP.PartieDebordement")
{
	using namespace BSPvpMatchUtil;
	FWorld W(Setup());
	// Le bleu ne tue rien ; le rouge vide sa moitié
	for (int32 i = 0; i < 1300 && !W.Match.IsFinished(); ++i) { W.Run(1.f); W.Clear(EBSPvpTeam::Rouge, 1); }
	BS_TRUE("la moitié pleine perd la partie", W.Match.GetWinner() == EBSPvpWinner::Rouge);
	BS_NEAR("le Fanal rouge est intact ou presque", W.Match.FanalRatio(EBSPvpTeam::Rouge), 1.0, 0.35);
	BS_EQ("une seule décision", W.Count(EBSPvpEventType::Decided), 1);
	const float At = W.Match.Clock();
	W.Run(1.f);
	BS_NEAR("l'horloge s'arrête à la fin", W.Match.Clock(), At, 0.001);
	BS_PASS;
}

BS_TEST(FBSPvpMatchBreachTest, "BestSlayer.PvP.PartieBreche")
{
	using namespace BSPvpMatchUtil;
	FWorld W(Setup(149.f));
	W.Run(0.5f);
	BS_NEAR("Fanal hors d'atteinte, Brèches fermées", W.Match.HitFanal(EBSPvpTeam::Bleu, 1), 0.0, 0.0);
	FBSPvpDuelHit Hit;
	Hit.AttackerSlot = 1;
	Hit.PveDamage = 40.f;
	Hit.Tag = TEXT("combo");
	BS_TRUE("pas de duel non plus", W.Match.HitHero(2, Hit).bCapped);
	W.Run(1.f);
	BS_TRUE("Brèches ouvertes à 150 s", W.Match.Breach().bOpen);
	W.Heroes[0].At = FVector2D(27.0, 6.0);
	W.Run(Dt);
	const float Defended = W.Match.HitFanal(EBSPvpTeam::Bleu, 1);
	BS_TRUE("le Fanal adverse encaisse", Defended > 0.f);
	int32 Admitted = 1;
	for (int32 i = 0; i < 20; ++i) { Admitted += W.Match.HitFanal(EBSPvpTeam::Bleu, 1) > 0.f ? 1 : 0; }
	BS_TRUE("cadence limitée par attaquant", Admitted <= FMath::CeilToInt(static_cast<float>(W.Match.GetSetup().Match.FanalHitsPerS)));
	W.Heroes[1].bAlive = false;
	W.Run(1.f);
	BS_TRUE("sans défenseur il encaisse plus", W.Match.HitFanal(EBSPvpTeam::Bleu, 1) > Defended);
	BS_NEAR("jamais sur son propre Fanal", W.Match.HitFanal(EBSPvpTeam::Bleu, 2), 0.0, 0.0);
	W.Heroes[1].bAlive = true;
	W.Heroes[1].Health = 12.f;
	W.Heroes[0].At = FVector2D(-20.0, 6.0);
	W.Heroes[1].At = FVector2D(27.0, -10.0); // à plus de 40 m l'un de l'autre : le duel vaut à toute portée (H61)
	W.Run(Dt);
	const FBSPvpDuelOutcome Out = W.Match.HitHero(2, Hit);
	BS_TRUE("duel : le coup passe, réduit", Out.Damage > 0.f && Out.Damage < 40.f);
	BS_TRUE("bilan borné par les PV restants", W.Match.Stats().Player(1).HeroDamage <= 12);
	W.Heroes[0].At = FVector2D(27.0, 6.0);
	W.Match.OnHeroKilled(2, 1);
	BS_EQ("KO compté", W.Match.Stats().Player(1).Kos, 1);
	W.Flush();
	const FBSPvpEvent* Down = W.Last(EBSPvpEventType::HeroDown);
	BS_TRUE("mise à terre annoncée", Down && Down->Slot == 2 && Down->Id == 1 && Down->Team == EBSPvpTeam::Bleu);
	W.Run(44.f);
	BS_FALSE("Brèches refermées", W.Match.Breach().bOpen);
	BS_EQ("envahisseur pas encore renvoyé", W.Count(EBSPvpEventType::ReturnHero), 0);
	W.Run(3.5f);
	BS_EQ("envahisseur renvoyé après le sursis", W.Count(EBSPvpEventType::ReturnHero), 1);
	BS_TRUE("devant son Fanal", W.Heroes[0].At.X < 0.0);
	BS_PASS;
}

BS_TEST(FBSPvpMatchSendsTest, "BestSlayer.PvP.PartieEnvois")
{
	using namespace BSPvpMatchUtil;
	const FBSPvpMatchSetup S0 = Setup();
	FWorld W(S0);
	W.Run(6.f);
	BS_TRUE("sans Rancune, refusé", W.Match.RequestSend(EBSPvpTeam::Rouge, TEXT("pack")).Reason != EBSPvpRefusal::None);
	BS_TRUE("inconnu", W.Match.RequestSend(EBSPvpTeam::Rouge, TEXT("dragon")).Reason == EBSPvpRefusal::Unknown);
	for (int32 i = 0; i < 240 && (W.Match.RancuneOf(EBSPvpTeam::Rouge) < 80.f || W.Match.Clock() < 95.f); ++i) { W.Run(1.f); W.Clear(EBSPvpTeam::Rouge, 1); W.Clear(EBSPvpTeam::Bleu, 2); }
	// Une moitié pleine refuserait l'envoi : la vague en cours est vidée juste avant
	W.Clear(EBSPvpTeam::Bleu, 2);
	const float Before = W.Match.RancuneOf(EBSPvpTeam::Rouge);
	const FBSPvpSendResult R = W.Match.RequestSend(EBSPvpTeam::Rouge, TEXT("pack"), FString(), 1);
	W.Flush();
	BS_TRUE("envoi parti", R.bOk);
	BS_NEAR("prix débité une fois", Before - W.Match.RancuneOf(EBSPvpTeam::Rouge), R.Price, 0.01);
	W.Run(1.f);
	int32 Sent = 0;
	for (const FBSPvpMonster& M : W.Match.Monsters())
	{
		if (M.bSent) { ++Sent; BS_TRUE("chez l'adversaire", M.Zone == EBSPvpTeam::Bleu && M.At.X > 0.0); }
	}
	BS_EQ("autant de monstres qu'annoncé", Sent, R.Units);
	const TArray<FBSPvpMenuEntry> Menu = W.Match.Menu(EBSPvpTeam::Rouge);
	BS_EQ("neuf lignes au menu", Menu.Num(), 9);
	BS_TRUE("le mini-boss attend son heure", Menu.Last().Reason == EBSPvpRefusal::Locked && Menu.Last().UnlockS > W.Match.Clock());
	// Malédiction : active, puis levée à l'heure dite
	BS_TRUE("recharge entre deux envois", W.Match.RequestSend(EBSPvpTeam::Rouge, TEXT("curse_fog"), FString(), 1).Reason == EBSPvpRefusal::Cooldown);
	W.Run(S0.Debordement.TrollCooldownS + 0.1f);
	const FBSPvpSendResult Fog = W.Match.RequestSend(EBSPvpTeam::Rouge, TEXT("curse_fog"), FString(), 1);
	if (Fog.bOk)
	{
		BS_TRUE("brouillard sur le bleu", W.Match.CurseLeft(EBSPvpTeam::Bleu, TEXT("curse_fog")) > 5.f);
		BS_TRUE("les bots le savent", W.Match.Sense(FVector2D::ZeroVector, 1.f).bFog[BSPvpTeams::Index(EBSPvpTeam::Bleu)]);
		BS_NEAR("pas sur le rouge", W.Match.CurseLeft(EBSPvpTeam::Rouge, TEXT("curse_fog")), 0.0, 0.0);
		W.Run(W.Match.CurseLeft(EBSPvpTeam::Bleu, TEXT("curse_fog")) + 0.1f);
		BS_NEAR("levé", W.Match.CurseLeft(EBSPvpTeam::Bleu, TEXT("curse_fog")), 0.0, 0.0);
	}
	BS_TRUE("le brouillard est parti", Fog.bOk);
	BS_PASS;
}

BS_TEST(FBSPvpMatchConfirmTest, "BestSlayer.PvP.PartieConfirmation")
{
	using namespace BSPvpMatchUtil;
	FBSPvpMatchSetup S = Setup(700.f);
	FWorld W(S);
	W.Heroes.Add(Hero(3, FVector2D(-25.0, 3.0)));
	W.Heroes.Add(Hero(4, FVector2D(25.0, 3.0), true));
	W.Run(8.f);
	auto Fill = [&W](EBSPvpTeam Team, int32 Slot, float Want)
	{
		for (int32 i = 0; i < 300 && W.Match.RancuneOf(Team) < Want; ++i) { W.Run(1.f); W.Clear(EBSPvpTeam::Rouge, 1); W.Clear(EBSPvpTeam::Bleu, 2); }
		W.Clear(BSDebordementRules::Other(Team), Slot);
	};
	Fill(EBSPvpTeam::Rouge, 1, 150.f);
	const FBSPvpSendResult Ask = W.Match.RequestSend(EBSPvpTeam::Rouge, TEXT("miniboss"), FString(), 1);
	BS_TRUE("le mini-boss demande l'accord", Ask.Reason == EBSPvpRefusal::Confirm);
	BS_TRUE("rien d'autre pendant l'attente", W.Match.RequestSend(EBSPvpTeam::Rouge, TEXT("pack"), FString(), 1).Reason == EBSPvpRefusal::Pending);
	BS_TRUE("pas soi-même", W.Match.ConfirmSend(EBSPvpTeam::Rouge, 1).Reason == EBSPvpRefusal::Self);
	BS_TRUE("pas l'adversaire", W.Match.ConfirmSend(EBSPvpTeam::Rouge, 2).Reason == EBSPvpRefusal::Nothing);
	const FBSPvpSendResult Go = W.Match.ConfirmSend(EBSPvpTeam::Rouge, 3);
	W.Flush();
	BS_TRUE("l'allié confirme : il part", Go.bOk);
	BS_EQ("annonce du mini-boss", W.Count(EBSPvpEventType::MinibossIncoming), 1);
	W.Run(4.f);
	bool bOut = false;
	for (const FBSPvpMonster& M : W.Match.Monsters()) { bOut = bOut || (M.bMiniboss && M.HealthScale > 2.0 && M.VisualScale > 1.f); }
	BS_TRUE("sorti, plus grand et plus solide", bOut);
	// Sans réponse, la demande tombe
	Fill(EBSPvpTeam::Rouge, 1, 150.f);
	W.Run(30.f);
	W.Clear(EBSPvpTeam::Bleu, 2);
	for (int32 i = 0; i < 100; ++i) { W.Run(1.f); W.Clear(EBSPvpTeam::Rouge, 1); W.Clear(EBSPvpTeam::Bleu, 2); }
	BS_TRUE("le mini-boss revient après sa recharge", W.Match.RequestSend(EBSPvpTeam::Rouge, TEXT("miniboss"), FString(), 1).Reason == EBSPvpRefusal::Confirm);
	W.Run(S.Debordement.ConfirmWindowS + 0.2f);
	BS_FALSE("demande tombée", W.Match.Pending(EBSPvpTeam::Rouge).bActive);
	const FBSPvpEvent* Refused = W.Last(EBSPvpEventType::SendResolved);
	BS_TRUE("motif : sans accord", Refused && Refused->Reason == EBSPvpRefusal::Unconfirmed);
	BS_PASS;
}

BS_TEST(FBSPvpMatchBossTest, "BestSlayer.PvP.PartieBossCommun")
{
	using namespace BSPvpMatchUtil;
	FWorld W(Setup(689.f));
	W.Run(BSPvpMatchUtil::Dt);
	BS_EQ("la prochaine Brèche amène un boss", W.Match.NextBreachBoss(), 0);
	W.Run(2.f);
	BS_EQ("un boss au centre", W.Count(EBSPvpEventType::BossSpawned), 1);
	BS_TRUE("vivant", W.Match.IsBossAlive() && W.Match.BossMaxHealth() > 500.f);
	const float Rancune = W.Match.RancuneOf(EBSPvpTeam::Bleu);
	W.Match.OnBossDamaged(EBSPvpTeam::Rouge, W.Match.BossMaxHealth() * 0.3f);
	W.Match.OnBossDamaged(EBSPvpTeam::Bleu, W.Match.BossMaxHealth() * 0.7f);
	W.Match.OnBossKilled();
	W.Flush();
	const FBSPvpEvent* Won = W.Last(EBSPvpEventType::BossDefeated);
	BS_TRUE("à qui a le plus frappé", Won && Won->Winner == EBSPvpWinner::Bleu);
	BS_TRUE("Rancune versée", W.Match.RancuneOf(EBSPvpTeam::Bleu) > Rancune);
	BS_EQ("une offre pour son héros", W.Count(EBSPvpEventType::BossOffer), 1);
	W.Run(5.f);
	BS_EQ("une seule sortie par créneau", W.Count(EBSPvpEventType::BossSpawned), 1);

	// Personne ne le tue : il se retire et paie chacun à la mesure de ses coups
	FWorld Q(Setup(689.f));
	Q.Run(2.f);
	Q.Match.OnBossDamaged(EBSPvpTeam::Rouge, Q.Match.BossMaxHealth() * 0.5f);
	for (int32 i = 0; i < 50; ++i) { Q.Run(1.f); Q.Clear(EBSPvpTeam::Rouge, 1); Q.Clear(EBSPvpTeam::Bleu, 2); }
	BS_EQ("retiré à la fermeture", Q.Count(EBSPvpEventType::BossWithdrawn), 1);
	BS_EQ("une part, au rouge seul", Q.Count(EBSPvpEventType::BossPartial), 1);
	BS_PASS;
}

BS_TEST(FBSPvpMatchGiftTest, "BestSlayer.PvP.PartieCadeau")
{
	using namespace BSPvpMatchUtil;
	FBSPvpMatchSetup S = Setup(200.f);
	FWorld W(S);
	auto Send = [&W]()
	{
		for (int32 i = 0; i < 200; ++i)
		{
			W.Run(1.f);
			W.Clear(EBSPvpTeam::Rouge, 1);
			W.Clear(EBSPvpTeam::Bleu, 2);
			if (W.Match.RequestSend(EBSPvpTeam::Rouge, TEXT("gift"), FString(), 1).bOk) { break; }
		}
		W.Flush();
	};
	Send();
	BS_EQ("un cadeau posé", W.Match.Gifts().Num(), 1);
	const FBSPvpGift G = W.Match.Gifts()[0];
	BS_TRUE("chez l'adversaire", G.Target == EBSPvpTeam::Bleu && G.At.X > 0.0);
	BS_NEAR("mèche entière", W.Match.FuseRatio(G), 1.0, 0.02);
	BS_FALSE("l'envoyeur ne l'ouvre pas", W.Match.OpenGift(G.Id, 1));
	BS_TRUE("la cible l'ouvre", W.Match.OpenGift(G.Id, 2));
	W.Flush();
	BS_EQ("or ou Pétards, jamais les deux", W.Count(EBSPvpEventType::GiftOpened) + W.Count(EBSPvpEventType::GiftExploded), 1);
	BS_FALSE("une seule fois", W.Match.OpenGift(G.Id, 2));
	Send();
	BS_EQ("un second cadeau", W.Match.Gifts().Num(), 1);
	const int32 Blasts = W.Count(EBSPvpEventType::GiftExploded);
	W.Run(S.Match.GiftFuseS + 0.1f);
	BS_EQ("laissé là, il explose", W.Count(EBSPvpEventType::GiftExploded), Blasts + 1);
	BS_EQ("plus rien au sol", W.Match.Gifts().Num(), 0);
	BS_PASS;
}

BS_TEST(FBSPvpMatchEndTest, "BestSlayer.PvP.PartieFin")
{
	using namespace BSPvpMatchUtil;
	FWorld W(Setup(899.f));
	const float Calm = W.Match.RespawnSeconds(1);
	for (int32 i = 0; i < 330 && !W.Match.IsFinished(); ++i) { W.Run(1.f); W.Clear(EBSPvpTeam::Rouge, 1); W.Clear(EBSPvpTeam::Bleu, 2); }
	BS_EQ("mort subite annoncée une fois", W.Count(EBSPvpEventType::SuddenDeath), 1);
	BS_TRUE("la partie finit toujours", W.Match.IsFinished());
	BS_TRUE("retour plus long en mort subite", W.Match.RespawnSeconds(1) > Calm);
	FWorld A(Setup());
	A.Run(10.f);
	A.Match.Abandon(EBSPvpTeam::Rouge);
	BS_TRUE("abandon : l'autre gagne", A.Match.GetWinner() == EBSPvpWinner::Bleu && A.Match.GetEndReason() == TEXT("abandoned"));
	BS_PASS;
}

BS_TEST(FBSPvpEscapeTest, "BestSlayer.PvP.MonstreSortiRamene")
{
	using namespace BSPvpMatchUtil;
	FWorld W(Setup());
	W.Run(30.f);
	BS_TRUE("des monstres", W.Match.Monsters().Num() > 1);
	const FBSPvpMonster Lost = W.Match.Monsters()[0];
	const FBSPvpMonster Kept = W.Match.Monsters()[1];
	const float Half = W.Match.GetSetup().Half;
	// Au pied du mur de la cour : il se bat encore. Cinq mètres derrière : perdu
	const TArray<FVector2D> None;
	const auto Wait = [&](const FVector2D& At, float Seconds)
	{
		TArray<FBSWaveTracked> Out;
		for (float T = 0.f; T < Seconds; T += Dt)
		{
			if (Out.Num() == 0) { W.Match.MoveMonster(Lost.Id, At, 0.5f); }
			W.Match.MoveMonster(Kept.Id, FVector2D(10.0, Half - 0.5f), 0.5f);
			for (const FBSWaveTracked& B : W.Match.RecoverEscaped(Dt, W.Ground, None)) { Out.Add(B); }
		}
		return Out;
	};
	const double Side = BSDebordementRules::Side(Lost.Zone);
	BS_EQ("dans la cour, au-delà du carré du solo : laissé", Wait(FVector2D(Side * (Half - 1.0), 0.0), 4.f).Num(), 0);
	BS_EQ("sorti un instant : laissé", Wait(FVector2D(Side * (Half + 5.0), 3.0), 1.5f).Num(), 0);
	BS_EQ("revenu seul : le temps repart", Wait(FVector2D(Side * 20.0, 12.0), 0.1f).Num(), 0);
	for (const FVector2D& Behind : {FVector2D(Side * (Half + 5.0), 3.0), FVector2D(Side * 15.0, -Half - 5.0), FVector2D(-Side * (Half + 5.0), 8.0)})
	{
		const TArray<FBSWaveTracked> Back = Wait(Behind, 3.f);
		BS_EQ("ramené une fois, en moins de 3 s", Back.Num(), 1);
		BS_EQ("lui seul", Back[0].Id, Lost.Id);
		BS_TRUE("dans sa moitié", Back[0].At.X * Side > 0.0);
		BS_TRUE("dans la cour", FMath::Abs(Back[0].At.X) < Half && FMath::Abs(Back[0].At.Y) < Half);
	}
	BS_PASS;
}

BS_TEST(FBSPvpMatchReplayTest, "BestSlayer.PvP.PartieDeterministe")
{
	using namespace BSPvpMatchUtil;
	// Même graine, mêmes gestes : mêmes monstres, mêmes places
	double Sum[2] = {0.0, 0.0};
	int32 Total[2] = {0, 0};
	for (int32 r = 0; r < 2; ++r)
	{
		FWorld W(Setup(0.f, true));
		for (int32 i = 0; i < 150; ++i) { W.Run(1.f); W.Clear(EBSPvpTeam::Rouge, 1); W.Clear(EBSPvpTeam::Bleu, 2); }
		for (const FBSPvpEvent& E : W.Log)
		{
			if (E.Type == EBSPvpEventType::MonsterArrived) { ++Total[r]; Sum[r] += E.Monster.At.X * 3.0 + E.Monster.At.Y + E.Monster.AISeed % 97; }
		}
		BS_TRUE("l'équipe de bots envoie seule", W.Count(EBSPvpEventType::SendLaunched) >= 2);
	}
	BS_EQ("même nombre", Total[0], Total[1]);
	BS_NEAR("mêmes places", Sum[0], Sum[1], 0.0);
	BS_PASS;
}

BS_TEST(FBSPvpPilotTest, "BestSlayer.PvP.PiloteBot")
{
	using namespace BSPvpMatchUtil;
	const FBSPvpMatchSetup S = Setup();
	const FBSDebordementLayout Arena = FBSDebordementLayout::Build(BSPvpTestData::Arena(), S.Debordement, 6);
	FWorld W(S);
	FBSPvpBotPilot Pilot;
	int32 Kills = 0;
	float Worst = 100.f;
	int32 Attacks = 0;
	// Le bot bleu marche à 6 m/s, tue ce qu'il frappe à portée ; 100 s sans jamais traverser un mur
	for (int32 i = 0; i < 6000; ++i)
	{
		W.Run(Dt);
		const FBSPvpBotFrame F = Pilot.NextFrame(2, W.Match.Sense(FVector2D::ZeroVector, 1.f), FBSPvpBotKit(), Arena.Paths, S.Debordement, S.Match.Bots);
		FBSPvpHero& Me = W.Heroes[1];
		const FVector2D Next(Me.At.X + F.Move.X * 6.0 * Dt, Me.At.Y + F.Move.Y * 6.0 * Dt);
		if (Arena.Clearance(Next, false) > 0.3f) { Me.At = Next; }
		Worst = FMath::Min(Worst, Arena.Clearance(Me.At, false));
		if (!F.bAttack) { continue; }
		++Attacks;
		int32 Hit = 0;
		for (const FBSPvpMonster& M : W.Match.Monsters()) { if ((M.At - Me.At).Size() < 3.0) { Hit = M.Id; } }
		if (Hit != 0) { W.Match.OnMonsterKilled(Hit, 2); ++Kills; }
	}
	BS_TRUE("il frappe", Attacks > 30);
	BS_TRUE("il défend sa moitié", Kills > 25);
	BS_TRUE("il reste dans l'arène", Worst > 0.f && W.Heroes[1].At.X > 0.0);
	BS_PASS;
}

BS_TEST(FBSPvpPilotDuelTest, "BestSlayer.PvP.PiloteDuel")
{
	using namespace BSPvpMatchUtil;
	const FBSPvpMatchSetup S = Setup();
	const FBSDebordementLayout Arena = FBSDebordementLayout::Build(BSPvpTestData::Arena(), S.Debordement, 6);
	// Le bot bleu face à un rouge entré chez lui, qui frappe une fois par seconde pendant 60 s
	bool bFog = false;
	int32 SkillsInPause = 0;
	const auto Duel = [&](bool bStrikes, int32& OutDashes, int32& OutPauses, int32& OutHits, double& OutSide)
	{
		FBSPvpBotPilot Pilot;
		int32 Quiet = 0;
		int32 Heavy = 0;
		OutDashes = OutPauses = OutHits = 0;
		OutSide = 1.0;
		for (int32 I = 0; I < 3600; ++I)
		{
			FBSPvpSensed World;
			World.bBreachOpen = true;
			World.BreachLeftS = 30.f;
			World.Pressure[BSPvpTeams::Index(EBSPvpTeam::Bleu)] = 1.f; // il reste défendre
			World.bFog[BSPvpTeams::Index(EBSPvpTeam::Bleu)] = bFog;
			FBSPvpSensedHero Me;
			Me.Id = 102; Me.Slot = 2; Me.Team = EBSPvpTeam::Bleu; Me.At = FVector2D(20.0, 0.0); Me.bBot = true;
			FBSPvpSensedHero Foe;
			Foe.Id = 101; Foe.Slot = 1; Foe.At = FVector2D(18.2, 0.0);
			Foe.bStriking = bStrikes && I % 60 < 7;
			World.Heroes = {Foe, Me};
			const FBSPvpBotFrame F = Pilot.NextFrame(2, World, FBSPvpBotKit(), Arena.Paths, S.Debordement, S.Match.Bots);
			if (F.bDash)
			{
				++OutDashes;
				OutSide = FMath::Min(OutSide, FMath::Abs(F.Move.Y));
			}
			if (F.bAttack) { ++OutHits; }
			Heavy = F.bAttack ? 0 : Heavy + (F.bSkill || F.bUltimate ? 1 : 0);
			if (Quiet == 30 && !bFog && Heavy > 0) { ++SkillsInPause; }
			Quiet = F.bAttack ? 0 : Quiet + 1;
			if (Quiet == 30) { ++OutPauses; }
		}
	};
	int32 Dashes = 0;
	int32 Pauses = 0;
	int32 Hits = 0;
	double Side = 0.0;
	Duel(true, Dashes, Pauses, Hits, Side);
	BS_TRUE("il esquive parfois, jamais toujours", Dashes >= 6 && Dashes <= 22);
	BS_TRUE("sur le côté", Side > 0.8);
	BS_TRUE("il frappe par séries", Hits > 80 && Pauses >= 10);
	BS_EQ("souffle : ni compétence ni ultime", SkillsInPause, 0);
	int32 FogDashes = 0;
	int32 FogHits = 0;
	bFog = true;
	Duel(true, FogDashes, Pauses, FogHits, Side);
	BS_TRUE("dans le brouillard, il esquive et frappe moins", FogDashes < Dashes && FogHits * 4 < Hits * 3);
	bFog = false;
	int32 Again = 0;
	Duel(true, Again, Pauses, Hits, Side);
	BS_EQ("même suite à chaque partie", Again, Dashes);
	Duel(false, Dashes, Pauses, Hits, Side);
	BS_EQ("rien à esquiver, pas de dash", Dashes, 0);
	BS_PASS;
}

BS_TEST(FBSPvpPilotItemsTest, "BestSlayer.PvP.PiloteObjets")
{
	using namespace BSPvpMatchUtil;
	const FBSPvpMatchSetup S = Setup();
	const FBSDebordementLayout Arena = FBSDebordementLayout::Build(BSPvpTestData::Arena(), S.Debordement, 6);
	struct FCount { int32 Hits = 0, Heavy = 0, Longest = 0; float Far = 0.f; };
	// Deux minutes au contact d'un héros qui montre un objet ; le bot avance à 6 m/s, l'autre ne bouge pas
	const auto Fight = [&](bool bBark, bool bShield, bool bBreaker)
	{
		FCount Out;
		FBSPvpBotPilot Pilot;
		FVector2D At(20.0, 0.0);
		int32 Row = 0, Quiet = 1000;
		for (int32 I = 0; I < 7200; ++I)
		{
			FBSPvpSensed World;
			World.bBreachOpen = true;
			World.BreachLeftS = 30.f;
			World.Pressure[BSPvpTeams::Index(EBSPvpTeam::Bleu)] = 1.f;
			FBSPvpSensedHero Me;
			Me.Id = 102; Me.Slot = 2; Me.Team = EBSPvpTeam::Bleu; Me.At = At; Me.bBot = true;
			FBSPvpSensedHero Foe;
			Foe.Id = 101; Foe.Slot = 1; Foe.At = FVector2D(18.2, 0.0);
			Foe.bBark = bBark; Foe.bShield = bShield; Foe.bBreaker = bBreaker;
			World.Heroes = {Foe, Me};
			const FBSPvpBotFrame F = Pilot.NextFrame(2, World, FBSPvpBotKit(), Arena.Paths, S.Debordement, S.Match.Bots);
			const FVector2D Next = At + F.Move * (6.0 / 60.0);
			if ((Next - Foe.At).Size() > 1.0) { At = Next; }
			Out.Far = FMath::Max(Out.Far, static_cast<float>((At - Foe.At).Size()));
			Out.Heavy += F.bSkill || F.bUltimate ? 1 : 0;
			++Quiet;
			if (!F.bAttack) { continue; }
			Row = Quiet > 25 ? 1 : Row + 1;
			Quiet = 0;
			++Out.Hits;
			Out.Longest = FMath::Max(Out.Longest, Row);
		}
		return Out;
	};
	const FCount Bare = Fight(false, false, false);
	const FCount Bark = Fight(true, false, false);
	const FCount Shield = Fight(false, true, false);
	const FCount Breaker = Fight(false, false, true);
	std::printf("        coups/lourds/série/recul : nu %d/%d/%d/%.1f m, écorce %d/%d, bouclier %d/%d, Garde brisée %d/%d/%d/%.1f m\n", Bare.Hits, Bare.Heavy, Bare.Longest, Bare.Far,
		Bark.Hits, Bark.Heavy, Shield.Hits, Shield.Heavy, Breaker.Hits, Breaker.Heavy, Breaker.Longest, Breaker.Far);
	BS_TRUE("sans objet, il sort ses gros coups", Bare.Heavy > 10 && Bare.Longest > 2);
	BS_TRUE("écorce ou bouclier : l'attaque simple d'abord", Bark.Heavy == 0 && Shield.Heavy == 0 && Bark.Hits > 80 && Shield.Hits > 80);
	BS_TRUE("Garde brisée : deux coups, puis hors de l'onde (3,5 m)", Breaker.Longest <= 2 && Breaker.Far > 3.5f && Breaker.Hits > 60);
	BS_PASS;
}

BS_TEST(FBSPvpFanalAnimTest, "BestSlayer.PvP.FanalAnime")
{
	const FBSFanalLookConfig Cfg = BSPvpTestData::Match().FanalLook;
	FBSFanalAnimator A(Cfg);
	for (int32 i = 0; i < 120; ++i) { A.Tick(1.f / 60.f); }
	const float Full = A.GetPose().FlameY;
	const float Rift = A.GetPose().RiftY;
	A.SetHealthRatio(0.3f);
	A.SetPressure(1.2f);
	A.Tick(1.f / 60.f);
	BS_TRUE("la flamme glisse, elle ne saute pas", A.GetPose().FlameY < Full && A.GetPose().FlameY > Full - 0.1f);
	for (int32 i = 0; i < 600; ++i) { A.Tick(1.f / 60.f); }
	BS_TRUE("flamme descendue", A.GetPose().FlameY < Full - 2.f);
	BS_TRUE("Faille montée", A.GetPose().RiftY > Rift + 4.f);
	BS_TRUE("déborde", A.GetPose().bOverflowing);
	BS_EQ("deux pinacles brisés", A.GetPose().Stage, 2);
	BS_NEAR("pas encore d'usure", A.GetPose().Wear, 0.0, 0.01);
	A.SetHealthRatio(0.1f);
	A.Tick(1.f / 60.f);
	BS_NEAR("ruine", A.GetPose().Wear, 1.0, 0.01);
	A.Collapse();
	for (int32 i = 0; i < 300; ++i) { A.Tick(1.f / 60.f); }
	BS_NEAR("effondrée", A.GetPose().Collapse, 1.0, 0.001);
	BS_NEAR("éteinte", A.GetPose().FlameScale, 0.0, 0.05);
	BS_PASS;
}

#endif
