// Ripostes de boss (BSBossRiposte) : ce que vit le joueur collé, avant (données du jeu) et après (réglages Unreal).
// Le duel est un modèle : tirage, recharges, patience et coups au sol sont le vrai code et les vraies données ; la durée
// active de chaque attaque et le jeu du héros sont simplifiés (table Moves). Cloud seulement : les réglages y sont lus.

#include "BSTestMacros.h"

#ifdef BS_CLOUD_TESTS

#include "BSBossJsonFixture.h"
#include "BSBossRiposteFixture.h"
#include "BSBossTunedFixture.h"
#include "Bosses/BSBossLogic.h"
#include "Bosses/BSBossRiposte.h"

namespace BSBossRiposteTest
{
	constexpr float Step = 1.f / 60.f;
	constexpr float Hero = 38.f;
	const FName BossIds[] = {TEXT("contremaitre"), TEXT("mere_crachat"), TEXT("grand_recycleur"), TEXT("astrarique")};

	/** Demi-largeur du corps au sol (m) : presentation.json > models > <boss> > body. */
	float Body(const FName& Id) { return Id == BossIds[0] ? 2.55f : Id == BossIds[1] ? 2.2f : Id == BossIds[2] ? 2.6f : 2.2f; }

	float Num(const std::string& Key, float Default = 0.f)
	{
		for (const BSBossRiposteFixture::FNum& N : BSBossRiposteFixture::Nums) { if (Key == N.Key) { return N.Value; } }
		return Default;
	}
	std::string Of(const FName& Id) { std::string Out; const FString S = Id.ToString(); for (int32 i = 0; i < S.Len(); ++i) { Out += static_cast<char>((*S)[i]); } return Out; }
	FName Text(const FName& Boss, const FName& Attack, const char* Key)
	{
		for (const BSBossRiposteFixture::FText& T : BSBossRiposteFixture::Texts)
		{
			if (Of(Boss) == T.Boss && Of(Attack) == T.Attack && std::string(Key) == T.Key) { return FName(T.Value); }
		}
		return NAME_None;
	}

	/**
	 * Attaques d'origine vues par un héros collé : durée active (s), touche-t-elle devant, dans le dos, temps (s) que le
	 * joueur moyen perd à l'esquiver, fenêtre et multiplicateur de dégâts à la fin. Couloirs et disques de bosses.json.
	 */
	struct FMove { const char* Id; float Active; bool bFront; bool bBack; float Lost; float OpenS; float OpenMult; };
	const FMove Moves[] = {
		{"hook", 1.6f, false, false, 0.f, 0.f, 1.f}, {"pilon", 1.1f, true, false, 0.8f, 0.f, 1.f}, {"chain", 1.8f, false, false, 0.f, 0.f, 1.f},
		{"furnace", 2.f, true, true, 1.f, 1.5f, 1.5f}, {"ram", 1.1f, false, false, 1.5f, 1.4f, 1.f}, {"leap", 1.f, false, false, 1.5f, 0.f, 1.f},
		{"mortar", 0.f, true, true, 0.6f, 0.f, 1.f}, {"jet", 2.f, true, true, 1.f, 0.f, 1.f}, {"brood", 0.f, false, false, 0.f, 0.f, 1.f},
		{"gulp", 2.f, false, false, 0.f, 0.f, 1.f}, {"pounce", 0.5f, true, true, 1.f, 0.f, 1.f},
		{"claws", 1.05f, true, false, 1.f, 0.f, 1.f}, {"press", 0.f, true, false, 0.8f, 0.f, 1.f}, {"cubes", 0.f, true, true, 0.5f, 0.f, 1.f},
		{"saws", 0.f, false, false, 0.5f, 0.f, 1.f}, {"magnet", 0.f, false, false, 0.8f, 0.f, 1.f}, {"meltdown", 2.f, false, false, 1.2f, 2.5f, 1.5f},
		{"orbits", 5.f, false, false, 0.f, 0.f, 1.f}, {"pendulum", 1.7f, true, true, 0.8f, 0.f, 1.f}, {"alignment", 0.6f, true, true, 0.6f, 0.f, 1.f},
		{"dial", 0.8f, true, true, 0.8f, 0.f, 1.f},
	};
	const FMove& MoveOf(const FName& Id)
	{
		for (const FMove& M : Moves) { if (Of(Id) == M.Id) { return M; } }
		static const FMove Riposte{"", 0.f, false, false, 0.f, 0.f, 1.f};
		return Riposte;
	}

