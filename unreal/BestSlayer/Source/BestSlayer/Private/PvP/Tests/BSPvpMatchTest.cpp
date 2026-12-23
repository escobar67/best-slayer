// Débordement : une partie entière en logique pure (FBSPvpMatch), sur les vraies données du jeu.
// Cloud : bash unreal/tools/cloud-tests/run.sh pvp

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "../../Tests/BSWaveTestData.h"
#include "BSPvpTestData.h"
#include "PvP/BSDebordementLayout.h"
#include "PvP/BSFanalRules.h"
#include "PvP/BSPvpBotPilot.h"
#include "PvP/BSPvpMatch.h"

namespace BSPvpMatchUtil
{
	constexpr float Dt = 1.f / 60.f;

	inline FBSPvpMatchSetup Setup(float Offset = 0.f, bool bAuto = false)
	{
		FBSPvpMatchSetup S;
		S.Debordement = BSPvpTestData::Debordement();
		S.Economy = BSPvpTestData::Economy();
		S.Combat = BSPvpTestData::Combat();
		S.Match = BSPvpTestData::Match();
		S.Waves = BSWaveTestData::Tables(TEXT("normal"), TEXT("debordement"), false, TEXT("debordement"));
		S.Half = BSPvpTestData::Half();
		S.Seed = 77;
		S.ClockOffsetS = Offset;
		S.bAutoSend[1] = bAuto;
		return S;
	}

	inline FBSPvpHero Hero(int32 Slot, const FVector2D& At, bool bBot = false)
	{
		FBSPvpHero H;
		H.Slot = Slot;
		H.Team = BSPvpTeams::ForSlot(Slot);
		H.At = At;
		H.bBot = bBot;
		return H;
	}

	/** Partie avec un héros par équipe devant son Fanal, sauf placement contraire. */
	struct FWorld
	{
		FBSPvpMatch Match;
		TArray<FBSPvpHero> Heroes;
		BSWaveTestData::FGround Ground;
		TArray<FBSPvpEvent> Log;

		explicit FWorld(const FBSPvpMatchSetup& S) : Match(S)
		{
			Heroes.Add(Hero(1, FVector2D(-25.0, 0.0)));
			Heroes.Add(Hero(2, FVector2D(25.0, 0.0), true));
		}
		void Run(float Seconds)
		{
			const int32 N = FMath::RoundToInt(Seconds * 60.f);
			for (int32 i = 0; i < N && !Match.IsFinished(); ++i)
			{
				Match.SetHeroes(Heroes);
				Match.Step(Dt, Ground, TArray<FVector2D>());
				for (const FBSPvpEvent& E : Match.TakeEvents())
				{
					if (E.Type == EBSPvpEventType::ReturnHero)
					{
						for (FBSPvpHero& H : Heroes) { if (H.Slot == E.Slot) { H.At = E.At; } }
					}
					Log.Add(E);
				}
			}
		}
		void Flush() { for (const FBSPvpEvent& E : Match.TakeEvents()) { Log.Add(E); } }
		int32 Count(EBSPvpEventType Type) const
		{
			int32 N = 0;
			for (const FBSPvpEvent& E : Log) { if (E.Type == Type) { ++N; } }
			return N;
		}
		const FBSPvpEvent* Last(EBSPvpEventType Type) const
		{
			const FBSPvpEvent* Out = nullptr;
			for (const FBSPvpEvent& E : Log) { if (E.Type == Type) { Out = &E; } }
			return Out;
		}
		/** Tue les monstres natifs de la moitié, par le héros de l'équipe. */
		void Clear(EBSPvpTeam Zone, int32 Slot)
		{
			const TArray<FBSPvpMonster> List = Match.Monsters();
			for (const FBSPvpMonster& M : List) { if (M.Zone == Zone) { Match.OnMonsterKilled(M.Id, Slot); } }
		}
	};
}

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
	BS_TRUE("cadence limitée par attaquant", Admitted <= FMath::CeilToInt(W.Match.GetSetup().Match.FanalHitsPerS));
	W.Heroes[1].bAlive = false;
	W.Run(1.f);
	BS_TRUE("sans défenseur il encaisse plus", W.Match.HitFanal(EBSPvpTeam::Bleu, 1) > Defended);
	BS_NEAR("jamais sur son propre Fanal", W.Match.HitFanal(EBSPvpTeam::Bleu, 2), 0.0, 0.0);
	W.Heroes[1].bAlive = true;
	W.Heroes[1].Health = 12.f;
	W.Run(Dt);
	const FBSPvpDuelOutcome Out = W.Match.HitHero(2, Hit);
	BS_TRUE("duel : le coup passe, réduit", Out.Damage > 0.f && Out.Damage < 40.f);
	BS_TRUE("bilan borné par les PV restants", W.Match.Stats().Player(1).HeroDamage <= 12);
	W.Match.OnHeroKilled(2, 1);
	BS_EQ("KO compté", W.Match.Stats().Player(1).Kos, 1);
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