	struct FSetup
	{
		FBSBossCommonData Common;
		FBSBossData Boss;
		TMap<FName, float> Contact;
		float PatienceMult = 1.f;
		bool bChains = false;
		bool bTuned = false;
	};
	FSetup Make(const FName& Id, bool bTuned, const char* Difficulty = "normal")
	{
		FSetup S;
		S.bTuned = bTuned;
		S.Common = bTuned ? BSBossTunedFixture::Common() : BSBossJsonFixture::Common();
		if (bTuned) { BSBossTunedFixture::Boss(Id, S.Boss); } else { BSBossJsonFixture::Boss(Id, S.Boss); }
		if (bTuned)
		{
			for (const char* K : {"gap", "patience", "rear_deg", "rear_reach"}) { S.Contact.Add(FName(K), Num(std::string("contact.") + K)); }
			const std::string D = std::string("difficulties.") + Difficulty;
			S.PatienceMult = Num(D + ".boss_patience_mult", 1.f);
			S.bChains = Num(D + ".boss_chains") > 0.f;
		}
		return S;
	}

	struct FDuel
	{
		/** Plus longue et moyenne des durées sans un seul coup sur un héros qui ne bouge pas de la jambe (s). */
		float LongestFree = 0.f;
		float MeanFree = 0.f;
		int32 Ripostes = 0;
		int32 Chains = 0;
		int32 Threats = 0;
		/** Part du temps × dégâts reçus par le boss (1 = un héros qui frappe sans arrêt un boss sans garde). */
		float Efficiency = 0.f;
		float KillS = 0.f;
	};

	/**
	 * bGlued : le héros ne quitte jamais la jambe (devant, ou dans le dos), on compte les coups. Sinon le joueur moyen :
	 * il sort des zones et revient, on compte les dégâts qu'il place jusqu'à EffectiveHp (s de frappe pleine).
	 */
	FDuel Run(const FSetup& S, bool bGlued, bool bBack, float Seconds, float EffectiveHp, int32 Seed)
	{
		FDuel Out;
		const FName Id = S.Boss.Id;
		FRandomStream Rng(Seed);
		FBSBossAttackSelector Selector(S.Boss.Attacks, S.Common.RepeatWeightMult, S.Common.MaxRepeats);
		FBSBossPatience Patience;
		Patience.Load(S.Contact, S.PatienceMult);
		const float Reach = (Body(Id) + 1.f) * 100.f;
		const FVector Forward = FVector(1.f, 0.f, 0.f);
		const FVector At = Forward * (bBack ? -Reach : Reach);
		const bool bAstra = Id == BossIds[3];
		const bool bMother = Id == BossIds[1];
		float Left = bGlued ? 1.f : EffectiveHp;
		float Gauge = 0.f;
		float Free = 0.f;
		float FreeSum = 0.f;
		int32 FreeCount = 0;
		float Clock = 0.f;
		FName Queued;
		const auto Hit = [&] { ++Out.Threats; Out.LongestFree = FMath::Max(Out.LongestFree, Free); FreeSum += Free; ++FreeCount; Free = 0.f; };
		while (Clock < Seconds && Left > 0.f)
		{
			const float Share = !bGlued ? Left / EffectiveHp : 1.f - Clock / Seconds;
			int32 Phase = 1;
			for (const float T : S.Boss.PhaseThresholds) { Phase += Share <= T ? 1 : 0; }
			FName Pick = Queued;
			Queued = NAME_None;
			if (Pick.IsNone())
			{
				Pick = BSBossRiposteRules::Pick(Selector, Rng, Phase, Body(Id) + 1.f, S.Boss.Attacks, Patience.IsOut(), [](FName) { return true; },
					[bBack](EBSBossRiposte K) { return K == EBSBossRiposte::Contact || (K == EBSBossRiposte::Rear && bBack); }, [](FName) { return 1.f; });
			}
			else
			{
				Selector.Record(Pick);
				++Out.Chains;
			}
			const auto Pass = [&](float Time, float Hitting, float Mult)
			{
				// Le héros frappe Hitting s sur Time, le boss encaisse × Mult ; la jauge de déséquilibre suit (GDD : ≈ 12/s)
				for (float T = 0.f; T < Time - 1e-4f; T += Step)
				{
					Selector.Tick();
					Patience.Tick(true, Step);
					Clock += Step;
					Free += Step;
					const float Dps = T < Hitting ? Step : 0.f;
					Left -= bGlued ? 0.f : Dps * Mult;
					Gauge += bGlued ? 0.f : Dps * 12.f;
				}
			};
			if (Pick.IsNone()) { Pass(S.Common.RepositionTime, bGlued ? 0.f : S.Common.RepositionTime, bAstra ? 0.1f : 1.f); continue; }
			const FBSBossAttackData& A = S.Boss.Attacks.FindChecked(Pick);
			const FMove& M = MoveOf(Pick);
			const float Windup = FMath::Max(A.Windup, S.Common.MinTelegraph);
			const float Shut = bAstra ? 0.1f : 1.f;
			float Rec = A.Recover * (Phase >= 2 ? S.Common.PhaseRecoverMult : 1.f);
			float Open = 1.f;
			const TArray<FBSBossStrike> Strikes = BSBossRiposteRules::Read(A, FVector::ZeroVector, Pick.IsNone() || BSBossRiposteRules::KindOf(A) == EBSBossRiposte::Rear ? Forward : At.GetSafeNormal());
			if (Strikes.Num() > 0)
			{
				++Out.Ripostes;
				Patience.Reset();
				FBSBossBarrage B(Pick, Strikes, Windup, S.Common.MinTelegraph, true);
				float Last = 0.f;
				bool bTouched = false;
				while (!B.IsDone())
				{
					TArray<int32> Shown;
					TArray<int32> Landed;
					B.Advance(Step, Shown, Landed);
					Pass(Step, 0.f, Shut);
					Last += Step;
					for (const int32 i : Landed) { if (B.Strikes[i].Hits(At, Hero)) { bTouched = true; if (bGlued) { Hit(); } } }
				}
				// Averti dès le début, il frappe encore la moitié de la préparation, sort, et revient au dernier coup
				Left -= bGlued ? 0.f : Windup * 0.5f * Shut;
				Gauge += bGlued ? 0.f : Windup * 0.5f * 12.f;
				(void)Last;
				(void)bTouched;
				if (A.GetNumber(TEXT("exhausted")) > 0.f) { Rec = A.GetNumber(TEXT("exhausted")); Open = 1.5f; }
				if (A.GetNumber(TEXT("exposed")) > 0.f) { Rec = A.GetNumber(TEXT("exposed")); Open = 1.5f; }
			}
			else
			{
				const float Busy = Windup + M.Active;
				Pass(Busy, FMath::Max(Busy - M.Lost, 0.f), Shut * (Pick == TEXT("gulp") ? 1.5f : 1.f));
				if (bGlued && (bBack ? M.bBack : M.bFront)) { Hit(); }
				if (M.OpenS > 0.f) { Rec = M.OpenS; Open = M.OpenMult; }
				const float Echo = Phase >= 2 ? A.GetNumber(TEXT("echo_recover"), 0.f) : 0.f;
				if (Echo > 0.f && S.bTuned) { Rec = Echo; }
			}
			Queued = S.bChains ? Text(Id, Pick, "chain_to") : NAME_None;
			if (!Queued.IsNone()) { continue; }
			// Phase 2 de la Mère : elle bondit au loin, il faut la rejoindre (sauf ses pustules vidées)
			const float Away = bMother && Phase >= 2 && !(Pick == TEXT("pustules")) ? 1.f : 0.f;
			const bool bEcho = bAstra && Phase >= 2 && S.bTuned && A.GetNumber(TEXT("echo_recover"), 0.f) > 0.f;
			Pass(Rec, FMath::Max(Rec - Away - (bEcho ? 0.7f : 0.f), 0.f), Open);
			if (Gauge >= 100.f)
			{
				Gauge = 0.f;
				Pass(3.f, 3.f, 1.25f);
			}
		}
		Out.LongestFree = FMath::Max(Out.LongestFree, Free);
		Out.MeanFree = FreeCount > 0 ? FreeSum / static_cast<float>(FreeCount) : Seconds;
		Out.KillS = Clock;
		Out.Efficiency = Clock > 0.f ? (EffectiveHp - FMath::Max(Left, 0.f)) / Clock : 0.f;
		return Out;
	}

	FDuel Average(const FSetup& S, bool bGlued, bool bBack, float Seconds, float Hp)
	{
		constexpr int32 Games = 60;
		FDuel Sum;
		for (int32 i = 0; i < Games; ++i)
		{
			const FDuel D = Run(S, bGlued, bBack, Seconds, Hp, 1000 + i * 77);
			Sum.LongestFree += D.LongestFree / Games;
			Sum.MeanFree += D.MeanFree / Games;
			Sum.KillS += D.KillS / Games;
			Sum.Efficiency += D.Efficiency / Games;
			Sum.Ripostes += D.Ripostes;
			Sum.Chains += D.Chains;
			Sum.Threats += D.Threats;
		}
		return Sum;
	}
}

BS_TEST(FBSBossRiposteEveryBossTest, "BestSlayer.BossRiposte.ContactEtDosPourChaqueBoss")
{
	using namespace BSBossRiposteTest;
	for (const FName& Id : BossIds)
	{
		const FSetup S = Make(Id, true);
		for (const bool bBack : {false, true})
		{
			const FVector At = FVector(1.f, 0.f, 0.f) * ((bBack ? -1.f : 1.f) * (Body(Id) + 1.f) * 100.f);
			int32 Answers = 0;
			for (const TPair<FName, FBSBossAttackData>& Pair : S.Boss.Attacks)
			{
				const EBSBossRiposte Kind = BSBossRiposteRules::KindOf(Pair.Value);
				if (Kind != (bBack ? EBSBossRiposte::Rear : EBSBossRiposte::Contact)) { continue; }
				bool bTouches = false;
				for (const FBSBossStrike& Strike : BSBossRiposteRules::Read(Pair.Value, FVector::ZeroVector, FVector(1.f, 0.f, 0.f))) { bTouches |= Strike.Hits(At, Hero); }
				Answers += bTouches ? 1 : 0;
			}
			BS_TRUE(bBack ? "une menace dans le dos" : "une menace au contact", Answers >= 1);
		}
	}
	BS_PASS;
}

BS_TEST(FBSBossRiposteFairTest, "BestSlayer.BossRiposte.AnnonceeEtEsquivable")
{
	using namespace BSBossRiposteTest;
	float Shortest = 100.f;
	for (const FName& Id : BossIds)
	{
		const FSetup S = Make(Id, true);
		for (const TPair<FName, FBSBossAttackData>& Pair : S.Boss.Attacks)
		{
			const FBSBossAttackData& A = Pair.Value;
			const TArray<FBSBossStrike> Strikes = BSBossRiposteRules::Read(A, FVector::ZeroVector, FVector(1.f, 0.f, 0.f));
			if (Strikes.Num() == 0) { continue; }
			const float Windup = FMath::Max(A.Windup, S.Common.MinTelegraph);
			const FBSBossBarrage B(Pair.Key, Strikes, Windup, S.Common.MinTelegraph, true);
			for (int32 i = 0; i < Strikes.Num(); ++i) { Shortest = FMath::Min(Shortest, B.WarnedFor(i)); }
			// Un héros collé, 0,25 s de réaction puis 6 m/s, trouve toujours un chemin sans rien prendre (grille au sol)
			constexpr float Cell = 25.f;
			constexpr int32 Half = 48;
			constexpr int32 Side = Half * 2 + 1;
			const float R = (Body(Id) + 1.f) * 100.f;
			const FVector From = FVector(1.f, 0.f, 0.f) * (BSBossRiposteRules::KindOf(A) == EBSBossRiposte::Rear ? -R : R);
			const auto Place = [](int32 X, int32 Y) { return FVector((X - Half) * Cell, (Y - Half) * Cell, 0.f); };
			TArray<uint8> Can;
			for (int32 i = 0; i < Side * Side; ++i) { Can.Add(0); }
			Can[(FMath::RoundToInt(static_cast<float>(From.X) / Cell) + Half) * Side + Half] = 1;
			FBSBossBarrage Live = B;
			float Clock = 0.f;
			float Walk = 0.f;
			while (!Live.IsDone())
			{
				TArray<int32> Shown;
				TArray<int32> Landed;
				Live.Advance(Step, Shown, Landed);
				Clock += Step;
				Walk += Clock > 0.25f ? 600.f * Step : 0.f;
				while (Walk >= Cell)
				{
					Walk -= Cell;
					TArray<uint8> Next = Can;
					for (int32 X = 1; X < Side - 1; ++X)
					{
						for (int32 Y = 1; Y < Side - 1; ++Y)
						{
							const bool bBeside = Can[(X - 1) * Side + Y] || Can[(X + 1) * Side + Y] || Can[X * Side + Y - 1] || Can[X * Side + Y + 1];
							Next[X * Side + Y] = Can[X * Side + Y] || (bBeside && Place(X, Y).Size() > (Body(Id) + 0.38f) * 100.f) ? 1 : 0;
						}
					}
					Can = Next;
				}
				for (const int32 i : Landed)
				{
					for (int32 X = 0; X < Side; ++X)
					{
						for (int32 Y = 0; Y < Side; ++Y) { if (Can[X * Side + Y] && Strikes[i].Hits(Place(X, Y), Hero)) { Can[X * Side + Y] = 0; } }
					}
				}
			}
			const bool bWay = Can.Contains(1);
			if (!bWay) { std::printf("  %s > %s : aucune issue\n", Of(Id).c_str(), Of(Pair.Key).c_str()); }
			BS_TRUE("toujours une issue", bWay);
		}
	}
	std::printf("  annonce la plus courte d'un coup de riposte : %.2f s\n", Shortest);
	BS_TRUE("0,45 s d'annonce au moins", Shortest >= 0.45f);
	BS_PASS;
}

BS_TEST(FBSBossRiposteHugTest, "BestSlayer.BossRiposte.PlusPersonneNeResteColle")
{
	using namespace BSBossRiposteTest;
	std::printf("  Héros collé sans bouger, 3 min : plus long moment sans rien prendre (moyenne de 60 combats), avant → après\n");
	for (const FName& Id : BossIds)
	{
		int32 Was = 0;
		int32 Now = 0;
		for (const bool bBack : {false, true})
		{
			const FDuel Before = Average(Make(Id, false), true, bBack, 180.f, 0.f);
			const FDuel After = Average(Make(Id, true), true, bBack, 180.f, 0.f);
			const FDuel Hard = Average(Make(Id, true, "cauchemar"), true, bBack, 180.f, 0.f);
			std::printf("  %-16s %-8s %6.1f s → %4.1f s (Cauchemar %4.1f s) ; coups reçus %4.1f → %4.1f par minute\n", Of(Id).c_str(), bBack ? "dos" : "contact",
				Before.LongestFree, After.LongestFree, Hard.LongestFree, Before.Threats / 180.f, After.Threats / 180.f);
			BS_EQ("aucune riposte avant", Before.Ripostes, 0);
			BS_TRUE("moins de répit", After.LongestFree < Before.LongestFree);
			BS_TRUE("jamais plus de 15 s en moyenne", After.LongestFree < 15.f);
			Was += Before.Threats;
			Now += After.Threats;
			BS_TRUE("le Cauchemar répond plus", Hard.Ripostes > After.Ripostes);
		}
		BS_TRUE("nettement plus de coups, les deux places réunies", Now > Was * 5 / 4);
	}
	BS_PASS;
}

BS_TEST(FBSBossRiposteUnchangedTest, "BestSlayer.BossRiposte.SansReglageRienNeChange")
{
	using namespace BSBossRiposteTest;
	FBSBossPatience Off;
	Off.Load(TMap<FName, float>(), 1.f);
	Off.Tick(true, 100.f);
	BS_FALSE("patience éteinte", Off.IsOn() || Off.IsOut());
	FBSBossPincer Alone;
	BS_FALSE("tenaille éteinte", Alone.Hit(1, FVector::ZeroVector, FVector(100, 0, 0)) || Alone.Hit(2, FVector::ZeroVector, FVector(-100, 0, 0)));
	for (const FName& Id : BossIds)
	{
		const FSetup S = Make(Id, false);
		FBSBossAttackSelector A(S.Boss.Attacks, S.Common.RepeatWeightMult, S.Common.MaxRepeats);
		FBSBossAttackSelector B(S.Boss.Attacks, S.Common.RepeatWeightMult, S.Common.MaxRepeats);
		FRandomStream Ra(41);
		FRandomStream Rb(41);
		int32 Same = 0;
		for (int32 i = 0; i < 400; ++i)
		{
			const float Dist = static_cast<float>(i * 37 % 200) / 10.f;
			const int32 Phase = 1 + i / 200;
			const FName Pa = A.Choose(Ra, Phase, Dist);
			const FName Pb = BSBossRiposteRules::Pick(B, Rb, Phase, Dist, S.Boss.Attacks, false, [](FName) { return true; }, [](EBSBossRiposte) { return true; }, [](FName) { return 1.f; });
			Same += Pa == Pb ? 1 : 0;
			for (int32 T = 0; T < 90; ++T) { A.Tick(); B.Tick(); }
		}
		BS_EQ("même suite d'attaques", Same, 400);
	}
	BS_PASS;
}

BS_TEST(FBSBossRiposteRulesTest, "BestSlayer.BossRiposte.PatienceEtTenaille")
{
	using namespace BSBossRiposteTest;
	FBSBossPatience P;
	P.Load(Make(BossIds[0], true).Contact, 1.f);
	float Held = 0.f;
	while (!P.IsOut() && Held < 60.f) { P.Tick(true, Step); Held += Step; }
	BS_NEAR("à bout au temps des données", Held, Num("contact.patience"), 0.05f);
	P.Tick(false, 2.f);
	BS_FALSE("s'écarter lui rend sa patience", P.IsOut());
	P.Load(Make(BossIds[0], true).Contact, Num("difficulties.cauchemar.boss_patience_mult"));
	Held = 0.f;
	while (!P.IsOut() && Held < 60.f) { P.Tick(true, Step); Held += Step; }
	BS_NEAR("deux fois plus vite en Cauchemar", Held, Num("contact.patience") * 0.5f, 0.05f);

	BS_TRUE("dans le dos", BSBossRiposteRules::IsBehind(FVector(-400, 0, 0), FVector::ZeroVector, FVector(1.f, 0.f, 0.f), 110.f, 700.f));
	BS_FALSE("de côté", BSBossRiposteRules::IsBehind(FVector(0, 400, 0), FVector::ZeroVector, FVector(1.f, 0.f, 0.f), 110.f, 700.f));
	BS_FALSE("trop loin", BSBossRiposteRules::IsBehind(FVector(-800, 0, 0), FVector::ZeroVector, FVector(1.f, 0.f, 0.f), 110.f, 700.f));

	const FSetup Star = Make(BossIds[3], true);
	FBSBossPincer Two;
	Two.WindowS = Star.Boss.GetNumber(TEXT("pincer.window"));
	Two.CooldownS = Star.Boss.GetNumber(TEXT("pincer.cooldown"));
	BS_FALSE("un seul héros des deux côtés : rien", Two.Hit(1, FVector::ZeroVector, FVector(300, 0, 0)) || Two.Hit(1, FVector::ZeroVector, FVector(-300, 0, 0)));
	BS_FALSE("deux héros du même côté : rien", Two.Hit(2, FVector::ZeroVector, FVector(-300, 50, 0)));
	BS_TRUE("deux héros face à face", Two.Hit(1, FVector::ZeroVector, FVector(300, 0, 0)));
	BS_FALSE("pas deux fois de suite", Two.Hit(2, FVector::ZeroVector, FVector(-300, 0, 0)) || Two.Hit(1, FVector::ZeroVector, FVector(300, 0, 0)));
	Two.Tick(Two.CooldownS + 1.f);
	Two.Hit(1, FVector::ZeroVector, FVector(300, 0, 0));
	Two.Tick(Two.WindowS + 0.1f);
	BS_FALSE("trop tard", Two.Hit(2, FVector::ZeroVector, FVector(-300, 0, 0)));
	BS_PASS;
}

BS_TEST(FBSBossRiposteChainTest, "BestSlayer.BossRiposte.EnchainementsDuCauchemar")
{
	using namespace BSBossRiposteTest;
	for (const FName& Id : BossIds)
	{
		const FSetup S = Make(Id, true);
		int32 Links = 0;
		for (const TPair<FName, FBSBossAttackData>& Pair : S.Boss.Attacks)
		{
			// Chaque enchaînement mène à une attaque qui existe, et finit : jamais une boucle sans récupération
			FName At = Pair.Key;
			int32 Length = 0;
			while (!At.IsNone() && Length < 10)
			{
				BS_TRUE("attaque connue", S.Boss.Attacks.Contains(At));
				At = Text(Id, At, "chain_to");
				++Length;
			}
			BS_TRUE("trois maillons au plus", Length <= 3);
			Links += Length > 1 ? 1 : 0;
		}
		BS_TRUE("un enchaînement à lui", Links >= 1);
		BS_EQ("aucun en Normal", Average(Make(Id, true), true, false, 60.f, 0.f).Chains, 0);
		BS_EQ("aucun en Difficile", Average(Make(Id, true, "difficile"), true, false, 60.f, 0.f).Chains, 0);
		BS_TRUE("en Cauchemar, oui", Average(Make(Id, true, "cauchemar"), true, false, 60.f, 0.f).Chains > 60);
	}
	BS_PASS;
}

BS_TEST(FBSBossRiposteBalanceTest, "BestSlayer.BossRiposte.DureeDesCombats")
{
	using namespace BSBossRiposteTest;
	// Dégâts par seconde de frappe pleine : relevé pour que l'ancien boss final (Grand Recycleur, 94 000 PV) dure 157 s, le
	// milieu de la fourchette mesurée par le banc d'équilibrage (128 à 193 s selon le héros, joueur moyen, solo Normal).
	const FSetup Old = Make(BossIds[2], false);
	float Lo = 100.f;
	float Hi = 3000.f;
	for (int32 i = 0; i < 24; ++i)
	{
		const float Mid = (Lo + Hi) * 0.5f;
		(Average(Old, false, false, 3000.f, 94000.f / Mid).KillS > 157.f ? Lo : Hi) = Mid;
	}
	const float Dps = (Lo + Hi) * 0.5f;
	std::printf("  Boss final, joueur moyen (%.0f dégâts/s de frappe pleine) : Normal, Difficile, Cauchemar, puis à deux (PV et dégâts des deux)\n", Dps);
	std::printf("  avant : grand_recycleur 157 s dans les trois difficultés\n");
	float Fast = 1.0e6f;
	float Slow = 0.f;
	for (const FName& Id : BossIds)
	{
		const float Hp = Num("complete.final_boss_health." + Of(Id), 0.f);
		BS_TRUE("PV du créneau final donnés", Hp > 0.f);
		float Time[3] = {};
		const char* Diffs[] = {"normal", "difficile", "cauchemar"};
		for (int32 d = 0; d < 3; ++d)
		{
			Time[d] = Average(Make(Id, true, Diffs[d]), false, false, 3000.f, Hp * Num(std::string("difficulties.") + Diffs[d] + ".boss_health_mult", 1.f) / Dps).KillS;
		}
		const float PerHero = BSBossTunedFixture::Common().CoopHealthPerHero;
		const float Duo = Average(Make(Id, true), false, false, 3000.f, Hp * BSBossRules::CoopHealthMult(2, PerHero) / (Dps * 2.f)).KillS;
		std::printf("  après : %-16s %4.0f s, %4.0f s, %4.0f s ; à deux %4.0f s\n", Of(Id).c_str(), Time[0], Time[1], Time[2], Duo);
		Fast = FMath::Min(Fast, Time[0]);
		Slow = FMath::Max(Slow, Time[0]);
		BS_TRUE("plus long à chaque difficulté", Time[1] > Time[0] * 1.1f && Time[2] > Time[1] * 1.1f);
		BS_TRUE("à deux, plus court que seul", Duo < Time[0]);
	}
	BS_TRUE("quatre finals de même poids (20 % d'écart au plus)", Slow <= Fast * 1.2f);
	BS_TRUE("entre 2 et 3 minutes", Fast >= 120.f && Slow <= 200.f);

	// Boss de mi-parcours : l'Astrarique a sa part de PV pour durer comme les deux autres
	for (int32 Slot = 0; Slot < 2; ++Slot)
	{
		const float Hp = Slot == 0 ? 11500.f : 30500.f;
		const float SlotDps = Slot == 0 ? Dps * 0.45f : Dps * 0.8f;
		float Times[3] = {};
		const int32 Who[] = {0, 1, 3};
		for (int32 i = 0; i < 3; ++i)
		{
			const FName Id = BossIds[Who[i]];
			Times[i] = Average(Make(Id, true), false, false, 3000.f, Hp * Num("complete.mid_boss_health_share." + Of(Id), 1.f) / SlotDps).KillS;
		}
		std::printf("  créneau %d : contremaitre %.0f s, mere_crachat %.0f s, astrarique %.0f s\n", Slot + 1, Times[0], Times[1], Times[2]);
		BS_TRUE("l'Astrarique dure comme les autres", Times[2] >= FMath::Min(Times[0], Times[1]) * 0.75f && Times[2] <= FMath::Max(Times[0], Times[1]) * 1.25f);
	}
	BS_PASS;
}

#endif
